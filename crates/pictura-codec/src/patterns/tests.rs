use super::*;

use pictura_core::{BitDepth, ColorMode};

fn be32(v: u32) -> [u8; 4] {
    v.to_be_bytes()
}

fn unicode(s: &str) -> Vec<u8> {
    let units: Vec<u16> = s.encode_utf16().collect();
    let mut v = be32(units.len() as u32).to_vec();
    for u in units {
        v.extend_from_slice(&u.to_be_bytes());
    }
    v
}

fn pascal(s: &str) -> Vec<u8> {
    let mut v = vec![s.len() as u8];
    v.extend_from_slice(s.as_bytes());
    v
}

fn channel(data: &[u8], w: u32, h: u32) -> Vec<u8> {
    channel_ex(data, w, h, 8, 8)
}

fn channel_ex(data: &[u8], w: u32, h: u32, depth: u16, pixel_depth: u16) -> Vec<u8> {
    let mut v = Vec::new();
    v.extend_from_slice(&be32(1)); // is_written
    v.extend_from_slice(&be32((23 + data.len()) as u32)); // length
    v.extend_from_slice(&be32(depth as u32)); // depth
    v.extend_from_slice(&be32(0));
    v.extend_from_slice(&be32(0));
    v.extend_from_slice(&be32(h));
    v.extend_from_slice(&be32(w));
    v.extend_from_slice(&pixel_depth.to_be_bytes()); // pixel_depth
    v.push(0); // compression raw
    v.extend_from_slice(data);
    v
}

fn channel_mismatched(
    data: &[u8],
    w: u32,
    h: u32,
    primary_depth: u16,
    pixel_depth: u16,
) -> Vec<u8> {
    let mut v = Vec::new();
    v.extend_from_slice(&be32(1));
    v.extend_from_slice(&be32((23 + data.len()) as u32));
    v.extend_from_slice(&be32(primary_depth as u32));
    for value in [0, 0, h, w] {
        v.extend_from_slice(&be32(value));
    }
    v.extend_from_slice(&pixel_depth.to_be_bytes());
    v.push(0);
    v.extend_from_slice(data);
    v
}

fn unwritten() -> Vec<u8> {
    be32(0).to_vec()
}

/// A written channel compressed with ZIP (compression 2).
fn channel_zip(payload: &[u8], w: u32, h: u32) -> Vec<u8> {
    let mut v = Vec::new();
    v.extend_from_slice(&be32(1)); // is_written
    v.extend_from_slice(&be32((23 + payload.len()) as u32)); // length
    v.extend_from_slice(&be32(8)); // depth
    v.extend_from_slice(&be32(0));
    v.extend_from_slice(&be32(0));
    v.extend_from_slice(&be32(h));
    v.extend_from_slice(&be32(w));
    v.extend_from_slice(&8u16.to_be_bytes()); // pixel_depth
    v.push(2); // compression ZIP
    v.extend_from_slice(payload);
    v
}

fn zlib(data: &[u8]) -> Vec<u8> {
    use flate2::write::ZlibEncoder;
    use flate2::Compression;
    use std::io::Write;
    let mut enc = ZlibEncoder::new(Vec::new(), Compression::fast());
    enc.write_all(data).unwrap();
    enc.finish().unwrap()
}

/// A pattern body with explicit channel slots and pattern-level rectangle,
/// for malformed/edge cases `pattern` cannot express.
fn pattern_raw(
    id: &str,
    mode: u32,
    num_color: u32,
    channels: &[Vec<u8>],
    pattern_rect: (u32, u32, u32, u32),
) -> Vec<u8> {
    let mut body = Vec::new();
    body.extend_from_slice(&be32(1)); // version
    body.extend_from_slice(&be32(mode));
    body.extend_from_slice(&2u16.to_be_bytes());
    body.extend_from_slice(&2u16.to_be_bytes());
    body.extend_from_slice(&unicode("P"));
    body.extend_from_slice(&pascal(id));
    body.extend_from_slice(&be32(3)); // VirtualMemoryArrayList version
    let (top, left, bottom, right) = pattern_rect;
    let mut list = Vec::new();
    list.extend_from_slice(&be32(top));
    list.extend_from_slice(&be32(left));
    list.extend_from_slice(&be32(bottom));
    list.extend_from_slice(&be32(right));
    list.extend_from_slice(&be32(num_color));
    for c in channels {
        list.extend_from_slice(c);
    }
    body.extend_from_slice(&be32(list.len() as u32));
    body.extend_from_slice(&list);
    body
}

