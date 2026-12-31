//! The picture a selection reads (#1274): a whole planar buffer, or a
//! composite fetched one [`TILE`]² tile at a time, so a large document never
//! needs a whole composite for the wand, Grow, Similar, Refine Edge or the
//! Magnetic Lasso. A tile holds the same bytes as that crop of the whole
//! composite, so both forms select identically.

use pictura_core::{PixelBuffer, TILE};
use std::sync::Arc;

use crate::tiled::{channel_tile, channel_uniform};

/// `fetch(tx, ty)` returns the straight interleaved RGBA of level-0 tile
/// `(tx, ty)`, clipped at the canvas edge.
pub type TileFetch<'a> = &'a (dyn Fn(usize, usize) -> Arc<[u8]> + Sync);

type Rect = (usize, usize, usize, usize);

/// The picture a selection reads.
#[derive(Clone, Copy)]
pub enum ImageSource<'a> {
    /// A planar buffer the size of the selection (1–2 planes read as gray).
    Buffer(&'a PixelBuffer),
    /// A `width`×`height` RGBA composite read through [`TileFetch`].
    Tiles {
        fetch: TileFetch<'a>,
        width: u32,
        height: u32,
    },
}

impl<'a> ImageSource<'a> {
    pub fn width(&self) -> u32 {
        match *self {
            Self::Buffer(img) => img.width,
            Self::Tiles { width, .. } => width,
        }
    }

    pub fn height(&self) -> u32 {
        match *self {
            Self::Buffer(img) => img.height,
            Self::Tiles { height, .. } => height,
        }
    }

    /// The colour planes compared: three for RGB, the one gray plane otherwise.
    pub(crate) fn colour_planes(&self) -> usize {
        match *self {
            Self::Buffer(img) if img.channels < 3 => 1,
            _ => 3,
        }
    }

    /// The width of tile column `tx`, clipped at the canvas edge.
    fn tile_width(&self, tx: usize) -> usize {
        (self.width() as usize - tx * TILE).min(TILE)
    }

    /// The colour planes over `rect`, which lies inside one grid tile, each
    /// row-major.
    pub(crate) fn tile_planes(&self, rect: Rect) -> Vec<Vec<u8>> {
        let (x0, y0, tw, th) = rect;
        match *self {
            Self::Buffer(img) => {
                let (w, h) = (img.width as usize, img.height as usize);
                (0..self.colour_planes())
                    .map(|k| channel_tile(&img.data, w, h, k, rect))
                    .collect()
            }
            Self::Tiles { fetch, .. } => {
                let (tx, ty) = (x0 / TILE, y0 / TILE);
                let tile = fetch(tx, ty);
                let stride = self.tile_width(tx);
                let (lx, ly) = (x0 - tx * TILE, y0 - ty * TILE);
                (0..3)
                    .map(|k| {
                        let mut plane = Vec::with_capacity(tw * th);
                        for dy in 0..th {
                            let row = (ly + dy) * stride + lx;
                            plane.extend((row..row + tw).map(|i| tile[i * 4 + k]));
                        }
                        plane
                    })
                    .collect()
            }
        }
    }

    /// The colour over `rect` (inside one grid tile) when every pixel there
    /// holds it. A buffer answers from its tile storage, so a dense tile of one
    /// colour reads as varied there; either answer selects the same pixels.
    pub(crate) fn uniform_colour(&self, rect: Rect) -> Option<[u8; 3]> {
        match *self {
            Self::Buffer(img) => {
                let h = img.height as usize;
                let values: Option<Vec<u8>> = (0..self.colour_planes())
                    .map(|k| channel_uniform(&img.data, h, k, rect))
                    .collect();
                values.map(|v| colour(&v))
            }
            Self::Tiles { .. } => {
                let planes = self.tile_planes(rect);
                let first: Vec<u8> = planes
                    .iter()
                    .map(|p| p.first().copied())
                    .collect::<Option<_>>()?;
                planes
                    .iter()
                    .zip(&first)
                    .all(|(plane, &v)| plane.iter().all(|&s| s == v))
                    .then(|| colour(&first))
            }
        }
    }
}

/// Three planes' colour, or one plane's gray as a colour.
pub(crate) fn colour(planes: &[u8]) -> [u8; 3] {
    match planes.len() {
        3 => [planes[0], planes[1], planes[2]],
        _ => [planes[0]; 3],
    }
}

/// A fetched tile and its `(tx, ty)`.
type FetchedTile = ((usize, usize), Arc<[u8]>);

