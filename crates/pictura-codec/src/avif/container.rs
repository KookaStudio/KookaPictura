//! The AVIF (HEIF/MIAF) container: the `meta` item graph that names the
//! primary image, its alpha, its properties, and its metadata items (#1834).
//!
//! Every length and offset is checked against its enclosing box, so malformed
//! input yields `None`, never a panic or an out-of-bounds read.

use std::collections::HashMap;

/// CICP colour description from a `colr` box of type `nclx`.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub(crate) struct Nclx {
    pub primaries: u16,
    pub transfer: u16,
    pub matrix: u16,
    pub full_range: bool,
}

/// A geometric property, applied in file order after decode.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub(crate) enum Transform {
    /// Clean aperture as `(numerator, denominator)` pairs: width, height,
    /// horizontal offset, vertical offset.
    Clap([(i64, i64); 4]),
    /// Anti-clockwise rotation by `90° × angle`.
    Rotate(u8),
    /// Mirror about a vertical (0) or horizontal (1) axis.
    Mirror(u8),
}

/// One coded image: a single AV1 item or a grid of AV1 tiles.
#[derive(Debug, Clone, PartialEq, Eq)]
pub(crate) enum Coded {
    Single {
        data: Vec<u8>,
        width: u32,
        height: u32,
    },
    Grid {
        rows: u32,
        columns: u32,
        width: u32,
        height: u32,
        tile_width: u32,
        tile_height: u32,
        tiles: Vec<Vec<u8>>,
    },
}

impl Coded {
    pub(crate) fn size(&self) -> (u32, u32) {
        match self {
            Coded::Single { width, height, .. } | Coded::Grid { width, height, .. } => {
                (*width, *height)
            }
        }
    }
}

/// The parsed still image and everything needed to reconstruct it.
#[derive(Debug, Clone, PartialEq, Eq)]
pub(crate) struct Parsed {
    pub color: Coded,
    pub alpha: Option<Coded>,
    pub premultiplied: bool,
    pub nclx: Option<Nclx>,
    pub icc: Option<Vec<u8>>,
    pub transforms: Vec<Transform>,
    pub exif: Option<Vec<u8>>,
    pub xmp: Option<Vec<u8>>,
}

const ALPHA_URNS: [&[u8]; 2] = [
    b"urn:mpeg:mpegB:cicp:systems:auxiliary:alpha",
    b"urn:mpeg:hevc:2015:auxid:1",
];

type Box4<'a> = ([u8; 4], &'a [u8]);

pub(crate) fn boxes(mut data: &[u8]) -> Option<Vec<Box4<'_>>> {
    let mut out = Vec::new();
    while !data.is_empty() {
        let size = u32::from_be_bytes(data.get(..4)?.try_into().ok()?) as u64;
        let kind: [u8; 4] = data.get(4..8)?.try_into().ok()?;
        let (header, size) = match size {
            0 => (8u64, data.len() as u64),
            1 => (16, u64::from_be_bytes(data.get(8..16)?.try_into().ok()?)),
            size => (8, size),
        };
        if size < header || size > data.len() as u64 {
            return None;
        }
        out.push((kind, data.get(header as usize..size as usize)?));
        data = &data[size as usize..];
    }
    Some(out)
}

fn one<'a>(list: &[Box4<'a>], kind: &[u8; 4]) -> Option<&'a [u8]> {
    let mut found = list.iter().filter(|(k, _)| k == kind);
    let first = found.next()?.1;
    found.next().is_none().then_some(first)
}

/// A FullBox body after its version and flags.
fn full(body: &[u8]) -> Option<(u8, u32, &[u8])> {
    let head = u32::from_be_bytes(body.get(..4)?.try_into().ok()?);
    Some(((head >> 24) as u8, head & 0x00FF_FFFF, &body[4..]))
}

struct Reader<'a> {
    data: &'a [u8],
    at: usize,
}

impl<'a> Reader<'a> {
    fn new(data: &'a [u8]) -> Self {
        Self { data, at: 0 }
    }