fn pattern(id: &str, mode: u32, planes: &[&[u8]], w: u32, h: u32, alpha: Option<&[u8]>) -> Vec<u8> {
    let mut body = Vec::new();
    body.extend_from_slice(&be32(1)); // version
    body.extend_from_slice(&be32(mode));
    body.extend_from_slice(&2u16.to_be_bytes()); // vertical point
    body.extend_from_slice(&2u16.to_be_bytes()); // horizontal point
    body.extend_from_slice(&unicode("P"));
    body.extend_from_slice(&pascal(id));

    let mut chans = Vec::new();
    for p in planes {
        chans.extend_from_slice(&channel(p, w, h));
    }
    chans.extend_from_slice(&unwritten()); // first alpha-region slot
    match alpha {
        Some(a) => chans.extend_from_slice(&channel(a, w, h)),
        None => chans.extend_from_slice(&unwritten()),
    }

    body.extend_from_slice(&be32(3)); // VirtualMemoryArrayList version
    let mut list = Vec::new();
    list.extend_from_slice(&be32(0)); // top
    list.extend_from_slice(&be32(0)); // left
    list.extend_from_slice(&be32(h));
    list.extend_from_slice(&be32(w));
    list.extend_from_slice(&be32(planes.len() as u32)); // num colour channels
    list.extend_from_slice(&chans);
    body.extend_from_slice(&be32(list.len() as u32));
    body.extend_from_slice(&list);
    body
}

fn tagged_patt(data: &[u8]) -> Vec<u8> {
    let mut out = Vec::new();
    out.extend_from_slice(b"8BIM");
    out.extend_from_slice(b"Patt");
    out.extend_from_slice(&be32(data.len() as u32));
    out.extend_from_slice(data);
    out.extend_from_slice(&vec![0u8; (4 - data.len() % 4) % 4]);
    out
}

fn list_block(entries: &[Vec<u8>]) -> Vec<u8> {
    let mut data = Vec::new();
    for e in entries {
        data.extend_from_slice(&be32(e.len() as u32));
        data.extend_from_slice(e);
        data.extend_from_slice(&vec![0u8; (4 - e.len() % 4) % 4]);
    }
    data
}

fn doc_with(extra: Vec<u8>) -> Document {
    let mut d = Document::new(2, 2, ColorMode::Rgb, BitDepth::Eight);
    d.layer_section_extra = extra.into();
    d
}

#[test]
fn rgb_pattern_decodes_id_size_and_rgba() {
    let r = [255u8, 0, 0, 255];
    let g = [0u8, 255, 0, 255];
    let b = [0u8, 0, 255, 255];
    let a = [10u8, 20, 30, 40];
    let entry = pattern("pictura-pattern", MODE_RGB, &[&r, &g, &b], 2, 2, Some(&a));
    let doc = doc_with(tagged_patt(&list_block(&[entry])));

    let got = decode_patterns(&doc);
    assert_eq!(got.len(), 1);
    assert_eq!(got[0].pattern_id, "pictura-pattern");
    assert_eq!((got[0].width, got[0].height), (2, 2));
    assert_eq!(
        got[0].rgba,
        vec![255, 0, 0, 10, 0, 255, 0, 20, 0, 0, 255, 30, 255, 255, 255, 40,]
    );
}

