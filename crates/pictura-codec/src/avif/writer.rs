//! The AVIF container around encoded AV1 still frames (#1834): `ftyp`, a
//! `meta` item graph (colour, alpha, Exif, XMP), and `mdat`.

use rav1e::color::ChromaSampling;

/// One encoded AV1 item: its payload and its `av1C` record.
pub(crate) struct Image {
    pub data: Vec<u8>,
    pub config: Vec<u8>,
}

/// The colour description written for the colour item.
pub(crate) struct Colour<'a> {
    pub primaries: u16,
    pub transfer: u16,
    pub matrix: u16,
    pub icc: Option<&'a [u8]>,
}

pub(crate) struct Metadata<'a> {
    /// The EXIF TIFF block, from its byte-order mark.
    pub exif: Option<&'a [u8]>,
    pub xmp: Option<&'a [u8]>,
}

const ALPHA_URN: &[u8] = b"urn:mpeg:mpegB:cicp:systems:auxiliary:alpha";

fn boxed(kind: &[u8; 4], body: &[u8]) -> Vec<u8> {
    let mut out = Vec::with_capacity(body.len() + 16);
    match u32::try_from(body.len() + 8) {
        Ok(size) => out.extend_from_slice(&size.to_be_bytes()),
        Err(_) => out.extend_from_slice(&1u32.to_be_bytes()),
    }
    out.extend_from_slice(kind);
    if u32::try_from(body.len() + 8).is_err() {
        out.extend_from_slice(&(body.len() as u64 + 16).to_be_bytes());
    }
    out.extend_from_slice(body);
    out
}

fn full(kind: &[u8; 4], version: u8, flags: u32, body: &[u8]) -> Vec<u8> {
    let mut payload = ((u32::from(version) << 24) | flags).to_be_bytes().to_vec();
    payload.extend_from_slice(body);
    boxed(kind, &payload)
}

struct Item<'a> {
    id: u16,
    kind: &'a [u8; 4],
    content_type: Option<&'a [u8]>,
    hidden: bool,
    data: Vec<u8>,
    /// 1-based `ipco` indices with their essential flag.
    properties: Vec<(u8, bool)>,
}

