//! Bounded JP2 Part 1 colour and channel metadata.
use pictura_color::Profile;

#[derive(Clone)]
pub(super) struct Palette {
    pub rows: usize,
    pub bits: Vec<u8>,
    pub values: Vec<u16>,
}

#[derive(Clone, Copy)]
pub(super) struct Map {
    pub component: usize,
    pub palette_column: Option<usize>,
}

pub(super) struct Header<'a> {
    pub codestream: &'a [u8],
    pub colours: usize,
    pub width: u32,
    pub height: u32,
    pub order: Vec<usize>,
    pub component_bits: Vec<u8>,
    pub icc: Option<Vec<u8>>,
    pub palette: Option<Palette>,
    pub maps: Vec<Map>,
    pub alpha: Option<usize>,
    pub retainable: bool,
}

fn u16be(data: &[u8], at: usize) -> Option<u16> {
    Some(u16::from_be_bytes(
        data.get(at..at.checked_add(2)?)?.try_into().ok()?,
    ))
}
fn u32be(data: &[u8], at: usize) -> Option<u32> {
    Some(u32::from_be_bytes(
        data.get(at..at.checked_add(4)?)?.try_into().ok()?,
    ))
}

fn scan(mut data: &[u8]) -> Option<Vec<([u8; 4], &[u8])>> {
    let mut result = Vec::new();
    while !data.is_empty() {
        let len = u32be(data, 0)?;
        let kind: [u8; 4] = data.get(4..8)?.try_into().ok()?;
        let (header, end) = match len {
            0 => (8, data.len()),
            1 => (
                16,
                usize::try_from(u64::from_be_bytes(data.get(8..16)?.try_into().ok()?)).ok()?,
            ),
            n => (8, n as usize),
        };
        if end < header || end > data.len() {
            return None;
        }
        if result.len() >= 256 {
            return None;
        }
        result.push((kind, data.get(header..end)?));
        data = data.get(end..)?;
    }
    Some(result)
}

pub(super) const XMP_UUID: [u8; 16] = [
    0xbe, 0x7a, 0xcf, 0xcb, 0x97, 0xa9, 0x42, 0xe8, 0x9c, 0x71, 0x99, 0x94, 0x91, 0xe3, 0xaf, 0xac,
];
pub(super) const EXIF_UUID: [u8; 16] = *b"JpgTiffExif->JP2";
const ADOBE_EXIF_UUID: [u8; 16] = [
    0x05, 0x37, 0xcd, 0xab, 0x9d, 0x0c, 0x44, 0x31, 0xa7, 0x2a, 0xfa, 0x56, 0x1f, 0x2a, 0x11, 0x3e,
];
pub(super) const METADATA_LIMIT: usize = 1024 * 1024;

pub(super) fn exif_uuid(uuid: &[u8]) -> bool {
    uuid == EXIF_UUID || uuid == ADOBE_EXIF_UUID
}

pub(super) fn exif_tiff(data: &[u8]) -> Option<&[u8]> {
    let tiff = data.strip_prefix(b"Exif\0\0").unwrap_or(data);
    (tiff.starts_with(b"II*\0") || tiff.starts_with(b"MM\0*")).then_some(tiff)
}

pub(super) fn document_metadata(bytes: &[u8], limit: usize) -> Option<Vec<crate::ImageResource>> {
    if !bytes.starts_with(b"\0\0\0\x0cjP  \r\n\x87\n") {
        return Some(Vec::new());
    }
    let boxes = scan(bytes)?;
    let mut resources = Vec::new();
    let mut total = 0usize;
    for (kind, body) in boxes {
        if kind != *b"uuid" || body.len() < 16 {
            continue;
        }
        let id = if body[..16] == XMP_UUID {
            crate::XMP_METADATA
        } else if exif_uuid(&body[..16]) {
            crate::EXIF_DATA_1
        } else {
            continue;
        };
        if resources.iter().any(|r: &crate::ImageResource| r.id == id) {
            continue;
        }
        let payload = &body[16..];
        let data = if id == crate::EXIF_DATA_1 {
            let Some(tiff) = exif_tiff(payload) else {
                continue;
            };
            tiff
        } else {
            payload
        };
        let next = total.checked_add(data.len())?;
        if next > limit {
            continue;
        }
        total = next;
        resources.push(crate::frame_image_resource(id, "", data));
    }
    Some(resources)
}