#[test]
fn builtin_patterns_are_available() {
    let patterns = builtin_patterns();
    assert!(!patterns.is_empty(), "the library always has a pattern");
    let mut ids: Vec<&str> = patterns.iter().map(|p| p.pattern_id.as_str()).collect();
    ids.sort_unstable();
    ids.dedup();
    assert_eq!(ids.len(), patterns.len(), "ids are unique");
    for pattern in patterns {
        assert_eq!((pattern.width, pattern.height), (8, 8));
        assert_eq!(pattern.rgba.len(), 8 * 8 * 4);
        assert!(pattern.rgba.chunks(4).all(|p| p[3] == 255), "opaque");
        let first = pattern.rgba[0];
        assert!(
            pattern.rgba.chunks(4).any(|p| p[0] != first),
            "a tile is not flat"
        );
    }
}

#[test]
fn builtin_patterns_encode_into_a_document() {
    let pattern = builtin_patterns()[0].clone();
    let record = crate::encode_rgb_pattern(
        &pattern.pattern_id,
        &pattern.pattern_id,
        pattern.width,
        pattern.height,
        &pattern.rgba,
    )
    .expect("encode a built-in");
    let mut doc = doc_with(Vec::new());
    assert!(crate::add_document_pattern(
        &mut doc,
        &pattern.pattern_id,
        &record
    ));
    assert!(
        !crate::add_document_pattern(&mut doc, &pattern.pattern_id, &record),
        "already present"
    );
    let decoded = decode_patterns(&doc);
    assert_eq!(decoded.len(), 1);
    assert_eq!(decoded[0], pattern);
}

#[test]
fn grayscale_pattern_replicates_its_channel() {
    let gray = [7u8, 8, 9, 10];
    let entry = pattern("g", MODE_GRAYSCALE, &[&gray], 2, 2, None);
    let doc = doc_with(tagged_patt(&list_block(&[entry])));

    let got = decode_patterns(&doc);
    assert_eq!(got.len(), 1);
    for (i, v) in [7u8, 8, 9, 10].into_iter().enumerate() {
        let o = i * 4;
        assert_eq!(&got[0].rgba[o..o + 4], &[v, v, v, 255]);
    }
}

#[test]
fn unsupported_mode_is_skipped_and_truncated_block_keeps_earlier() {
    let unsupported = pattern("unsupported", 99, &[&[1, 2, 3, 4]], 2, 2, None);
    let good = pattern("good", MODE_GRAYSCALE, &[&[5, 6, 7, 8]], 2, 2, None);
    // A well-formed entry, then a length that overruns the block.
    let mut data = list_block(&[unsupported, good]);
    data.extend_from_slice(&be32(64));
    data.extend_from_slice(&[0, 1, 2, 3]);
    let doc = doc_with(tagged_patt(&data));

    let got = decode_patterns(&doc);
    assert_eq!(got.len(), 1, "only the supported pattern survives");
    assert_eq!(got[0].pattern_id, "good");
}

#[test]
fn no_patterns_block_is_empty() {
    assert!(decode_patterns(&doc_with(Vec::new())).is_empty());
    assert!(decode_patterns(&doc_with(b"8BIMlnk2\0\0\0\0".to_vec())).is_empty());
}

#[test]
fn crafted_oversized_pattern_rect_is_skipped_without_allocating() {
    // Three 1x1 colour planes under a declared 70000x70000 pattern
    // rectangle: before the guard this drove `vec![0u8; n * 4]` into an
    // abort instead of a skip. The 1x1 channel rects do not match the
    // declared rect, so `pattern_pixel_cap_boundary` below pins the cap
    // itself with matching rects.
    let mut bad_channels = Vec::new();
    for _ in 0..3 {
        bad_channels.push(channel(&[1], 1, 1));
    }
    bad_channels.push(unwritten());
    bad_channels.push(channel(&[255], 1, 1));
    let bad = pattern_raw("bad", MODE_RGB, 3, &bad_channels, (0, 0, 70_000, 70_000));

    let good_channels = [
        channel(&[1, 2, 3, 4], 2, 2),
        channel(&[5, 6, 7, 8], 2, 2),
        channel(&[9, 10, 11, 12], 2, 2),
        unwritten(),
        unwritten(),
    ];
    let good = pattern_raw("good", MODE_RGB, 3, &good_channels, (0, 0, 2, 2));

    let got = decode_patterns(&doc_with(tagged_patt(&list_block(&[bad, good]))));
    assert_eq!(
        got.len(),
        1,
        "the oversized pattern is skipped, not panicking"
    );
    assert_eq!(got[0].pattern_id, "good");
}

