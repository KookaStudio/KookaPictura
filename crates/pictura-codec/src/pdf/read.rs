//! Reopening a Photoshop PDF with its layers: Pictura's own (the PSD payload
//! the writer embeds under `/PieceInfo /Pictura`, design D6) and Photoshop's
//! (its `/PieceInfo /AdobePhotoshop` editing data, rebuilt into a PSD),
//! decrypting a password-protected one first. Any other PDF goes through
//! `import` (#627).

use std::collections::HashSet;

use super::import::objects::{decode_stream, Dict, Object, PdfObjects, Unlock};
use super::photoshop_channels::{
    channel_resources, read_alph, without_channel_resources, ExtraChannel,
};
use crate::probe::ImageBudget;

/// The widest or tallest composite a rebuilt PSD header can carry (version 1).
const MAX_EDITING_DIMENSION: i64 = 30_000;

/// What a PDF's editing data opens as.
#[derive(Debug, PartialEq, Eq)]
pub enum EditingPsd {
    Psd(Vec<u8>),
    /// No editing data that can be read: import the PDF instead.
    Absent,
    /// Encrypted, and the password opens neither its user nor owner entry.
    Locked,
}

/// The PSD from a PDF's editing data (Pictura's payload, else Photoshop's),
/// decrypting an encrypted file with `password`. The empty password opens a
/// file that has only a permissions password.
pub fn editing_psd(pdf: &[u8], password: &str) -> EditingPsd {
    if let Some(psd) = embedded_psd(pdf).or_else(|| photoshop_psd(pdf)) {
        return EditingPsd::Psd(psd);
    }
    if !pdf.starts_with(b"%PDF-") || find(pdf, b"/Encrypt", 0).is_none() {
        return EditingPsd::Absent;
    }
    let Some(mut file) = PdfObjects::parse(pdf) else {
        return EditingPsd::Absent;
    };
    match file.decrypt(password) {
        Unlock::Open => {}
        Unlock::WrongPassword => return EditingPsd::Locked,
        Unlock::Unsupported => return EditingPsd::Absent,
    }
    pictura_psd_in(&file)
        .or_else(|| photoshop_psd_in(&file))
        .map_or(EditingPsd::Absent, EditingPsd::Psd)
}

/// The first leaf page's `/PieceInfo /<owner> /Private` dictionary. A page
/// tree that loops back on itself has no first leaf.
pub(super) fn private_data<'a>(file: &'a PdfObjects, owner: &str) -> Option<&'a Dict> {
    let catalog = file.resolve_dict(file.trailer.get("Root"))?;
    let mut node = file.resolve_dict(catalog.get("Pages"))?;
    let mut visited = HashSet::new();
    while let Some(Object::Array(kids)) = node.get("Kids").map(|k| file.resolve(k)) {
        let kid = kids.first()?;
        if let Object::Ref(num) = kid {
            if !visited.insert(*num) {
                return None;
            }
        }
        node = file.resolve_dict(Some(kid))?;
    }
    file.resolve_dict(
        file.resolve_dict(file.resolve_dict(node.get("PieceInfo"))?.get(owner))?
            .get("Private"),
    )
}

/// Pictura's payload read through the object reader (an encrypted file,
/// once decrypted).
fn pictura_psd_in(file: &PdfObjects) -> Option<Vec<u8>> {
    match file.resolve(private_data(file, "Pictura")?.get("PSD")?) {
        Object::Stream(dict, data) => {
            decode_stream(file, dict, data).filter(|psd| psd.starts_with(b"8BPS"))
        }
        _ => None,
    }
}

fn find(haystack: &[u8], needle: &[u8], from: usize) -> Option<usize> {
    haystack
        .get(from..)?
        .windows(needle.len())
        .position(|w| w == needle)
        .map(|i| i + from)
}

/// The embedded PSD bytes of an unencrypted Pictura Photoshop PDF, or `None`
/// for any other file (no payload, encrypted, or malformed).
pub fn embedded_psd(pdf: &[u8]) -> Option<Vec<u8>> {
    if !pdf.starts_with(b"%PDF-") || find(pdf, b"/Encrypt", 0).is_some() {
        return None;
    }
    let marker = find(pdf, b"/Subtype /PicturaPSD", 0)?;
    let dict_end = find(pdf, b">>", marker)?;
    let length_at = find(&pdf[..dict_end], b"/Length ", marker)? + b"/Length ".len();
    let digits = pdf[length_at..dict_end]
        .iter()
        .take_while(|b| b.is_ascii_digit())
        .count();
    let length: usize = std::str::from_utf8(&pdf[length_at..length_at + digits])
        .ok()?
        .parse()
        .ok()?;
    let start = find(pdf, b"stream\n", dict_end)? + b"stream\n".len();
    let data = pdf.get(start..start.checked_add(length)?)?;
    let psd = inflate_payload(data, ImageBudget::default().max_alloc_bytes)?;
    psd.starts_with(b"8BPS").then_some(psd)
}