fn one<'a>(boxes: &[([u8; 4], &'a [u8])], tag: &[u8; 4]) -> Option<&'a [u8]> {
    let mut matches = boxes.iter().filter(|(kind, _)| kind == tag);
    let body = matches.next()?.1;
    if matches.next().is_some() {
        return None;
    }
    Some(body)
}

fn optional<'a>(boxes: &[([u8; 4], &'a [u8])], tag: &[u8; 4]) -> Option<Option<&'a [u8]>> {
    let mut matches = boxes.iter().filter(|(kind, _)| kind == tag);
    let body = matches.next().map(|(_, body)| *body);
    if matches.next().is_some() {
        return None;
    }
    Some(body)
}

fn profile_color(body: &[u8]) -> Option<(usize, Option<Vec<u8>>)> {
    match *body.first()? {
        1 if body.len() == 7 => match u32be(body, 3)? {
            16 => Some((3, None)),
            17 => Some((1, None)),
            _ => None,
        },
        2 if body.len() > 3 && body.len() <= 1024 * 1024 => {
            let icc = body.get(3..)?;
            let colours = match icc.get(16..20)? {
                b"GRAY" => 1,
                b"RGB " => 3,
                _ => return None,
            };
            let profile = Profile::from_icc(icc).ok()?;
            if usize::from(profile.channels()?) != colours {
                return None;
            }
            Some((colours, Some(icc.to_vec())))
        }
        _ => None,
    }
}

fn read_palette(body: &[u8]) -> Option<Palette> {
    let rows = usize::from(u16be(body, 0)?);
    let cols = usize::from(*body.get(2)?);
    if rows == 0 || rows > 1024 || cols == 0 || cols > 4 {
        return None;
    }
    let descriptors = body.get(3..3 + cols)?;
    let mut bits = Vec::with_capacity(cols);
    for &desc in descriptors {
        let bits_per = (desc & 0x7f) + 1;
        if desc & 0x80 != 0 || !matches!(bits_per, 8 | 16) {
            return None;
        }
        bits.push(bits_per);
    }
    let mut at = 3 + cols;
    let mut values = Vec::with_capacity(rows.checked_mul(cols)?);
    for _ in 0..rows {
        for &bits_per in &bits {
            let value = if bits_per == 8 {
                u16::from(*body.get(at)?)
            } else {
                u16be(body, at)?
            };
            at = at.checked_add(usize::from(bits_per / 8))?;
            values.push(value);
        }
    }
    if at != body.len() {
        return None;
    }
    Some(Palette { rows, bits, values })
}

fn read_maps(body: &[u8], palette: &Palette) -> Option<Vec<Map>> {
    if body.is_empty() || !body.len().is_multiple_of(4) || body.len() / 4 > 4 {
        return None;
    }
    body.as_chunks::<4>()
        .0
        .iter()
        .map(|row| {
            let component = usize::from(u16::from_be_bytes([row[0], row[1]]));
            let palette_column = match row[2] {
                0 if row[3] == 0 => None,
                1 if usize::from(row[3]) < palette.bits.len() => Some(usize::from(row[3])),
                _ => return None,
            };
            Some(Map {
                component,
                palette_column,
            })
        })
        .collect()
}