#[test]
fn pattern_rect_must_match_the_channel_rects() {
    // The channel planes are 2x2 but the pattern declares 1x4 (same area).
    let entry = pattern_raw(
        "mismatch",
        MODE_GRAYSCALE,
        1,
        &[channel(&[1, 2, 3, 4], 2, 2), unwritten(), unwritten()],
        (0, 0, 1, 4),
    );
    assert!(decode_patterns(&doc_with(tagged_patt(&list_block(&[entry])))).is_empty());
}

#[test]
fn unsupported_depth_pattern_is_skipped() {
    let bad = pattern_raw(
        "p16",
        MODE_RGB,
        3,
        &[
            channel_ex(&[0; 8], 2, 2, 12, 12),
            channel(&[0; 4], 2, 2),
            channel(&[0; 4], 2, 2),
            unwritten(),
            unwritten(),
        ],
        (0, 0, 2, 2),
    );
    let good = pattern("good", MODE_GRAYSCALE, &[&[1, 2, 3, 4]], 2, 2, None);

    let got = decode_patterns(&doc_with(tagged_patt(&list_block(&[bad, good]))));
    assert_eq!(got.len(), 1);
    assert_eq!(got[0].pattern_id, "good");
}

#[test]
fn both_alpha_slots_picks_the_last_written() {
    let entry = pattern_raw(
        "two-alpha",
        MODE_RGB,
        3,
        &[
            channel(&[1, 2, 3, 4], 2, 2),
            channel(&[5, 6, 7, 8], 2, 2),
            channel(&[9, 10, 11, 12], 2, 2),
            channel(&[1, 1, 1, 1], 2, 2), // earlier alpha slot
            channel(&[9, 9, 9, 9], 2, 2), // trailing alpha slot wins
        ],
        (0, 0, 2, 2),
    );
    let got = decode_patterns(&doc_with(tagged_patt(&list_block(&[entry]))));
    assert_eq!(got.len(), 1);
    assert_eq!(
        got[0]
            .rgba
            .iter()
            .skip(3)
            .step_by(4)
            .copied()
            .collect::<Vec<_>>(),
        vec![9, 9, 9, 9]
    );
}

#[test]
fn pattern_pixel_cap_boundary() {
    // The channel rects match the pattern rect, so this exercises the pixel
    // cap rather than the rectangle-consistency guard.
    let cap = MAX_PATTERN_PIXELS;

    // One pixel under the cap decodes (a 1-pixel-tall strip keeps the plane
    // and RGBA allocation well-defined).
    let under_w = cap - 1;
    let under = pattern_raw(
        "under",
        MODE_GRAYSCALE,
        1,
        &[
            channel(&vec![7u8; under_w], under_w as u32, 1),
            unwritten(),
            unwritten(),
        ],
        (0, 0, 1, under_w as u32),
    );
    let got = decode_patterns(&doc_with(tagged_patt(&list_block(&[under]))));
    assert_eq!(got.len(), 1, "a pattern just under the cap decodes");
    assert_eq!(got[0].rgba.len(), under_w * 4);
    assert_eq!(got[0].rgba[0], 7);

    // One pixel over the cap is skipped; its channel is rejected before the
    // (deliberately empty) payload is read, so nothing is allocated.
    let over_w = cap + 1;
    let over = pattern_raw(
        "over",
        MODE_GRAYSCALE,
        1,
        &[channel(&[], over_w as u32, 1), unwritten(), unwritten()],
        (0, 0, 1, over_w as u32),
    );
    assert!(decode_patterns(&doc_with(tagged_patt(&list_block(&[over])))).is_empty());
}