/// Inflate an embedded PSD payload, or `None` past `limit` bytes or on a
/// damaged stream.
fn inflate_payload(data: &[u8], limit: u64) -> Option<Vec<u8>> {
    use std::io::Read as _;
    let mut psd = Vec::new();
    flate2::read::ZlibDecoder::new(data)
        .take(limit.saturating_add(1))
        .read_to_end(&mut psd)
        .ok()?;
    (psd.len() as u64 <= limit).then_some(psd)
}

/// A PSD rebuilt from the editing data Photoshop stores in a PDF saved with
/// Preserve Photoshop Editing Capabilities, or `None` for any other file.
///
/// The first page's `/PieceInfo /AdobePhotoshop /Private` dictionary holds
/// `/ImageResources` (a PSD image-resources section), `/StandardImageFileData`
/// (the layer data as the tagged blocks a layered TIFF carries: `Layr`, then
/// `LMsk`, then additional layer information, each padded to 4 bytes), and
/// `/CompositeImage` (the flattened image, whose size, colour space, and depth
/// give the PSD header). Layout read from Photoshop's own output; Adobe does
/// not publish it.
///
/// ponytail: Gray, RGB, CMYK, and Lab composites at 8 or 16 bits; an Indexed,
/// Bitmap, Duotone, or Multichannel source is `None` and imports flattened
/// instead. An encrypted file is `None` here; `editing_psd` decrypts it.
pub fn photoshop_psd(pdf: &[u8]) -> Option<Vec<u8>> {
    if !pdf.starts_with(b"%PDF-") || find(pdf, b"/AdobePhotoshop", 0).is_none() {
        return None;
    }
    let file = PdfObjects::parse(pdf)?;
    if file.encrypted() {
        return None;
    }
    photoshop_psd_in(&file)
}