    fn take(&mut self, n: usize) -> Option<&'a [u8]> {
        let bytes = self.data.get(self.at..self.at.checked_add(n)?)?;
        self.at += n;
        Some(bytes)
    }

    fn uint(&mut self, n: usize) -> Option<u64> {
        Some(
            self.take(n)?
                .iter()
                .fold(0u64, |acc, &b| (acc << 8) | u64::from(b)),
        )
    }

    fn u8(&mut self) -> Option<u8> {
        Some(self.take(1)?[0])
    }

    fn u16(&mut self) -> Option<u16> {
        self.uint(2).map(|v| v as u16)
    }

    fn u32(&mut self) -> Option<u32> {
        self.uint(4).map(|v| v as u32)
    }

    fn id(&mut self, wide: bool) -> Option<u32> {
        if wide {
            self.u32()
        } else {
            self.u16().map(u32::from)
        }
    }

    fn cstr(&mut self) -> Option<&'a [u8]> {
        let rest = self.data.get(self.at..)?;
        let end = rest.iter().position(|&b| b == 0)?;
        self.at += end + 1;
        Some(&rest[..end])
    }

    fn rest(&self) -> &'a [u8] {
        self.data.get(self.at..).unwrap_or(&[])
    }
}

/// Whether `bytes` start with an `ftyp` naming the `avif` or `avis` brand.
pub(crate) fn is_avif(bytes: &[u8]) -> bool {
    brands(bytes).is_some_and(|brands| brands.iter().any(|b| b == b"avif" || b == b"avis"))
}

fn brands(bytes: &[u8]) -> Option<Vec<[u8; 4]>> {
    let size = u32::from_be_bytes(bytes.get(..4)?.try_into().ok()?) as usize;
    if bytes.get(4..8)? != b"ftyp" || size < 16 || size > bytes.len() || !size.is_multiple_of(4) {
        return None;
    }
    let mut out = vec![bytes.get(8..12)?.try_into().ok()?];
    let (compatible, _) = bytes[16..size].as_chunks::<4>();
    out.extend_from_slice(compatible);
    Some(out)
}

struct Location {
    method: u8,
    extents: Vec<(u64, u64)>,
}

struct Item {
    kind: [u8; 4],
    content_type: Vec<u8>,
    protected: bool,
}

struct Meta<'a> {
    file: &'a [u8],
    idat: &'a [u8],
    primary: u32,
    items: HashMap<u32, Item>,
    locations: HashMap<u32, Location>,
    /// `(kind, from, to)` reference edges, in file order.
    refs: Vec<([u8; 4], u32, Vec<u32>)>,
    properties: Vec<Box4<'a>>,
    /// Item id → `(1-based property index, essential)`, in association order.
    associations: HashMap<u32, Vec<(usize, bool)>>,
}

fn parse_iloc(body: &[u8]) -> Option<HashMap<u32, Location>> {
    let (version, _, body) = full(body)?;
    if version > 2 {
        return None;
    }
    let mut r = Reader::new(body);
    let sizes = r.u8()?;
    let (offset_size, length_size) = ((sizes >> 4) as usize, (sizes & 15) as usize);
    let sizes = r.u8()?;
    let base_size = (sizes >> 4) as usize;
    let index_size = if version >= 1 {
        (sizes & 15) as usize
    } else {
        0
    };
    for size in [offset_size, length_size, base_size, index_size] {
        if !matches!(size, 0 | 4 | 8) {
            return None;
        }
    }
    let count = if version < 2 {
        u32::from(r.u16()?)
    } else {
        r.u32()?
    };
    let mut out = HashMap::new();
    for _ in 0..count {
        let id = r.id(version == 2)?;
        let method = if version >= 1 {
            (r.u16()? & 15) as u8
        } else {
            0
        };
        if r.u16()? != 0 || method > 1 {
            // Another file or an item-relative construction method.
            r.uint(base_size)?;
            let extents = r.u16()?;
            for _ in 0..extents {
                r.uint(index_size + offset_size + length_size)?;
            }
            continue;
        }
        let base = r.uint(base_size)?;
        let extents = r.u16()?;
        let mut list = Vec::with_capacity(usize::from(extents).min(64));
        for _ in 0..extents {
            r.uint(index_size)?;
            let offset = base.checked_add(r.uint(offset_size)?)?;
            let length = r.uint(length_size)?;
            list.push((offset, length));
        }
        if out
            .insert(
                id,
                Location {
                    method,
                    extents: list,
                },
            )
            .is_some()
        {
            return None;
        }
    }
    Some(out)
}

