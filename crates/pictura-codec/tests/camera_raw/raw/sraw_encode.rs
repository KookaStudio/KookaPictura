//! Canon sRAW lossless JPEG strips for the sRAW reader tests: three
//! components, the first (luma) sampled 2 × 1 or 2 × 2, predictor 1, luma
//! chained to the previous luma sample as LibRaw predicts it. Luma codes its
//! differences with table 0 (every category 5 bits), chroma with table 1
//! (6 bits), so a reader that swaps the tables fails.

fn put(out: &mut Vec<u8>, acc: &mut u64, n: &mut u32, value: u32, len: u32) {
    if len == 0 {
        return;
    }
    *acc = (*acc << len) | (value as u64 & ((1 << len) - 1));
    *n += len;
    while *n >= 8 {
        *n -= 8;
        let byte = (*acc >> *n) as u8;
        out.push(byte);
        if byte == 0xFF {
            out.push(0);
        }
    }
}

fn segment(out: &mut Vec<u8>, marker: u8, body: &[u8]) {
    out.extend([0xFF, marker]);
    out.extend(((body.len() + 2) as u16).to_be_bytes());
    out.extend(body);
}

/// Encodes `units`, row-major in frame order, as a frame `width × height`
/// luma samples with luma sampled `luma` (`(2, 1)` or `(2, 2)`): each unit is
/// `luma.0 · luma.1` luma samples, Cb, then Cr.
pub fn encode(units: &[u16], width: usize, height: usize, luma: (usize, usize)) -> Vec<u8> {
    let unit = luma.0 * luma.1 + 2;
    let per_row = width / luma.0;
    assert_eq!(units.len(), per_row * (height / luma.1) * unit);
    let mut out = vec![0xFF, 0xD8];
    for (id, len) in [(0u8, 5usize), (1, 6)] {
        let mut dht = vec![id];
        let mut counts = [0u8; 16];
        counts[len - 1] = 17;
        dht.extend(counts);
        dht.extend(0u8..17);
        segment(&mut out, 0xC4, &dht);
    }
    let mut sof = vec![15];
    sof.extend((height as u16).to_be_bytes());
    sof.extend((width as u16).to_be_bytes());
    sof.extend([
        3,
        1,
        (luma.0 << 4 | luma.1) as u8,
        0,
        2,
        0x11,
        0,
        3,
        0x11,
        0,
    ]);
    segment(&mut out, 0xC3, &sof);
    segment(&mut out, 0xDA, &[3, 1, 0x00, 2, 0x10, 3, 0x10, 1, 0, 0]);

    let (mut acc, mut n) = (0u64, 0u32);
    let stride = per_row * unit;
    let chain = luma.0 * luma.1;
    let mut last_luma = 0i32;
    for (y, row) in units.chunks(stride).enumerate() {
        for x in 0..per_row {
            for c in 0..unit {
                let i = x * unit + c;
                let pred = if c < chain && (x > 0 || c > 0) {
                    last_luma
                } else if x == 0 && y == 0 {
                    1 << 14
                } else if x == 0 {
                    units[(y - 1) * stride + i] as i32
                } else {
                    row[i - unit] as i32
                };
                let v = row[i] as i32;
                if c < chain {
                    last_luma = v;
                }
                let d = v - pred;
                let s = if d == 0 {
                    0
                } else {
                    32 - d.unsigned_abs().leading_zeros()
                };
                let len = if c < chain { 5 } else { 6 };
                // Canonical codes: category s is code s at `len` bits.
                put(&mut out, &mut acc, &mut n, s, len);
                let bits = if d < 0 { d - 1 } else { d } as u32;
                put(&mut out, &mut acc, &mut n, bits, s);
            }
        }
    }
    if n > 0 {
        let pad = 8 - n;
        put(&mut out, &mut acc, &mut n, (1 << pad) - 1, pad);
    }
    out.extend([0xFF, 0xD9]);
    out
}