pub(super) fn photoshop_psd_in(file: &PdfObjects) -> Option<Vec<u8>> {
    let private = private_data(file, "AdobePhotoshop")?;
    let stream = |key: &str| -> Option<(Dict, Vec<u8>)> {
        match file.resolve(private.get(key)?) {
            Object::Stream(dict, data) => Some((dict.clone(), decode_stream(file, dict, data)?)),
            _ => None,
        }
    };
    let (_, resources) = stream("ImageResources")?;
    let (_, blocks) = stream("StandardImageFileData")?;
    let Object::Stream(composite_dict, composite_raw) =
        file.resolve(private.get("CompositeImage")?)
    else {
        return None;
    };

    let int = |key: &str| {
        composite_dict
            .get(key)
            .map(|v| file.resolve(v))
            .and_then(Object::as_int)
    };
    let (width, height, depth) = (int("Width")?, int("Height")?, int("BitsPerComponent")?);
    if !matches!(depth, 1 | 8 | 16)
        || !(1..=MAX_EDITING_DIMENSION).contains(&width)
        || !(1..=MAX_EDITING_DIMENSION).contains(&height)
    {
        return None;
    }
    let space = composite_dict.get("ColorSpace")?;
    let Composite {
        channels,
        mode,
        color_mode_data,
    } = composite_mode(file, space, depth, &resources)?;
    let (w, h) = (width as usize, height as usize);
    let composite = if mode == MODE_BITMAP {
        bitmap_rows(file, composite_dict, composite_raw, w, h)?
    } else {
        decode_stream(file, composite_dict, composite_raw)?
    };
    let bytes = depth as usize / 8;
    let pixels = w * h;
    let plane = (w * depth as usize).div_ceil(8) * h;
    if composite.len() < plane.checked_mul(channels)? {
        return None;
    }

    let mut layer_info = None;
    let mut global_mask = Vec::new();
    let mut alph = None;
    let mut tagged = Vec::new();
    let mut at = 0;
    while at + 12 <= blocks.len() {
        let signature = &blocks[at..at + 4];
        if signature != b"8BIM" && signature != b"8B64" {
            return None;
        }
        let key = &blocks[at + 4..at + 8];
        let len = u32::from_be_bytes(blocks[at + 8..at + 12].try_into().ok()?) as usize;
        let data = blocks.get(at + 12..at + 12 + len)?;
        match key {
            b"Layr" => layer_info = Some(data.to_vec()),
            b"LMsk" => global_mask = data.to_vec(),
            b"Alph" => alph = Some(data),
            _ => {
                tagged.extend_from_slice(&blocks[at..at + 12]);
                tagged.extend_from_slice(data);
                tagged.resize(tagged.len() + (4 - len % 4) % 4, 0);
            }
        }
        at += 12 + len;
        at += (4 - at % 4) % 4;
    }
    let mut layer_info = layer_info.unwrap_or_default();
    if layer_info.len() % 2 == 1 {
        layer_info.push(0);
    }
    let extras = match alph {
        Some(block) if depth == 8 => extra_planes(file, private, block, w, h)?,
        _ => Vec::new(),
    };
    let resources = if extras.is_empty() {
        resources
    } else {
        let described: Vec<_> = extras.iter().map(|(c, _)| c.clone()).collect();
        [
            without_channel_resources(&resources),
            channel_resources(&described),
        ]
        .concat()
    };

    // Every length below must fit its PSD field; a larger one is refused,
    // never truncated into a different file.
    let section = 4 + layer_info.len() + 4 + global_mask.len() + tagged.len();
    u32::try_from(section).ok()?;
    u32::try_from(resources.len()).ok()?;
    let u16b = |v: usize| (v as u16).to_be_bytes();
    let u32b = |v: usize| (v as u32).to_be_bytes();
    let mut psd = b"8BPS".to_vec();
    psd.extend_from_slice(&u16b(1));
    psd.extend_from_slice(&[0; 6]);
    psd.extend_from_slice(&u16b(channels + extras.len()));
    psd.extend_from_slice(&u32b(height as usize));
    psd.extend_from_slice(&u32b(width as usize));
    psd.extend_from_slice(&u16b(depth as usize));
    psd.extend_from_slice(&u16b(mode));
    psd.extend_from_slice(&u32b(color_mode_data.len()));
    psd.extend_from_slice(&color_mode_data);
    psd.extend_from_slice(&u32b(resources.len()));
    psd.extend_from_slice(&resources);
    psd.extend_from_slice(&u32b(section));
    psd.extend_from_slice(&u32b(layer_info.len()));
    psd.extend_from_slice(&layer_info);
    psd.extend_from_slice(&u32b(global_mask.len()));
    psd.extend_from_slice(&global_mask);
    psd.extend_from_slice(&tagged);
    // Raw planar image data from the interleaved composite.
    psd.extend_from_slice(&u16b(0));
    if channels == 1 {
        psd.extend_from_slice(&composite[..plane]);
    } else {
        // PSD stores CMYK as ink-inverted values; PDF DeviceCMYK is ink amount.
        let invert = mode == 4;
        for c in 0..channels {
            for p in 0..pixels {
                let at = (p * channels + c) * bytes;
                for b in 0..bytes {
                    let v = composite[at + b];
                    psd.push(if invert { 255 - v } else { v });
                }
            }
        }
    }
    for (_, plane) in &extras {
        psd.extend_from_slice(plane);
    }
    Some(psd)
}

/// The extra channels of an `Alph` block with their planes: an alpha's from
/// its `data` item, each spot's from the next `/SpotChannels` image, whose
/// samples are the PSD's stored values (OpenSpec change
/// `photoshop-pdf-remaining-editing-data`, design D7).
fn extra_planes(
    file: &PdfObjects,
    private: &Dict,
    block: &[u8],
    width: usize,
    height: usize,
) -> Option<Vec<(ExtraChannel, Vec<u8>)>> {
    let mut spots = match private.get("SpotChannels") {
        Some(spots) => {
            let images = file.resolve_dict(file.resolve_dict(Some(spots))?.get("XObject"))?;
            images
                .0
                .iter()
                .map(|(_, image)| match file.resolve(image) {
                    Object::Stream(dict, data) => decode_stream(file, dict, data),
                    _ => None,
                })
                .collect::<Option<Vec<_>>>()?
        }
        None => Vec::new(),
    }
    .into_iter();
    read_alph(block, width, height)?
        .into_iter()
        .map(|read| {
            let plane = match read.plane {
                Some(plane) => plane,
                None => spots.next()?,
            };
            (plane.len() >= width * height)
                .then(|| (read.channel, plane[..width * height].to_vec()))
        })
        .collect()
}