/// Reads single pixels of an [`ImageSource`], keeping the last tile it fetched
/// so a scan through one tile fetches it once.
pub(crate) struct PixelReader<'a> {
    source: ImageSource<'a>,
    last: Option<FetchedTile>,
}

impl<'a> PixelReader<'a> {
    pub(crate) fn new(source: ImageSource<'a>) -> Self {
        Self { source, last: None }
    }

    /// The colour of pixel `(x, y)`, which must be on the canvas.
    pub(crate) fn rgb(&mut self, x: usize, y: usize) -> [u8; 3] {
        match self.source {
            ImageSource::Buffer(img) => crate::rgb_at(img, y * img.width as usize + x),
            ImageSource::Tiles { fetch, .. } => {
                let key = (x / TILE, y / TILE);
                if self.last.as_ref().is_none_or(|(at, _)| *at != key) {
                    self.last = Some((key, fetch(key.0, key.1)));
                }
                let tile = &self.last.as_ref().expect("a fetched tile").1;
                let i = ((y % TILE) * self.source.tile_width(key.0) + x % TILE) * 4;
                [tile[i], tile[i + 1], tile[i + 2]]
            }
        }
    }
}

#[cfg(test)]
pub(crate) mod test_support {
    use super::*;

    /// Prepare the fixed composite once. Readers still fetch on every cache miss.
    pub(crate) fn fetch_of(img: &PixelBuffer) -> impl Fn(usize, usize) -> Arc<[u8]> + Sync {
        let cols = (img.width as usize).div_ceil(TILE);
        let rows = (img.height as usize).div_ceil(TILE);
        let direct = direct_fetch(img);
        let mut tiles = Vec::with_capacity(cols * rows);
        for ty in 0..rows {
            for tx in 0..cols {
                tiles.push(direct(tx, ty));
            }
        }
        move |tx, ty| {
            assert!(tx < cols && ty < rows);
            Arc::clone(&tiles[ty * cols + tx])
        }
    }

    fn direct_fetch(img: &PixelBuffer) -> impl Fn(usize, usize) -> Arc<[u8]> + '_ {
        move |tx, ty| {
            let (w, h) = (img.width as usize, img.height as usize);
            let (x0, y0) = (tx * TILE, ty * TILE);
            let (x1, y1) = ((x0 + TILE).min(w), (y0 + TILE).min(h));
            let n = w * h;
            let mut out = Vec::with_capacity((x1 - x0) * (y1 - y0) * 4);
            for y in y0..y1 {
                for x in x0..x1 {
                    let i = y * w + x;
                    let at = |c: usize| {
                        if c < img.channels as usize {
                            img.data.sample(c * n + i).unwrap_or(0)
                        } else {
                            255
                        }
                    };
                    out.extend([at(0), at(1), at(2), at(3)]);
                }
            }
            out.into()
        }
    }

    #[test]
    fn prepared_tile_fetch_matches_direct_fetch() {
        use std::sync::atomic::{AtomicUsize, Ordering};

        let (w, h) = (TILE + 3, TILE + 2);
        let n = w * h;
        for channels in [3, 4] {
            let data: Vec<u8> = (0..n * channels as usize)
                .map(|i| (i * 17 + (i / n) * 31) as u8)
                .collect();
            let img = PixelBuffer {
                width: w as u32,
                height: h as u32,
                channels,
                data: data.into(),
            };
            let prepared = fetch_of(&img);
            let direct = direct_fetch(&img);
            for (tx, ty) in [(0, 0), (1, 0), (0, 1), (1, 1)] {
                let tile = prepared(tx, ty);
                assert_eq!(tile, direct(tx, ty));
                assert!(Arc::ptr_eq(&tile, &prepared(tx, ty)));
            }

            let calls = AtomicUsize::new(0);
            let counted = |tx, ty| {
                calls.fetch_add(1, Ordering::Relaxed);
                prepared(tx, ty)
            };
            let mut reader = PixelReader::new(ImageSource::Tiles {
                fetch: &counted,
                width: img.width,
                height: img.height,
            });
            for (x, expected) in [(TILE - 1, 1), (TILE, 2), (w - 1, 2), (TILE - 1, 3)] {
                assert_eq!(reader.rgb(x, h - 1), crate::rgb_at(&img, (h - 1) * w + x));
                assert_eq!(calls.load(Ordering::Relaxed), expected);
            }
        }
    }
}