#[test]
fn oversized_channel_count_is_rejected_before_decoding() {
    // num_channels = 64 for an RGB pattern (3 expected) over a full-cap
    // rect, with a ZIP channel that would inflate to the cap if read. Before
    // the mode gate this decoded `num_channels + 2` cap-sized planes
    // (~1-2 GiB); now the count is rejected before any plane is decoded.
    let cap = MAX_PATTERN_PIXELS;
    let flood = pattern_raw(
        "flood",
        MODE_RGB,
        64,
        &[channel_zip(&zlib(&vec![0u8; cap]), cap as u32, 1)],
        (0, 0, 1, cap as u32),
    );
    let good = pattern("good", MODE_GRAYSCALE, &[&[1, 2, 3, 4]], 2, 2, None);

    let got = decode_patterns(&doc_with(tagged_patt(&list_block(&[flood, good]))));
    assert_eq!(
        got.len(),
        1,
        "the over-count pattern is rejected before decoding"
    );
    assert_eq!(got[0].pattern_id, "good");
}

#[test]
fn photoshop_slot_layout_decodes_written_color_planes() {
    // Photoshop writes 24 colour slots and two alpha slots for every
    // pattern, writing only the RGB planes and the trailing alpha. Before
    // the slot-layout fix the declared 24 was rejected against the mode's
    // three planes, so a real Photoshop pattern rendered the grey
    // placeholder.
    let mut channels = vec![
        channel(&[255, 0, 0, 255], 2, 2),
        channel(&[0, 255, 0, 255], 2, 2),
        channel(&[0, 0, 255, 255], 2, 2),
    ];
    channels.extend(std::iter::repeat_n(unwritten(), 21));
    channels.push(unwritten());
    channels.push(channel(&[9, 9, 9, 9], 2, 2));
    let entry = pattern_raw("photoshop-slots", MODE_RGB, 24, &channels, (0, 0, 2, 2));

    let got = decode_patterns(&doc_with(tagged_patt(&list_block(&[entry]))));
    assert_eq!(got.len(), 1, "the 24-slot pattern decodes");
    assert_eq!(got[0].pattern_id, "photoshop-slots");
    assert_eq!(
        got[0].rgba,
        vec![255, 0, 0, 9, 0, 255, 0, 9, 0, 0, 255, 9, 255, 255, 255, 9,]
    );
}

#[test]
fn photoshop_sample_geometry_decodes() {
    // The supplied Photoshop sample's Patt block: 24 colour slots, a
    // 219x265 rectangle, and written slots 0, 1, 2, 25. The pixels are
    // synthetic; the geometry and slot layout are the sample's.
    const W: u32 = 219;
    const H: u32 = 265;
    let n = (W * H) as usize;
    let mut channels = vec![
        channel(&vec![10u8; n], W, H),
        channel(&vec![20u8; n], W, H),
        channel(&vec![30u8; n], W, H),
    ];
    channels.extend(std::iter::repeat_n(unwritten(), 21));
    channels.push(unwritten());
    channels.push(channel(&vec![40u8; n], W, H));
    let entry = pattern_raw("photoshop-sample", MODE_RGB, 24, &channels, (0, 0, H, W));

    let got = decode_patterns(&doc_with(tagged_patt(&list_block(&[entry]))));
    assert_eq!(got.len(), 1);
    assert_eq!((got[0].width, got[0].height), (W, H));
    assert_eq!(&got[0].rgba[0..4], &[10, 20, 30, 40]);
    assert_eq!(&got[0].rgba[got[0].rgba.len() - 4..], &[10, 20, 30, 40]);
}