fn parse_iinf(body: &[u8]) -> Option<HashMap<u32, Item>> {
    let (version, _, body) = full(body)?;
    let mut r = Reader::new(body);
    let count = if version == 0 {
        u32::from(r.u16()?)
    } else {
        r.u32()?
    };
    let entries = boxes(r.rest())?;
    if entries.len() != count as usize {
        return None;
    }
    let mut out = HashMap::new();
    for (kind, body) in entries {
        if kind != *b"infe" {
            return None;
        }
        let (version, _, body) = full(body)?;
        if version < 2 {
            continue;
        }
        let mut r = Reader::new(body);
        let id = r.id(version >= 3)?;
        let protected = r.u16()? != 0;
        let kind: [u8; 4] = r.take(4)?.try_into().ok()?;
        r.cstr()?;
        let content_type = if kind == *b"mime" {
            r.cstr()?.to_vec()
        } else {
            Vec::new()
        };
        out.insert(
            id,
            Item {
                kind,
                content_type,
                protected,
            },
        );
    }
    Some(out)
}

type Edge = ([u8; 4], u32, Vec<u32>);

fn parse_iref(body: &[u8]) -> Option<Vec<Edge>> {
    let (version, _, body) = full(body)?;
    let mut out = Vec::new();
    for (kind, body) in boxes(body)? {
        let mut r = Reader::new(body);
        let from = r.id(version == 1)?;
        let count = r.u16()?;
        let to = (0..count)
            .map(|_| r.id(version == 1))
            .collect::<Option<Vec<_>>>()?;
        out.push((kind, from, to));
    }
    Some(out)
}

fn parse_ipma(body: &[u8]) -> Option<HashMap<u32, Vec<(usize, bool)>>> {
    let (version, flags, body) = full(body)?;
    let mut r = Reader::new(body);
    let count = r.u32()?;
    let mut out = HashMap::new();
    for _ in 0..count {
        let id = r.id(version >= 1)?;
        let n = r.u8()?;
        let mut list = Vec::with_capacity(usize::from(n));
        for _ in 0..n {
            let (index, essential) = if flags & 1 != 0 {
                let v = r.u16()?;
                (usize::from(v & 0x7FFF), v & 0x8000 != 0)
            } else {
                let v = r.u8()?;
                (usize::from(v & 0x7F), v & 0x80 != 0)
            };
            list.push((index, essential));
        }
        out.entry(id).or_insert_with(Vec::new).extend(list);
    }
    Some(out)
}

fn parse_meta(file: &[u8]) -> Option<Meta<'_>> {
    let top = boxes(file)?;
    let (_, _, meta) = full(one(&top, b"meta")?)?;
    let meta = boxes(meta)?;
    let (_, _, hdlr) = full(one(&meta, b"hdlr")?)?;
    if hdlr.get(4..8)? != b"pict" {
        return None;
    }
    let (version, _, pitm) = full(one(&meta, b"pitm")?)?;
    let primary = Reader::new(pitm).id(version >= 1)?;
    let iprp = boxes(one(&meta, b"iprp")?)?;
    let properties = boxes(one(&iprp, b"ipco")?)?;
    let mut associations = HashMap::new();
    for (kind, body) in &iprp {
        if kind == b"ipma" {
            for (id, list) in parse_ipma(body)? {
                associations.entry(id).or_insert_with(Vec::new).extend(list);
            }
        }
    }
    Some(Meta {
        file,
        idat: one(&meta, b"idat").unwrap_or(&[]),
        primary,
        items: parse_iinf(one(&meta, b"iinf")?)?,
        locations: parse_iloc(one(&meta, b"iloc")?)?,
        refs: match one(&meta, b"iref") {
            Some(body) => parse_iref(body)?,
            None => Vec::new(),
        },
        properties,
        associations,
    })
}

impl<'a> Meta<'a> {
    fn data(&self, id: u32, limit: u64) -> Option<Vec<u8>> {
        let location = self.locations.get(&id)?;
        let source = if location.method == 1 {
            self.idat
        } else {
            self.file
        };
        let total = location
            .extents
            .iter()
            .try_fold(0u64, |sum, &(_, length)| sum.checked_add(length))?;
        if total == 0 || total > limit || total > source.len() as u64 {
            return None;
        }
        let mut out = Vec::with_capacity(total as usize);
        for &(offset, length) in &location.extents {
            let end = offset.checked_add(length)?;
            out.extend_from_slice(source.get(offset as usize..usize::try_from(end).ok()?)?);
        }
        Some(out)
    }