/// Write the container. `chroma` is the colour item's sampling and `bits`
/// its depth (8 or 10); the alpha item, when present, is monochrome at the
/// same depth.
#[allow(clippy::too_many_arguments)]
pub(crate) fn write(
    width: u32,
    height: u32,
    bits: u8,
    chroma: ChromaSampling,
    color: &Image,
    alpha: Option<&Image>,
    colour: Colour<'_>,
    metadata: Metadata<'_>,
) -> Vec<u8> {
    let mono = chroma == ChromaSampling::Cs400;
    let mut properties: Vec<Vec<u8>> = Vec::new();
    let mut add = |property: Vec<u8>| -> u8 {
        properties.push(property);
        properties.len() as u8
    };
    let mut size = width.to_be_bytes().to_vec();
    size.extend_from_slice(&height.to_be_bytes());
    let ispe = add(full(b"ispe", 0, 0, &size));
    let channels = if mono { 1 } else { 3 };
    let mut pixi_body = vec![channels];
    pixi_body.extend(std::iter::repeat_n(bits, usize::from(channels)));
    let pixi = add(full(b"pixi", 0, 0, &pixi_body));
    let av1c = add(boxed(b"av1C", &color.config));
    let mut nclx = b"nclx".to_vec();
    for v in [colour.primaries, colour.transfer, colour.matrix] {
        nclx.extend_from_slice(&v.to_be_bytes());
    }
    nclx.push(0x80);
    let nclx = add(boxed(b"colr", &nclx));
    let mut color_props = vec![(ispe, false), (pixi, false), (av1c, true), (nclx, false)];
    if let Some(icc) = colour.icc {
        let mut prof = b"prof".to_vec();
        prof.extend_from_slice(icc);
        color_props.push((add(boxed(b"colr", &prof)), false));
    }
    let mut items = vec![Item {
        id: 1,
        kind: b"av01",
        content_type: None,
        hidden: false,
        data: color.data.clone(),
        properties: color_props,
    }];
    let mut refs: Vec<(&[u8; 4], u16)> = Vec::new();
    if let Some(alpha) = alpha {
        let pixi = add(full(b"pixi", 0, 0, &[1, bits]));
        let av1c = add(boxed(b"av1C", &alpha.config));
        let mut urn = ALPHA_URN.to_vec();
        urn.push(0);
        let auxc = add(full(b"auxC", 0, 0, &urn));
        items.push(Item {
            id: 2,
            kind: b"av01",
            content_type: None,
            hidden: true,
            data: alpha.data.clone(),
            properties: vec![(ispe, false), (pixi, false), (av1c, true), (auxc, true)],
        });
        refs.push((b"auxl", 2));
    }
    if let Some(exif) = metadata.exif {
        let id = items.len() as u16 + 1;
        let mut data = 0u32.to_be_bytes().to_vec();
        data.extend_from_slice(exif);
        items.push(Item {
            id,
            kind: b"Exif",
            content_type: None,
            hidden: true,
            data,
            properties: Vec::new(),
        });
        refs.push((b"cdsc", id));
    }
    if let Some(xmp) = metadata.xmp {
        let id = items.len() as u16 + 1;
        items.push(Item {
            id,
            kind: b"mime",
            content_type: Some(b"application/rdf+xml"),
            hidden: true,
            data: xmp.to_vec(),
            properties: Vec::new(),
        });
        refs.push((b"cdsc", id));
    }

    let mut brands = b"avif\0\0\0\0avifmif1miaf".to_vec();
    if bits <= 10 {
        brands.extend_from_slice(if matches!(chroma, ChromaSampling::Cs444) {
            b"MA1A"
        } else {
            b"MA1B"
        });
    }
    let ftyp = boxed(b"ftyp", &brands);
    let hdlr = full(b"hdlr", 0, 0, b"\0\0\0\0pict\0\0\0\0\0\0\0\0\0\0\0\0\0");
    let pitm = full(b"pitm", 0, 0, &1u16.to_be_bytes());
    let mut infe = (items.len() as u16).to_be_bytes().to_vec();
    for item in &items {
        let mut body = item.id.to_be_bytes().to_vec();
        body.extend_from_slice(&0u16.to_be_bytes());
        body.extend_from_slice(item.kind);
        body.push(0);
        if let Some(content_type) = item.content_type {
            body.extend_from_slice(content_type);
            body.push(0);
        }
        infe.extend(full(b"infe", 2, u32::from(item.hidden), &body));
    }
    let iinf = full(b"iinf", 0, 0, &infe);
    let mut iref_body = Vec::new();
    for (kind, from) in &refs {
        let mut body = from.to_be_bytes().to_vec();
        body.extend_from_slice(&1u16.to_be_bytes());
        body.extend_from_slice(&1u16.to_be_bytes());
        iref_body.extend(boxed(kind, &body));
    }
    let iref = if refs.is_empty() {
        Vec::new()
    } else {
        full(b"iref", 0, 0, &iref_body)
    };
    let mut ipma_body = (items.iter().filter(|i| !i.properties.is_empty()).count() as u32)
        .to_be_bytes()
        .to_vec();
    for item in items.iter().filter(|i| !i.properties.is_empty()) {
        ipma_body.extend_from_slice(&item.id.to_be_bytes());
        ipma_body.push(item.properties.len() as u8);
        for &(index, essential) in &item.properties {
            ipma_body.push(index | if essential { 0x80 } else { 0 });
        }
    }
    let ipco: Vec<u8> = properties.concat();
    let mut iprp_body = boxed(b"ipco", &ipco);
    iprp_body.extend(full(b"ipma", 0, 0, &ipma_body));
    let iprp = boxed(b"iprp", &iprp_body);

    let payload: usize = items.iter().map(|item| item.data.len()).sum();
    let wide = u32::try_from(payload + 16 + ftyp.len() + 1024 + iprp.len() + iinf.len()).is_err();
    let field = if wide { 8 } else { 4 };
    let iloc = |offsets: &[u64]| -> Vec<u8> {
        let mut body = vec![if wide { 0x88 } else { 0x44 }, 0];
        body.extend_from_slice(&(items.len() as u16).to_be_bytes());
        for (item, &offset) in items.iter().zip(offsets) {
            body.extend_from_slice(&item.id.to_be_bytes());
            body.extend_from_slice(&0u16.to_be_bytes());
            body.extend_from_slice(&1u16.to_be_bytes());
            let length = item.data.len() as u64;
            body.extend_from_slice(&offset.to_be_bytes()[8 - field..]);
            body.extend_from_slice(&length.to_be_bytes()[8 - field..]);
        }
        full(b"iloc", 0, 0, &body)
    };
    let meta = |iloc: &[u8]| -> Vec<u8> {
        full(
            b"meta",
            0,
            0,
            &[&hdlr[..], &pitm, iloc, &iinf, &iref, &iprp].concat(),
        )
    };
    let mdat_header = if u32::try_from(payload + 8).is_ok() {
        8
    } else {
        16
    };
    let head = ftyp.len() + meta(&iloc(&vec![0; items.len()])).len() + mdat_header;
    let mut offsets = Vec::with_capacity(items.len());
    let mut at = head as u64;
    for item in &items {
        offsets.push(at);
        at += item.data.len() as u64;
    }
    let mut out = ftyp;
    out.extend(meta(&iloc(&offsets)));
    let mdat: Vec<u8> = items
        .iter()
        .flat_map(|item| item.data.iter().copied())
        .collect();
    out.extend(boxed(b"mdat", &mdat));
    out
}