#[test]
fn unused_colour_slots_are_not_decoded() {
    // The middle slots may hold anything; only the mode's leading planes and
    // the alpha region are decompressed. A 16-bit plane in slot 3 would
    // skip the pattern if the decoder read every written slot.
    let mut channels = vec![
        channel(&[1, 2, 3, 4], 2, 2),
        channel(&[5, 6, 7, 8], 2, 2),
        channel(&[9, 10, 11, 12], 2, 2),
        channel_ex(&[0; 8], 2, 2, 12, 12),
    ];
    channels.extend(std::iter::repeat_n(unwritten(), 20));
    channels.push(unwritten());
    channels.push(channel(&[4, 4, 4, 4], 2, 2));
    let entry = pattern_raw("middle-slot", MODE_RGB, 24, &channels, (0, 0, 2, 2));

    let got = decode_patterns(&doc_with(tagged_patt(&list_block(&[entry]))));
    assert_eq!(got.len(), 1);
    assert_eq!(
        got[0].rgba,
        vec![1, 5, 9, 4, 2, 6, 10, 4, 3, 7, 11, 4, 4, 8, 12, 4,]
    );
}

#[test]
fn a_colour_slot_count_above_photoshop_layout_is_skipped() {
    let entry = pattern_raw("too-many", MODE_RGB, 25, &[], (0, 0, 2, 2));
    assert!(decode_patterns(&doc_with(tagged_patt(&list_block(&[entry])))).is_empty());
}

#[test]
fn rgb_pattern_with_a_missing_colour_plane_is_skipped() {
    let entry = pattern_raw(
        "hole",
        MODE_RGB,
        3,
        &[
            channel(&[1, 2, 3, 4], 2, 2),
            unwritten(),
            channel(&[9, 10, 11, 12], 2, 2),
            unwritten(),
            unwritten(),
        ],
        (0, 0, 2, 2),
    );
    assert!(decode_patterns(&doc_with(tagged_patt(&list_block(&[entry])))).is_empty());
}

#[test]
fn grayscale_pattern_ignores_an_extra_colour_slot() {
    // Two declared colour slots for a one-plane mode: the leading slot is
    // the pattern's grey and the extra slot is ignored without decoding.
    let entry = pattern_raw(
        "g2",
        MODE_GRAYSCALE,
        2,
        &[
            channel(&[1, 2, 3, 4], 2, 2),
            channel(&[5, 6, 7, 8], 2, 2),
            unwritten(),
            unwritten(),
        ],
        (0, 0, 2, 2),
    );
    let got = decode_patterns(&doc_with(tagged_patt(&list_block(&[entry]))));
    assert_eq!(got.len(), 1);
    assert_eq!(
        got[0].rgba,
        vec![1, 1, 1, 255, 2, 2, 2, 255, 3, 3, 3, 255, 4, 4, 4, 255,]
    );
}

fn pattern_indexed(
    id: &str,
    palette: &[u8; INDEXED_PALETTE_BYTES],
    footer: Option<(u16, u16)>,
    indices: &[u8],
    w: u32,
    h: u32,
) -> Vec<u8> {
    let mut body = Vec::new();
    body.extend_from_slice(&be32(1));
    body.extend_from_slice(&be32(MODE_INDEXED));
    body.extend_from_slice(&2u16.to_be_bytes());
    body.extend_from_slice(&2u16.to_be_bytes());
    body.extend_from_slice(&unicode("P"));
    body.extend_from_slice(&pascal(id));
    body.extend_from_slice(palette);
    if let Some((count, transparent)) = footer {
        body.extend_from_slice(&count.to_be_bytes());
        body.extend_from_slice(&transparent.to_be_bytes());
    }
    body.extend_from_slice(&be32(3));
    let mut list = Vec::new();
    for value in [0, 0, h, w] {
        list.extend_from_slice(&be32(value));
    }
    list.extend_from_slice(&be32(1));
    list.extend_from_slice(&channel(indices, w, h));
    list.extend_from_slice(&unwritten());
    list.extend_from_slice(&unwritten());
    body.extend_from_slice(&be32(list.len() as u32));
    body.extend_from_slice(&list);
    body
}