fn channel_order(
    cdef: Option<&[u8]>,
    channels: usize,
    colours: usize,
) -> Option<(Vec<usize>, Option<usize>)> {
    let Some(body) = cdef else {
        return (channels == colours).then(|| ((0..channels).collect(), None));
    };
    let count = usize::from(u16be(body, 0)?);
    if count != channels || body.len() != 2usize.checked_add(count.checked_mul(6)?)? {
        return None;
    }
    let mut order = vec![None; colours];
    let mut alpha = None;
    let mut seen = vec![false; channels];
    for row in body.get(2..)?.as_chunks::<6>().0 {
        let channel = usize::from(u16be(row, 0)?);
        let kind = u16be(row, 2)?;
        let association = usize::from(u16be(row, 4)?);
        if channel >= channels || seen[channel] {
            return None;
        }
        seen[channel] = true;
        if kind == 1 && association == 0 && alpha.is_none() {
            alpha = Some(channel);
        } else if kind == 0
            && association > 0
            && association <= colours
            && order[association - 1].is_none()
        {
            order[association - 1] = Some(channel);
        } else {
            return None;
        }
    }
    if channels != colours + usize::from(alpha.is_some()) {
        return None;
    }
    let mut order: Vec<usize> = order.into_iter().collect::<Option<_>>()?;
    if let Some(channel) = alpha {
        order.push(channel);
    }
    Some((order, alpha))
}

pub(super) fn header(bytes: &[u8]) -> Option<Header<'_>> {
    let boxes = scan(bytes)?;
    if one(&boxes, b"jP  ")? != b"\r\n\x87\n" {
        return None;
    }
    let ftyp = one(&boxes, b"ftyp")?;
    if ftyp.get(..4)? != b"jp2 " || ftyp.len() < 12 {
        return None;
    }
    let h = scan(one(&boxes, b"jp2h")?)?;
    one(&h, b"ihdr")?;
    let (colours, icc) = profile_color(one(&h, b"colr")?)?;
    let pclr = optional(&h, b"pclr")?;
    let cmap = optional(&h, b"cmap")?;
    let (palette, maps) = match (pclr, cmap) {
        (None, None) => (None, Vec::new()),
        (Some(p), Some(m)) => {
            let p = read_palette(p)?;
            let maps = read_maps(m, &p)?;
            (Some(p), maps)
        }
        _ => return None,
    };
    let ihdr = one(&h, b"ihdr")?;
    let raw_count = usize::from(u16be(ihdr, 8)?);
    if !(1..=4).contains(&raw_count) || ihdr.len() != 14 || ihdr[11] != 7 {
        return None;
    }
    let bpcc = optional(&h, b"bpcc")?;
    let component_bits = if ihdr[10] == 255 {
        let values = bpcc?;
        if values.len() != raw_count {
            return None;
        }
        values.to_vec()
    } else {
        if bpcc.is_some() {
            return None;
        }
        vec![ihdr[10]; raw_count]
    };
    let channels = if palette.is_some() {
        maps.len()
    } else {
        raw_count
    };
    let cdef = optional(&h, b"cdef")?;
    let (order, alpha) = channel_order(cdef, channels, colours)?;
    let height = u32be(ihdr, 0)?;
    let width = u32be(ihdr, 4)?;
    let metadata_bytes = boxes
        .iter()
        .filter(|(k, _)| k == b"uuid")
        .try_fold(0usize, |total, (_, body)| {
            total.checked_add(body.len().saturating_sub(16))
        });
    let retainable = metadata_bytes.is_some_and(|n| n <= METADATA_LIMIT)
        && boxes.iter().all(|(k, body)| {
            matches!(k, b"jP  " | b"ftyp" | b"jp2h" | b"jp2c")
                || (k == b"uuid"
                    && body.len() >= 16
                    && (body[..16] == XMP_UUID
                        || (exif_uuid(&body[..16]) && exif_tiff(&body[16..]).is_some())))
        })
        && h.iter()
            .all(|(k, _)| matches!(k, b"ihdr" | b"colr" | b"pclr" | b"cmap" | b"cdef" | b"bpcc"));
    Some(Header {
        codestream: one(&boxes, b"jp2c")?,
        colours,
        width,
        height,
        order,
        component_bits,
        icc,
        palette,
        maps,
        alpha,
        retainable,
    })
}