const MODE_BITMAP: usize = 0;

/// What the composite's colour space says about the PSD it came from.
struct Composite {
    channels: usize,
    mode: usize,
    color_mode_data: Vec<u8>,
}

/// The PSD channel count, colour-mode number, and colour-mode data for a
/// composite's colour space and depth, or `None` for a space the rebuild does
/// not handle. Indexed over `DeviceN` is Duotone, whose options travel in
/// image resource 1018 (OpenSpec change `photoshop-pdf-remaining-editing-data`).
fn composite_mode(
    file: &PdfObjects,
    space: &Object,
    depth: i64,
    resources: &[u8],
) -> Option<Composite> {
    let plain = |channels, mode| {
        Some(Composite {
            channels,
            mode,
            color_mode_data: Vec::new(),
        })
    };
    let found = match file.resolve(space) {
        Object::Name(n) if n == b"DeviceGray" && depth == 1 => plain(1, MODE_BITMAP),
        Object::Name(n) if n == b"DeviceGray" => plain(1, 1),
        Object::Name(n) if n == b"DeviceRGB" => plain(3, 3),
        Object::Name(n) if n == b"DeviceCMYK" => plain(4, 4),
        Object::Array(items) => match items.first() {
            Some(name) if name.is_name("Lab") => plain(3, 9),
            Some(name) if name.is_name("ICCBased") => {
                let n = file
                    .resolve_dict(items.get(1))?
                    .get("N")
                    .and_then(Object::as_int)?;
                match n {
                    1 => plain(1, 1),
                    3 => plain(3, 3),
                    4 => plain(4, 4),
                    _ => None,
                }
            }
            Some(name) if name.is_name("Indexed") && depth == 8 => indexed(file, items, resources),
            _ => None,
        },
        _ => None,
    }?;
    // Depth 1 is Bitmap's alone, and Bitmap has no other depth.
    ((depth == 1) == (found.mode == MODE_BITMAP)).then_some(found)
}

/// Indexed over `DeviceN` is Duotone; any other base is an Indexed palette,
/// rebuilt plane-major as the PSD's colour-mode data.
fn indexed(file: &PdfObjects, items: &[Object], resources: &[u8]) -> Option<Composite> {
    let base = file.resolve(items.get(1)?);
    if let Object::Array(base) = base {
        if base.first().is_some_and(|n| n.is_name("DeviceN")) {
            let (found, _) = crate::image_resources::decode_section(resources);
            let options = found.into_iter().find(|r| r.id == 1018)?.data;
            // The PSD section leads with the version the resource leaves out.
            return Some(Composite {
                channels: 1,
                mode: 8,
                color_mode_data: [&1u16.to_be_bytes()[..], &options].concat(),
            });
        }
    }
    let hival = usize::try_from(file.resolve(items.get(2)?).as_int()?)
        .ok()?
        .min(255);
    let lookup = match file.resolve(items.get(3)?) {
        Object::Str(bytes) => bytes.clone(),
        Object::Stream(dict, data) => decode_stream(file, dict, data)?,
        _ => return None,
    };
    let mut palette = vec![0u8; 768];
    for (i, rgb) in lookup.as_chunks::<3>().0.iter().take(hival + 1).enumerate() {
        for (c, &v) in rgb.iter().enumerate() {
            palette[c * 256 + i] = v;
        }
    }
    Some(Composite {
        channels: 1,
        mode: 2,
        color_mode_data: palette,
    })
}