fn channel_rle(rows: &[Vec<u8>], w: u32, h: u32, depth: u16) -> Vec<u8> {
    let mut counts = Vec::new();
    let mut data = Vec::new();
    for row in rows {
        let mut encoded = vec![(row.len() - 1) as u8];
        encoded.extend_from_slice(row);
        counts.extend_from_slice(&(encoded.len() as u16).to_be_bytes());
        data.extend_from_slice(&encoded);
    }
    let mut payload = counts;
    payload.extend_from_slice(&data);
    let mut channel = Vec::new();
    channel.extend_from_slice(&be32(1));
    channel.extend_from_slice(&be32((23 + payload.len()) as u32));
    channel.extend_from_slice(&be32(depth as u32));
    for value in [0, 0, h, w] {
        channel.extend_from_slice(&be32(value));
    }
    channel.extend_from_slice(&depth.to_be_bytes());
    channel.push(1);
    channel.extend_from_slice(&payload);
    channel
}

fn two_by_two(mode: u32, planes: &[Vec<u8>], num_color: u32) -> Vec<u8> {
    let mut channels = planes.to_vec();
    channels.push(unwritten());
    channels.push(unwritten());
    pattern_raw("p", mode, num_color, &channels, (0, 0, 2, 2))
}

#[test]
fn bitmap_mode_decodes_set_bits_as_black() {
    let entry = two_by_two(
        MODE_BITMAP,
        &[channel_ex(&[0b1000_0000, 0b0100_0000], 2, 2, 1, 1)],
        1,
    );
    let got = decode_patterns(&doc_with(tagged_patt(&list_block(&[entry]))));
    assert_eq!(got.len(), 1);
    assert_eq!(
        got[0].rgba,
        vec![0, 0, 0, 255, 255, 255, 255, 255, 255, 255, 255, 255, 0, 0, 0, 255,]
    );
}

#[test]
fn indexed_mode_uses_interleaved_palette() {
    let mut palette = [0u8; INDEXED_PALETTE_BYTES];
    palette[..3].copy_from_slice(&[10, 20, 30]);
    palette[3..6].copy_from_slice(&[40, 50, 60]);
    let entry = pattern_indexed("indexed", &palette, Some((2, 1)), &[0, 1, 1, 0], 2, 2);
    let got = decode_patterns(&doc_with(tagged_patt(&list_block(&[entry]))));
    assert_eq!(got.len(), 1);
    assert_eq!(
        got[0].rgba,
        vec![10, 20, 30, 255, 40, 50, 60, 0, 40, 50, 60, 0, 10, 20, 30, 255,]
    );
}

#[test]
fn cmyk_mode_uses_inverted_ink_samples() {
    let entry = two_by_two(
        MODE_CMYK,
        &[
            channel(&[0, 255, 255, 255], 2, 2),
            channel(&[255, 255, 255, 255], 2, 2),
            channel(&[255, 255, 255, 255], 2, 2),
            channel(&[255, 255, 255, 255], 2, 2),
        ],
        4,
    );
    let got = decode_patterns(&doc_with(tagged_patt(&list_block(&[entry]))));
    assert_eq!(got.len(), 1);
    assert_eq!(&got[0].rgba[0..4], &[0, 255, 255, 255]);
}

#[test]
fn multichannel_and_duotone_use_the_first_plane() {
    for mode in [MODE_MULTICHANNEL, MODE_DUOTONE] {
        let entry = two_by_two(mode, &[channel(&[7, 8, 9, 10], 2, 2)], 1);
        let got = decode_patterns(&doc_with(tagged_patt(&list_block(&[entry]))));
        assert_eq!(got.len(), 1, "mode {mode}");
        assert_eq!(
            got[0].rgba,
            vec![7, 7, 7, 255, 8, 8, 8, 255, 9, 9, 9, 255, 10, 10, 10, 255]
        );
    }
}