    fn properties(&self, id: u32) -> Option<Vec<(Box4<'a>, bool)>> {
        let Some(list) = self.associations.get(&id) else {
            return Some(Vec::new());
        };
        list.iter()
            .filter(|(index, _)| *index != 0)
            .map(|&(index, essential)| Some((*self.properties.get(index - 1)?, essential)))
            .collect()
    }

    fn property(&self, id: u32, kind: &[u8; 4]) -> Option<&'a [u8]> {
        self.properties(id)?
            .into_iter()
            .find(|((k, _), _)| k == kind)
            .map(|((_, body), _)| body)
    }

    fn targets(&self, kind: &[u8; 4], from: u32) -> Option<&[u32]> {
        self.refs
            .iter()
            .find(|(k, f, _)| k == kind && *f == from)
            .map(|(_, _, to)| to.as_slice())
    }

    fn referrers(&self, kind: &[u8; 4], to: u32) -> impl Iterator<Item = u32> + '_ {
        let kind = *kind;
        self.refs
            .iter()
            .filter(move |(k, _, targets)| *k == kind && targets.contains(&to))
            .map(|(_, from, _)| *from)
    }

    fn ispe(&self, id: u32) -> Option<(u32, u32)> {
        let (_, _, body) = full(self.property(id, b"ispe")?)?;
        let mut r = Reader::new(body);
        let size = (r.u32()?, r.u32()?);
        (size.0 > 0 && size.1 > 0).then_some(size)
    }

    /// Refuse an item with a protection scheme or an essential property this
    /// reader cannot honour.
    fn supported(&self, id: u32) -> Option<()> {
        if self.items.get(&id)?.protected {
            return None;
        }
        for ((kind, _), essential) in self.properties(id)? {
            let known = matches!(
                &kind,
                b"ispe"
                    | b"pixi"
                    | b"av1C"
                    | b"colr"
                    | b"auxC"
                    | b"irot"
                    | b"imir"
                    | b"clap"
                    | b"a1op"
                    | b"lsel"
                    | b"a1lx"
            );
            if essential && !known {
                return None;
            }
        }
        Some(())
    }

    fn coded(&self, id: u32, limit: u64) -> Option<Coded> {
        self.supported(id)?;
        let (width, height) = self.ispe(id)?;
        match &self.items.get(&id)?.kind {
            b"av01" => {
                self.property(id, b"av1C")?;
                Some(Coded::Single {
                    data: self.data(id, limit)?,
                    width,
                    height,
                })
            }
            b"grid" => {
                let descriptor = self.data(id, 16)?;
                let mut r = Reader::new(&descriptor);
                if r.u8()? != 0 {
                    return None;
                }
                let wide = r.u8()? & 1 != 0;
                let rows = u32::from(r.u8()?) + 1;
                let columns = u32::from(r.u8()?) + 1;
                let out = if wide {
                    (r.u32()?, r.u32()?)
                } else {
                    (u32::from(r.u16()?), u32::from(r.u16()?))
                };
                let ids = self.targets(b"dimg", id)?;
                if ids.len() != (rows * columns) as usize || out != (width, height) {
                    return None;
                }
                let mut tile_size = None;
                let mut tiles = Vec::with_capacity(ids.len());
                let mut budget = limit;
                for &tile in ids {
                    match self.coded(tile, budget)? {
                        Coded::Single {
                            data,
                            width,
                            height,
                        } => {
                            if *tile_size.get_or_insert((width, height)) != (width, height) {
                                return None;
                            }
                            budget = budget.checked_sub(data.len() as u64)?;
                            tiles.push(data);
                        }
                        Coded::Grid { .. } => return None,
                    }
                }
                let (tile_width, tile_height) = tile_size?;
                // MIAF: the tiles cover the output, and no whole row or
                // column of tiles lies outside it.
                if u64::from(tile_width) * u64::from(columns) < u64::from(width)
                    || u64::from(tile_height) * u64::from(rows) < u64::from(height)
                    || u64::from(tile_width) * u64::from(columns - 1) >= u64::from(width)
                    || u64::from(tile_height) * u64::from(rows - 1) >= u64::from(height)
                {
                    return None;
                }
                Some(Coded::Grid {
                    rows,
                    columns,
                    width,
                    height,
                    tile_width,
                    tile_height,
                    tiles,
                })
            }
            _ => None,
        }
    }

    fn colour(&self, id: u32) -> Option<(Option<Nclx>, Option<Vec<u8>>)> {
        let mut nclx = None;
        let mut icc = None;
        for ((kind, body), _) in self.properties(id)? {
            if kind != *b"colr" {
                continue;
            }
            match body.get(..4)? {
                b"nclx" if nclx.is_none() => {
                    let mut r = Reader::new(&body[4..]);
                    nclx = Some(Nclx {
                        primaries: r.u16()?,
                        transfer: r.u16()?,
                        matrix: r.u16()?,
                        full_range: r.u8()? & 0x80 != 0,
                    });
                }
                b"prof" | b"rICC" if icc.is_none() => icc = Some(body[4..].to_vec()),
                _ => {}
            }
        }
        Some((nclx, icc))
    }

    fn transforms(&self, id: u32) -> Option<Vec<Transform>> {
        let mut out = Vec::new();
        for ((kind, body), _) in self.properties(id)? {
            match &kind {
                b"irot" => out.push(Transform::Rotate(*body.first()? & 3)),
                b"imir" => out.push(Transform::Mirror(*body.first()? & 1)),
                b"clap" => {
                    let mut r = Reader::new(body);
                    let mut pairs = [(0i64, 0i64); 4];
                    for (i, pair) in pairs.iter_mut().enumerate() {
                        let n = r.u32()?;
                        let d = i64::from(r.u32()?);
                        // Width and height are unsigned; offsets are signed.
                        let n = if i < 2 {
                            i64::from(n)
                        } else {
                            i64::from(n as i32)
                        };
                        if d == 0 {
                            return None;
                        }
                        *pair = (n, d);
                    }
                    out.push(Transform::Clap(pairs));
                }
                _ => {}
            }
        }
        Some(out)
    }

    fn alpha(&self, limit: u64) -> Option<(Option<Coded>, bool)> {
        for id in self.referrers(b"auxl", self.primary) {
            let Some(aux) = self.property(id, b"auxC") else {
                continue;
            };
            let (_, _, urn) = full(aux)?;
            let urn = urn.split(|&b| b == 0).next()?;
            if ALPHA_URNS.contains(&urn) {
                let premultiplied = self
                    .targets(b"prem", self.primary)
                    .is_some_and(|to| to.contains(&id));
                return Some((Some(self.coded(id, limit)?), premultiplied));
            }
        }
        Some((None, false))
    }

    fn metadata(&self, limit: u64) -> (Option<Vec<u8>>, Option<Vec<u8>>) {
        let mut exif = None;
        let mut xmp = None;
        for id in self.referrers(b"cdsc", self.primary) {
            let Some(item) = self.items.get(&id) else {
                continue;
            };
            match &item.kind {
                b"Exif" if exif.is_none() => {
                    exif = self.data(id, limit).and_then(|data| {
                        let offset = u32::from_be_bytes(data.get(..4)?.try_into().ok()?) as usize;
                        let tiff = data.get(4usize.checked_add(offset)?..)?;
                        (tiff.starts_with(b"II*\0") || tiff.starts_with(b"MM\0*"))
                            .then(|| tiff.to_vec())
                    });
                }
                b"mime" if xmp.is_none() && item.content_type == b"application/rdf+xml" => {
                    xmp = self.data(id, limit);
                }
                _ => {}
            }
        }
        (exif, xmp)
    }
}

/// Parse the still image of an AVIF file. `limit` caps the coded bytes read
/// for any one image or metadata item.
pub(crate) fn parse(file: &[u8], limit: u64) -> Option<Parsed> {
    if !is_avif(file) {
        return None;
    }
    let meta = parse_meta(file)?;
    let color = meta.coded(meta.primary, limit)?;
    let (alpha, premultiplied) = meta.alpha(limit)?;
    if alpha
        .as_ref()
        .is_some_and(|alpha| alpha.size() != color.size())
    {
        return None;
    }
    let (nclx, icc) = meta.colour(meta.primary)?;
    let transforms = meta.transforms(meta.primary)?;
    let (exif, xmp) = meta.metadata(limit);
    Some(Parsed {
        color,
        alpha,
        premultiplied,
        nclx,
        icc,
        transforms,
        exif,
        xmp,
    })
}