/// A Bitmap composite as PSD rows, packed with 1 = black: Photoshop writes it
/// as CCITT Group 4 with `BlackIs1 false`; an unfiltered or Flate 1-bit
/// DeviceGray image has 1 = white.
fn bitmap_rows(
    file: &PdfObjects,
    dict: &Dict,
    data: &[u8],
    width: usize,
    height: usize,
) -> Option<Vec<u8>> {
    let row = width.div_ceil(8);
    let ccitt = dict
        .get("Filter")
        .is_some_and(|f| file.resolve(f).is_name("CCITTFaxDecode"));
    if !ccitt {
        let mut rows = decode_stream(file, dict, data)?;
        rows.iter_mut().for_each(|b| *b = !*b);
        return Some(rows);
    }
    let parms = file.resolve_dict(dict.get("DecodeParms"))?;
    let int = |key| parms.get(key).and_then(Object::as_int);
    if int("K") != Some(-1) || matches!(parms.get("BlackIs1"), Some(Object::Bool(true))) {
        return None;
    }
    // Rows are packed as they decode, so a damaged or short stream fails
    // before the whole image is allocated.
    let mut out = Vec::new();
    super::ccitt::decode_g4(data, width, height, |pixels| {
        let at = out.len();
        out.resize(at + row, 0);
        for (x, _) in pixels.iter().enumerate().filter(|(_, black)| **black) {
            out[at + x / 8] |= 0x80 >> (x % 8);
        }
    })?;
    Some(out)
}

#[cfg(test)]
mod tests {
    use super::*;

    fn zlib(data: &[u8]) -> Vec<u8> {
        use std::io::Write as _;
        let mut enc = flate2::write::ZlibEncoder::new(Vec::new(), flate2::Compression::fast());
        enc.write_all(data).unwrap();
        enc.finish().unwrap()
    }

    #[test]
    fn an_embedded_payload_past_the_limit_is_refused() {
        let payload = zlib(&[0u8; 4096]);
        assert_eq!(inflate_payload(&payload, 4096).map(|p| p.len()), Some(4096));
        assert_eq!(inflate_payload(&payload, 4095), None);
    }

    /// A one-page PDF whose page `PieceInfo /AdobePhotoshop /Private` holds
    /// the three editing streams, the composite with `composite` as its dict.
    fn photoshop_pdf(composite: &str, pages: &str) -> Vec<u8> {
        let mut pdf = b"%PDF-1.7\n".to_vec();
        let objects = [
            "<< /Type /Catalog /Pages 2 0 R >>".to_string(),
            pages.to_string(),
            "<< /Type /Page /Parent 2 0 R /PieceInfo << /AdobePhotoshop << /Private 4 0 R >> >> >>"
                .to_string(),
            "<< /ImageResources 5 0 R /StandardImageFileData 6 0 R /CompositeImage 7 0 R >>"
                .to_string(),
        ];
        for (i, body) in objects.iter().enumerate() {
            pdf.extend_from_slice(format!("{} 0 obj\n{body}\nendobj\n", i + 1).as_bytes());
        }
        for (num, dict, data) in [
            (5, "<< /Length 0 >>", &b""[..]),
            (6, "<< /Length 0 >>", &b""[..]),
            (7, composite, &[0u8; 6][..]),
        ] {
            pdf.extend_from_slice(format!("{num} 0 obj\n{dict}\nstream\n").as_bytes());
            pdf.extend_from_slice(data);
            pdf.extend_from_slice(b"\nendstream\nendobj\n");
        }
        pdf.extend_from_slice(b"trailer\n<< /Root 1 0 R >>\n%%EOF\n");
        pdf
    }

    #[test]
    fn an_overflowing_composite_size_is_refused() {
        // Width 2^62 + 1 wrapped `width * height * bytes` past the 6-byte
        // composite before the dimension cap (#844 H4).
        let pdf = photoshop_pdf(
            "<< /Length 6 /Width 4611686018427387905 /Height 2 /BitsPerComponent 8 /ColorSpace /DeviceGray >>",
            "<< /Type /Pages /Kids [3 0 R] /Count 1 >>",
        );
        assert_eq!(photoshop_psd(&pdf), None);
        let fits = photoshop_pdf(
            "<< /Length 6 /Width 3 /Height 2 /BitsPerComponent 8 /ColorSpace /DeviceGray >>",
            "<< /Type /Pages /Kids [3 0 R] /Count 1 >>",
        );
        assert!(photoshop_psd(&fits).is_some_and(|psd| psd.starts_with(b"8BPS")));
    }

    #[test]
    fn a_self_referential_page_tree_ends() {
        // `/Kids [2 0 R]` on the Pages node itself looped forever (#844 H6).
        let pdf = photoshop_pdf(
            "<< /Length 6 /Width 3 /Height 2 /BitsPerComponent 8 /ColorSpace /DeviceGray >>",
            "<< /Type /Pages /Kids [2 0 R] /Count 1 >>",
        );
        assert_eq!(photoshop_psd(&pdf), None);
    }
}