#[test]
fn lab_mode_converts_through_d50() {
    let entry = two_by_two(
        MODE_LAB,
        &[
            channel(&[255, 255, 255, 255], 2, 2),
            channel(&[128, 128, 128, 128], 2, 2),
            channel(&[128, 128, 128, 128], 2, 2),
        ],
        3,
    );
    let got = decode_patterns(&doc_with(tagged_patt(&list_block(&[entry]))));
    assert_eq!(got.len(), 1);
    assert_eq!(&got[0].rgba[0..4], &[255, 255, 255, 255]);
}

#[test]
fn rgb16_samples_use_the_65535_range() {
    let red = [0x80, 0x00].repeat(4);
    let zero = [0u8; 8];
    let entry = two_by_two(
        MODE_RGB,
        &[
            channel_ex(&red, 2, 2, 16, 16),
            channel_ex(&zero, 2, 2, 16, 16),
            channel_ex(&zero, 2, 2, 16, 16),
        ],
        3,
    );
    let got = decode_patterns(&doc_with(tagged_patt(&list_block(&[entry]))));
    assert_eq!(got.len(), 1);
    assert_eq!(&got[0].rgba[0..4], &[128, 0, 0, 255]);
}

#[test]
fn rgb32_samples_use_float_range() {
    let red = 1.0f32.to_be_bytes().repeat(4);
    let zero = [0u8; 16];
    let entry = two_by_two(
        MODE_RGB,
        &[
            channel_ex(&red, 2, 2, 32, 32),
            channel_ex(&zero, 2, 2, 32, 32),
            channel_ex(&zero, 2, 2, 32, 32),
        ],
        3,
    );
    let got = decode_patterns(&doc_with(tagged_patt(&list_block(&[entry]))));
    assert_eq!(got.len(), 1);
    assert_eq!(&got[0].rgba[0..4], &[255, 0, 0, 255]);
}

#[test]
fn packbits_rgb16_decodes_rows() {
    let red_row = vec![0x80, 0x00, 0x80, 0x00];
    let zero_row = vec![0u8; 4];
    let entry = two_by_two(
        MODE_RGB,
        &[
            channel_rle(&[red_row.clone(), red_row], 2, 2, 16),
            channel_rle(&[zero_row.clone(), zero_row.clone()], 2, 2, 16),
            channel_rle(&[zero_row.clone(), zero_row], 2, 2, 16),
        ],
        3,
    );
    let got = decode_patterns(&doc_with(tagged_patt(&list_block(&[entry]))));
    assert_eq!(got.len(), 1);
    assert_eq!(&got[0].rgba[0..4], &[128, 0, 0, 255]);
}

#[test]
fn pixel_depth_wins_over_a_mismatched_primary_depth() {
    let red = [0x80, 0x00].repeat(4);
    let zero = [0u8; 8];
    let entry = two_by_two(
        MODE_RGB,
        &[
            channel_mismatched(&red, 2, 2, 8, 16),
            channel_ex(&zero, 2, 2, 16, 16),
            channel_ex(&zero, 2, 2, 16, 16),
        ],
        3,
    );
    let got = decode_patterns(&doc_with(tagged_patt(&list_block(&[entry]))));
    assert_eq!(got.len(), 1);
    assert_eq!(&got[0].rgba[0..4], &[128, 0, 0, 255]);
    assert_eq!(
        &got[0].rgba[4..8],
        &[128, 0, 0, 255],
        "the second sample is 16-bit, not the first four bytes as 8-bit"
    );
}

#[test]
fn indexed_palette_starting_with_the_version_bytes_decodes() {
    let mut palette = [0u8; INDEXED_PALETTE_BYTES];
    palette[..6].copy_from_slice(&[0, 0, 0, 3, 0, 0]);
    let entry = pattern_indexed(
        "indexed-version",
        &palette,
        Some((2, 1)),
        &[0, 1, 1, 0],
        2,
        2,
    );
    let got = decode_patterns(&doc_with(tagged_patt(&list_block(&[entry]))));
    assert_eq!(got.len(), 1);
    assert_eq!(
        got[0].rgba,
        vec![0, 0, 0, 255, 3, 0, 0, 0, 3, 0, 0, 0, 0, 0, 0, 255]
    );
}
