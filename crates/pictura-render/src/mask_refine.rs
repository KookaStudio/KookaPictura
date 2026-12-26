//! Mask density and feather (the Properties panel's mask refinements).
//!
//! Both are inferred, Adobe's are closed: density lifts the coverage toward
//! white (`m' = 255 - d (255 - m) / 255`), and feather is the selection
//! feather's Gaussian (`sigma = radius / 2`, clamped at 250 px) over the mask's
//! coverage, whose ramp runs past a raster mask's rect into its default colour.
//!
//! A feathered plane is retained per mask state and sampled per pixel. The
//! state is named by the source's ident ([`pictura_core::Plane::ident`] or
//! [`VectorMask::ident`]), so painting the mask retires its plane without any
//! hook. Lookups go through a small per-thread cache in front of a bounded
//! shared one, so a hit takes no lock.
//!
//! The plane is cut to the caller's `clip` (the pixels it samples) grown by
//! the feather's reach: a mask's rect and path come from the file, so they
//! must not size the allocation. Samples inside `clip` are exact.
//!
//! ponytail: the shared cache keeps the last [`CAPACITY`] feathered planes; a
//! document with more feathered masks than that rebuilds them every pass.

use std::cell::RefCell;
use std::sync::atomic::{AtomicU64, Ordering};
use std::sync::{Arc, Mutex};

use pictura_core::{LayerMask, Plane, PsdRect, Samples, VectorMask};

/// The selection feather's maximum radius, which the blur clamps to.
const FEATHER_MAX: f64 = 250.0;
const CAPACITY: usize = 4;

/// The document canvas, the `clip` for samples taken over it.
pub(crate) fn canvas(doc: &pictura_core::Document) -> PsdRect {
    PsdRect {
        top: 0,
        left: 0,
        bottom: doc.height.min(i32::MAX as u32) as i32,
        right: doc.width.min(i32::MAX as u32) as i32,
    }
}

/// Effective vector coverage for Load Mask as Selection, independent of any
/// companion raster mask. Resolve feathering and the path row table once.
pub fn vector_mask_coverage(doc: &pictura_core::Document, path: &str) -> Option<Vec<u8>> {
    let mask = crate::resolve_path(doc, path)?.vector_mask.as_ref()?;
    let clip = canvas(doc);
    let gate = resolve_vector(Some(mask), clip);
    let mut bytes = Vec::with_capacity(doc.width as usize * doc.height as usize);
    for y in 0..clip.bottom {
        for x in 0..clip.right {
            bytes.push(gate.u8_at(x, y));
        }
    }
    Some(bytes)
}

/// The refined raster-mask sample at a document pixel inside `clip`: `255`
/// when disabled or with no decoded pixels.
pub(crate) fn raster(mask: &LayerMask, clip: PsdRect, x: i32, y: i32) -> u8 {
    if mask.disabled {
        return 255;
    }
    let Some(data) = &mask.data else {
        return 255;
    };
    let radius = radius(mask.feather());
    let r = mask.rect;
    let empty = i64::from(r.right) <= i64::from(r.left) || i64::from(r.bottom) <= i64::from(r.top);
    let m = if radius > 0.0 && !empty {
        let key = Key {
            source: data.ident(),
            rect: [
                mask.rect.left,
                mask.rect.top,
                mask.rect.right,
                mask.rect.bottom,
            ],
            clip: rect_key(clip),
            outside: mask.default_color,
            feather: radius.to_bits(),
        };
        sample(key, x, y, || feather_raster(mask, data, radius, clip))
    } else {
        crate::composite::mask_value(mask, x, y)
    };
    density(m, mask.density)
}

/// The refined vector-mask coverage at a document pixel inside `clip`: `255`
/// for an absent, disabled, or unmarked empty mask.
pub(crate) fn vector(mask: Option<&VectorMask>, clip: PsdRect, x: i32, y: i32) -> u8 {
    let Some(mask) = mask.filter(|m| m.has_fill()) else {
        return 255;
    };
    let radius = radius(mask.feather());
    let m = if radius > 0.0 {
        let key = Key {
            source: mask.ident(),
            rect: [0; 4],
            clip: rect_key(clip),
            outside: 0,
            feather: radius.to_bits(),
        };
        // Built uninverted: the blur is linear, so inverting after it is the
        // same as blurring the inverted coverage.
        let c = sample(key, x, y, || feather_vector(mask, radius, clip));
        if mask.invert {
            255 - c
        } else {
            c
        }
    } else {
        crate::vector_mask::coverage(Some(mask), clip, x, y)
    };
    density(m, mask.density)
}

/// Whether a mask with this density and feather samples differently from
/// its painted pixels.
pub(crate) fn is_refined(density: u8, feather: f64) -> bool {
    density != 255 || radius(feather) > 0.0
}

fn density(m: u8, d: u8) -> u8 {
    if d == 255 {
        return m;
    }
    255 - ((u32::from(d) * u32::from(255 - m) + 127) / 255) as u8
}

/// A mask's raster part resolved for a whole layer pass: the plain plane, a
/// feathered plane built once, or a high-depth native `-2` plane.
#[derive(Clone)]
pub(crate) enum RasterGate<'a> {
    None,
    Plain {
        plane: &'a Plane<u8>,
        rect: PsdRect,
        default_color: u8,
        density: u8,
    },
    Feathered {
        plane: Arc<Feathered>,
        density: u8,
    },
    Native {
        samples: &'a Samples,
        rect: PsdRect,
        default_color: u8,
    },
}

impl RasterGate<'_> {
    /// The 8-bit raster sample (density applied), or `255` when the mask
    /// reveals the layer. For `Native`, this is the out-of-rect fallback.
    pub(crate) fn u8_at(&self, x: i32, y: i32) -> u8 {
        match self {
            RasterGate::None => 255,
            RasterGate::Plain {
                plane,
                rect,
                default_color,
                density,
            } => plain_mask_at(plane, *rect, *default_color, *density, x, y),
            RasterGate::Feathered { plane, density: d } => density(plane.at(x, y), *d),
            RasterGate::Native { default_color, .. } => *default_color,
        }
    }

    /// The native `-2` sample in unit space, when the pixel is inside the
    /// native mask rect; `None` keeps the 8-bit fallback.
    pub(crate) fn native_at(&self, x: i32, y: i32) -> Option<f32> {
        let RasterGate::Native { samples, rect, .. } = self else {
            return None;
        };
        native_mask_sample(samples, *rect, x, y)
    }
}

/// The mask's vector part resolved for a whole layer pass.
#[derive(Clone)]
pub(crate) enum VectorGate<'a> {
    None,
    Coverage {
        coverage: pictura_core::VectorCoverage<'a>,
        invert: bool,
        density: u8,
    },
    Feathered {
        plane: Arc<Feathered>,
        invert: bool,
        density: u8,
    },
}

impl VectorGate<'_> {
    pub(crate) fn u8_at(&self, x: i32, y: i32) -> u8 {
        match self {
            VectorGate::None => 255,
            VectorGate::Coverage {
                coverage,
                invert,
                density: d,
            } => {
                let c = coverage.level(x, y);
                let c = if *invert { 255 - c } else { c };
                density(c, *d)
            }
            VectorGate::Feathered {
                plane,
                invert,
                density: d,
            } => {
                let c = plane.at(x, y);
                let c = if *invert { 255 - c } else { c };
                density(c, *d)
            }
        }
    }
}

/// The layer's raster mask resolved once for `clip`.
pub(crate) fn resolve_raster(mask: Option<&LayerMask>, clip: PsdRect) -> RasterGate<'_> {
    let Some(mask) = mask else {
        return RasterGate::None;
    };
    if mask.disabled {
        return RasterGate::None;
    }
    let Some(data) = mask.data.as_ref() else {
        return RasterGate::None;
    };
    let radius = radius(mask.feather());
    let empty = i64::from(mask.rect.right) <= i64::from(mask.rect.left)
        || i64::from(mask.rect.bottom) <= i64::from(mask.rect.top);
    if radius > 0.0 && !empty {
        let key = Key {
            source: data.ident(),
            rect: [
                mask.rect.left,
                mask.rect.top,
                mask.rect.right,
                mask.rect.bottom,
            ],
            clip: rect_key(clip),
            outside: mask.default_color,
            feather: radius.to_bits(),
        };
        let plane = shared_plane(key, || feather_raster(mask, data, radius, clip));
        RasterGate::Feathered {
            plane,
            density: mask.density,
        }
    } else {
        RasterGate::Plain {
            plane: data,
            rect: mask.rect,
            default_color: mask.default_color,
            density: mask.density,
        }
    }
}

/// The layer's vector mask resolved once for `clip`.
pub(crate) fn resolve_vector(mask: Option<&VectorMask>, clip: PsdRect) -> VectorGate<'_> {
    let Some(mask) = mask.filter(|m| m.has_fill()) else {
        return VectorGate::None;
    };
    let radius = radius(mask.feather());
    if radius > 0.0 {
        let key = Key {
            source: mask.ident(),
            rect: [0; 4],
            clip: rect_key(clip),
            outside: 0,
            feather: radius.to_bits(),
        };
        let plane = shared_plane(key, || feather_vector(mask, radius, clip));
        VectorGate::Feathered {
            plane,
            invert: mask.invert,
            density: mask.density,
        }
    } else {
        VectorGate::Coverage {
            coverage: mask.coverage_sampler(clip),
            invert: mask.invert,
            density: mask.density,
        }
    }
}

fn plain_mask_at(plane: &Plane<u8>, rect: PsdRect, default_color: u8, d: u8, x: i32, y: i32) -> u8 {
    let mw = i64::from(rect.right) - i64::from(rect.left);
    let mh = i64::from(rect.bottom) - i64::from(rect.top);
    let m = if mw <= 0 || mh <= 0 {
        default_color
    } else {
        let mx = i64::from(x) - i64::from(rect.left);
        let my = i64::from(y) - i64::from(rect.top);
        if mx < 0 || my < 0 || mx >= mw || my >= mh {
            default_color
        } else {
            let idx = my as usize * mw as usize + mx as usize;
            plane.sample(idx).unwrap_or(default_color)
        }
    };
    density(m, d)
}

fn native_mask_sample(samples: &Samples, rect: PsdRect, x: i32, y: i32) -> Option<f32> {
    let mw = i64::from(rect.right) - i64::from(rect.left);
    let mh = i64::from(rect.bottom) - i64::from(rect.top);
    if mw <= 0 || mh <= 0 {
        return None;
    }
    let mx = i64::from(x) - i64::from(rect.left);
    let my = i64::from(y) - i64::from(rect.top);
    if mx < 0 || my < 0 || mx >= mw || my >= mh {
        return None;
    }
    samples.row(my as usize, mw as usize)?.unit(mx as usize)
}

/// The usable feather radius: `0` for none, negative, or non-finite.
fn radius(feather: f64) -> f64 {
    if feather.is_finite() && feather > 0.0 {
        feather.min(FEATHER_MAX)
    } else {
        0.0
    }
}

/// How far a feather of `radius` spreads: three standard deviations.
pub(crate) fn reach(radius: f64) -> i32 {
    (1.5 * radius).ceil() as i32 + 1
}

/// How far a mask's feather can spread a changed sample, or 0 without a
/// feather. Used to grow a mask stroke's paint refresh rectangle.
pub fn mask_feather_reach(mask: &LayerMask) -> i32 {
    if mask.disabled {
        return 0;
    }
    let radius = radius(mask.feather());
    if radius > 0.0 {
        reach(radius)
    } else {
        0
    }
}

/// Test-only: the extent of the feathered plane a raster mask would build for
/// `clip`, so a test can assert a region build does not cover the whole mask.
#[cfg(test)]
pub(crate) fn raster_plane_bounds(mask: &LayerMask, clip: PsdRect) -> Option<[i32; 4]> {
    let data = mask.data.as_ref()?;
    let radius = radius(mask.feather());
    if radius <= 0.0 {
        return None;
    }
    let plane = feather_raster(mask, data, radius, clip);
    Some([
        plane.left,
        plane.top,
        plane.left + plane.width as i32,
        plane.top + plane.height as i32,
    ])
}

fn rect_key(r: PsdRect) -> [i32; 4] {
    [r.left, r.top, r.right, r.bottom]
}

/// `bounds ∩ clip`, both grown by `pad`, as `[left, top, right, bottom]`;
/// empty when they miss.
fn plane_bounds(bounds: [i64; 4], clip: PsdRect, pad: i64) -> [i32; 4] {
    let c = [clip.left, clip.top, clip.right, clip.bottom].map(i64::from);
    let lo = |i: usize| (bounds[i].max(c[i]) - pad).max(i64::from(i32::MIN)) as i32;
    let hi = |i: usize| (bounds[i].min(c[i]) + pad).min(i64::from(i32::MAX)) as i32;
    let [left, top, right, bottom] = [lo(0), lo(1), hi(2), hi(3)];
    [left, top, right.max(left), bottom.max(top)]
}

#[derive(Clone, Copy, PartialEq, Eq)]
struct Key {
    source: u64,
    rect: [i32; 4],
    clip: [i32; 4],
    outside: u8,
    feather: u64,
}

/// A blurred coverage plane at a document offset; `outside` beyond it.
pub(crate) struct Feathered {
    left: i32,
    top: i32,
    width: usize,
    height: usize,
    outside: u8,
    data: Vec<u8>,
}

impl Feathered {
    /// An unblurred plane over `[left, top, right, bottom]` filled with `fill`.
    fn new(bounds: [i32; 4], fill: u8, outside: u8) -> Feathered {
        let [left, top, right, bottom] = bounds;
        let width = (i64::from(right) - i64::from(left)) as usize;
        let height = (i64::from(bottom) - i64::from(top)) as usize;
        Feathered {
            left,
            top,
            width,
            height,
            outside,
            data: vec![fill; width * height],
        }
    }

    fn new_cancellable(bounds: [i32; 4], fill: u8, outside: u8) -> Option<Feathered> {
        let job = pictura_core::job::current();
        let [left, top, right, bottom] = bounds;
        let width = (i64::from(right) - i64::from(left)) as usize;
        let height = (i64::from(bottom) - i64::from(top)) as usize;
        let count = width.checked_mul(height)?;
        let mut data = Vec::with_capacity(count);
        while data.len() < count {
            if job.as_ref().is_some_and(|job| job.cancelled()) {
                return None;
            }
            data.resize(data.len().saturating_add(4096).min(count), fill);
        }
        Some(Feathered {
            left,
            top,
            width,
            height,
            outside,
            data,
        })
    }

    fn at(&self, x: i32, y: i32) -> u8 {
        let dx = i64::from(x) - i64::from(self.left);
        let dy = i64::from(y) - i64::from(self.top);
        if dx < 0 || dy < 0 || dx as usize >= self.width || dy as usize >= self.height {
            return self.outside;
        }
        self.data[dy as usize * self.width + dx as usize]
    }

    /// Blur `data` (a `width` × `height` plane at `(left, top)`) in place.
    fn blurred(mut self, radius: f64) -> Feathered {
        if pictura_core::job::current().is_some_and(|job| job.cancelled()) {
            return self;
        }
        if self.data.is_empty() {
            return self;
        }
        let selection = pictura_select::Selection {
            width: self.width as u32,
            height: self.height as u32,
            data: std::mem::take(&mut self.data).into(),
        };
        match pictura_core::job::current() {
            Some(job) => {
                let Some(feathered) = selection.feather_cancellable(radius, &job) else {
                    return Feathered::new([0, 0, 0, 0], 0, self.outside);
                };
                let mut data = Vec::with_capacity(feathered.data.len());
                while data.len() < feathered.data.len() {
                    if job.cancelled() {
                        return Feathered::new([0, 0, 0, 0], 0, self.outside);
                    }
                    let start = data.len();
                    data.resize(start.saturating_add(4096).min(feathered.data.len()), 0);
                    feathered.data.read_into(start, &mut data[start..]);
                }
                self.data = data;
            }
            None => self.data = selection.feather(radius).data.to_vec(),
        }
        self
    }
}

fn feather_raster(mask: &LayerMask, data: &Plane<u8>, radius: f64, clip: PsdRect) -> Feathered {
    let job = pictura_core::job::current();
    let _span = crate::metrics::phase("mask_prepare", true);
    let r = mask.rect;
    let rect = [r.left, r.top, r.right, r.bottom].map(i64::from);
    let pad = i64::from(reach(radius));
    let bounds = plane_bounds(rect, clip, pad);
    let Some(mut plane) =
        Feathered::new_cancellable(bounds, mask.default_color, mask.default_color)
    else {
        return Feathered::new([0, 0, 0, 0], 0, mask.default_color);
    };
    let mw = (rect[2] - rect[0]) as usize;
    // The mask's columns and rows that land in the plane.
    let x0 = i64::from(bounds[0]).max(rect[0]);
    let x1 = i64::from(bounds[2]).min(rect[2]);
    let y0 = i64::from(bounds[1]).max(rect[1]);
    let y1 = i64::from(bounds[3]).min(rect[3]);
    if x1 > x0 {
        let sx = (x0 - rect[0]) as usize;
        'rows: for y in y0..y1 {
            #[cfg(test)]
            if let Some(job) = &job {
                if y > y0
                    && crate::filter::cancel_test_support::checkpoint(
                        job,
                        "mask-raster",
                        (y - y0) as u64,
                    )
                {
                    break 'rows;
                }
            }
            if job.as_ref().is_some_and(|job| job.cancelled()) {
                break 'rows;
            }
            let source_y = (y - rect[1]) as usize;
            let source_width = data.geometry().map_or(mw, |(width, _, _)| width);
            let source_height = data.geometry().map_or_else(
                || data.len() / mw,
                |(_, height, channels)| height * channels,
            );
            let len = (x1 - x0) as usize;
            if source_y >= source_height || sx + len > source_width {
                break;
            }
            let at = (y - i64::from(plane.top)) as usize * plane.width
                + (x0 - i64::from(plane.left)) as usize;
            for (i, dst) in plane.data[at..at + len].chunks_mut(4096).enumerate() {
                if job.as_ref().is_some_and(|job| job.cancelled()) {
                    break 'rows;
                }
                data.read_into(source_y * source_width + sx + i * 4096, dst);
            }
        }
    }
    if job.as_ref().is_some_and(|job| job.cancelled()) {
        return plane;
    }
    plane.blurred(radius)
}

fn feather_vector(mask: &VectorMask, radius: f64, clip: PsdRect) -> Feathered {
    let job = pictura_core::job::current();
    let _span = crate::metrics::phase("mask_prepare", true);
    let points = mask
        .subpaths
        .iter()
        .filter(|s| s.closed)
        .flat_map(|s| &s.points);
    let mut bbox = [i64::MAX, i64::MAX, i64::MIN, i64::MIN];
    for p in points {
        if job.as_ref().is_some_and(|job| job.cancelled()) {
            return Feathered::new([0, 0, 0, 0], 0, 0);
        }
        let (x, y) = (
            i64::from(p[0].div_euclid(256)),
            i64::from(p[1].div_euclid(256)),
        );
        bbox = [
            bbox[0].min(x),
            bbox[1].min(y),
            bbox[2].max(x + 1),
            bbox[3].max(y + 1),
        ];
    }
    let bounds = plane_bounds(bbox, clip, i64::from(reach(radius)));
    // The plane is the exact region sampled, so it bounds the row table too.
    let plane_rect = PsdRect {
        left: bounds[0],
        top: bounds[1],
        right: bounds[2],
        bottom: bounds[3],
    };
    let Some(mut plane) = Feathered::new_cancellable(bounds, 0, 0) else {
        return Feathered::new([0, 0, 0, 0], 0, 0);
    };
    if plane.width > 0 {
        'rows: for (row, line) in plane.data.chunks_exact_mut(plane.width).enumerate() {
            #[cfg(test)]
            if let Some(job) = &job {
                if row > 0
                    && crate::filter::cancel_test_support::checkpoint(
                        job,
                        "mask-vector",
                        row as u64,
                    )
                {
                    break 'rows;
                }
            }
            if job.as_ref().is_some_and(|job| job.cancelled()) {
                break 'rows;
            }
            for (col, v) in line.iter_mut().enumerate() {
                if col.is_multiple_of(256) && job.as_ref().is_some_and(|job| job.cancelled()) {
                    break 'rows;
                }
                if mask.inside(bounds[0] + col as i32, bounds[1] + row as i32, plane_rect) {
                    *v = 255;
                }
            }
        }
    }
    if job.as_ref().is_some_and(|job| job.cancelled()) {
        return plane;
    }
    plane.blurred(radius)
}

type Entry = (Key, Arc<Feathered>);

/// Bumped whenever the shared cache changes, so per-thread caches drop
/// entries the shared one no longer pins.
static GENERATION: AtomicU64 = AtomicU64::new(0);
static SHARED: Mutex<Vec<Entry>> = Mutex::new(Vec::new());

thread_local! {
    static LOCAL: RefCell<(u64, Vec<Entry>)> = const { RefCell::new((0, Vec::new())) };
}

fn sample(key: Key, x: i32, y: i32, build: impl FnOnce() -> Feathered) -> u8 {
    let cached = LOCAL.with(|local| {
        let mut local = local.borrow_mut();
        let generation = GENERATION.load(Ordering::Acquire);
        if local.0 != generation {
            *local = (generation, Vec::new());
        }
        local
            .1
            .iter()
            .find(|(k, _)| *k == key)
            .map(|(_, plane)| plane.at(x, y))
    });
    if let Some(value) = cached {
        return value;
    }
    // Nested Rayon work may reenter this sampler on the same thread.
    let plane = shared_plane(key, build);
    let publish_local = || {
        LOCAL.with(|local| {
            let mut local = local.borrow_mut();
            let generation = GENERATION.load(Ordering::Acquire);
            if local.0 != generation {
                *local = (generation, Vec::new());
            }
            if !local.1.iter().any(|(k, _)| *k == key) {
                local.1.push((key, Arc::clone(&plane)));
            }
        })
    };
    match pictura_core::job::current() {
        Some(job) => {
            let _ = job.commit_if_active(publish_local);
        }
        None => publish_local(),
    }
    plane.at(x, y)
}

fn shared_hit(shared: &mut Vec<Entry>, key: Key) -> Option<Arc<Feathered>> {
    if let Some(i) = shared.iter().position(|(k, _)| *k == key) {
        let entry = shared.remove(i);
        let plane = Arc::clone(&entry.1);
        shared.push(entry);
        return Some(plane);
    }
    None
}

fn shared_plane(key: Key, build: impl FnOnce() -> Feathered) -> Arc<Feathered> {
    {
        let mut shared = SHARED.lock().unwrap_or_else(|e| e.into_inner());
        if let Some(plane) = shared_hit(&mut shared, key) {
            return plane;
        }
    }
    // Feathering joins nested Rayon work. Waiting on another initializer can
    // deadlock a worker executing a queued same-key lookup inside that join.
    let job = pictura_core::job::current();
    let plane = Arc::new(build());
    let publish = || {
        let mut shared = SHARED.lock().unwrap_or_else(|e| e.into_inner());
        if let Some(first) = shared_hit(&mut shared, key) {
            return first;
        }
        shared.push((key, Arc::clone(&plane)));
        if shared.len() > CAPACITY {
            shared.remove(0);
        }
        GENERATION.fetch_add(1, Ordering::AcqRel);
        Arc::clone(&plane)
    };
    match job {
        Some(job) => job.commit_if_active(publish).unwrap_or(plane),
        None => publish(),
    }
}

#[cfg(test)]
mod cache_tests;

#[cfg(test)]
mod tests {
    use super::*;
    use pictura_core::{PsdRect, VectorFillRule, VectorSubpath};

    const CANVAS: PsdRect = PsdRect {
        top: 0,
        left: 0,
        bottom: 256,
        right: 256,
    };

    /// A `w`×`w` raster mask at the origin: black left half, white right half.
    fn step(w: i32, default_color: u8) -> LayerMask {
        LayerMask {
            rect: PsdRect {
                top: 0,
                left: 0,
                bottom: w,
                right: w,
            },
            default_color,
            data: Some(
                (0..w * w)
                    .map(|i| if i % w < w / 2 { 0 } else { 255 })
                    .collect::<Vec<u8>>()
                    .into(),
            ),
            ..Default::default()
        }
    }

    #[test]
    fn cancelled_raster_feather_is_not_cached() {
        let mut mask = step(64, 0);
        mask.set_feather(8.0);
        let data = mask.data.as_ref().unwrap().clone();
        let expected = feather_raster(&mask, &data, 8.0, CANVAS);
        let key = Key {
            source: data.ident(),
            rect: [0, 0, 64, 64],
            clip: rect_key(CANVAS),
            outside: 0,
            feather: 8.0f64.to_bits(),
        };
        let token = pictura_core::job::JobProgress::new();
        let pause = crate::filter::cancel_test_support::pause_once(&token, "mask-raster");
        let worker_token = token.clone();
        let worker_mask = mask.clone();
        let worker_data = data.clone();
        let worker = std::thread::spawn(move || {
            pictura_core::job::scope(&worker_token, || {
                shared_plane(key, || {
                    feather_raster(&worker_mask, &worker_data, 8.0, CANVAS)
                })
            })
        });
        let reached = pause.wait();
        token.cancel();
        pause.release();
        worker.join().expect("mask worker panicked");
        assert!(reached && pause.completed_units() > 0);
        let rebuilt = shared_plane(key, || feather_raster(&mask, &data, 8.0, CANVAS));
        assert_eq!(rebuilt.data, expected.data);
    }

    #[test]
    fn density_lifts_the_mask_toward_white() {
        let mut mask = step(4, 0);
        assert_eq!(
            raster(&mask, CANVAS, 0, 0),
            0,
            "full density is the painted mask"
        );
        mask.density = 128;
        assert_eq!(raster(&mask, CANVAS, 0, 0), 127);
        assert_eq!(raster(&mask, CANVAS, 3, 0), 255, "white stays white");
        mask.density = 0;
        assert_eq!(
            raster(&mask, CANVAS, 0, 0),
            255,
            "zero density reveals everything"
        );
        mask.disabled = true;
        mask.density = 255;
        assert_eq!(
            raster(&mask, CANVAS, 0, 0),
            255,
            "a disabled mask still reveals"
        );
    }

    #[test]
    fn feather_ramps_a_hard_edge_monotonically() {
        let mut mask = step(64, 0);
        mask.set_feather(8.0);
        // The edge is at x = 32; the rect's own edges (default colour 0) are
        // more than a ramp's width away from 20..44.
        let row: Vec<u8> = (20..44).map(|x| raster(&mask, CANVAS, x, 32)).collect();
        assert!(row.windows(2).all(|w| w[0] <= w[1]), "{row:?}");
        assert!(row[12] > 0 && row[12] < 255, "the edge softens: {row:?}");
        assert_eq!(row[0], 0, "far from the edge stays black");
        assert_eq!(row[23], 255, "far from the edge stays white");
    }

    #[test]
    fn feather_reaches_past_the_rect_into_the_default_colour() {
        let mut mask = step(16, 0);
        mask.set_feather(8.0);
        assert!(
            raster(&mask, CANVAS, 16, 8) > 0,
            "the white side bleeds past the rect"
        );
        assert_eq!(
            raster(&mask, CANVAS, 200, 8),
            0,
            "far outside is the default colour"
        );
    }

    #[test]
    fn painting_the_mask_retires_its_feathered_plane() {
        let mut mask = step(32, 0);
        mask.set_feather(4.0);
        let before = raster(&mask, CANVAS, 4, 16);
        assert_eq!(before, 0);
        mask.data.as_mut().unwrap().as_mut_slice().fill(255);
        assert_eq!(
            raster(&mask, CANVAS, 4, 16),
            255,
            "the cache follows the new pixels"
        );
    }

    #[test]
    fn a_feathered_vector_mask_softens_and_inverts() {
        let p = |x: i32, y: i32| [x * 256, y * 256];
        let mut mask = VectorMask {
            subpaths: vec![VectorSubpath {
                closed: true,
                operation: 1,
                fill_rule: VectorFillRule::EvenOdd,
                points: vec![p(0, 0), p(32, 0), p(32, 32), p(0, 32)],
            }],
            ..Default::default()
        };
        assert_eq!(
            vector(Some(&mask), CANVAS, 31, 16),
            255,
            "a hard edge without feather"
        );
        mask.set_feather(6.0);
        let inside_edge = vector(Some(&mask), CANVAS, 31, 16);
        assert!(inside_edge > 0 && inside_edge < 255, "{inside_edge}");
        assert!(
            vector(Some(&mask), CANVAS, 33, 16) > 0,
            "the ramp crosses the path"
        );
        assert_eq!(vector(Some(&mask), CANVAS, 16, 16), 255);
        mask.invert = true;
        assert_eq!(vector(Some(&mask), CANVAS, 31, 16), 255 - inside_edge);
        mask.invert = false;
        mask.density = 0;
        assert_eq!(vector(Some(&mask), CANVAS, 100, 100), 255);
    }

    #[test]
    fn file_bounds_far_off_the_canvas_do_not_size_the_plane() {
        // Unclipped, the raster plane would be ~2^64 bytes and the vector one
        // ~16 GB (the path is kept short so its row table stays small).
        let mut mask = LayerMask {
            rect: PsdRect {
                top: i32::MIN,
                left: i32::MIN,
                bottom: i32::MAX,
                right: i32::MAX,
            },
            default_color: 0,
            data: Some(vec![255u8; 4].into()),
            ..Default::default()
        };
        mask.set_feather(4.0);
        assert_eq!(
            raster(&mask, CANVAS, 10, 10),
            0,
            "past the data is the default"
        );
        let p = |x: i32, y: i32| [x, y];
        let mut path = VectorMask {
            subpaths: vec![VectorSubpath {
                closed: true,
                operation: 1,
                fill_rule: VectorFillRule::EvenOdd,
                points: vec![
                    p(i32::MIN, 0),
                    p(i32::MAX, 0),
                    p(i32::MAX, 256 * 1000),
                    p(i32::MIN, 256 * 1000),
                ],
            }],
            ..Default::default()
        };
        path.set_feather(4.0);
        assert_eq!(vector(Some(&path), CANVAS, 128, 128), 255);
    }

    #[test]
    fn a_mask_off_the_canvas_still_feathers_onto_its_edge() {
        let mut mask = step(16, 0);
        mask.rect.left = 256;
        mask.rect.right = 272;
        mask.data.as_mut().unwrap().as_mut_slice().fill(255);
        mask.set_feather(8.0);
        assert!(
            raster(&mask, CANVAS, 255, 8) > 0,
            "the ramp crosses the clip"
        );
        assert_eq!(raster(&mask, CANVAS, 100, 8), 0);
    }

    #[test]
    fn unusable_feathers_are_none() {
        for f in [0.0, -1.0, f64::NAN, f64::INFINITY] {
            assert!(!is_refined(255, f), "{f}");
        }
        assert!(is_refined(255, 0.5));
        assert!(is_refined(254, 0.0));
        assert_eq!(radius(1000.0), FEATHER_MAX);
    }

    #[test]
    fn a_resolved_raster_gate_matches_the_per_pixel_raster() {
        let mut mask = step(16, 0);
        let plain = resolve_raster(Some(&mask), CANVAS);
        for y in 0..16 {
            for x in 0..16 {
                assert_eq!(
                    plain.u8_at(x, y),
                    raster(&mask, CANVAS, x, y),
                    "plain ({x}, {y})"
                );
            }
        }
        mask.set_feather(4.0);
        let feathered = resolve_raster(Some(&mask), CANVAS);
        for y in 0..16 {
            for x in 0..16 {
                assert_eq!(
                    feathered.u8_at(x, y),
                    raster(&mask, CANVAS, x, y),
                    "feathered ({x}, {y})"
                );
            }
        }
    }

    #[test]
    fn a_resolved_vector_gate_matches_the_per_pixel_vector() {
        let p = |x: i32, y: i32| [x * 256, y * 256];
        let mut mask = VectorMask {
            subpaths: vec![VectorSubpath {
                closed: true,
                operation: 1,
                fill_rule: VectorFillRule::EvenOdd,
                points: vec![p(0, 0), p(32, 0), p(32, 32), p(0, 32)],
            }],
            ..Default::default()
        };
        let plain = resolve_vector(Some(&mask), CANVAS);
        for y in 0..32 {
            for x in 0..32 {
                assert_eq!(
                    plain.u8_at(x, y),
                    vector(Some(&mask), CANVAS, x, y),
                    "plain ({x}, {y})"
                );
            }
        }
        mask.set_feather(6.0);
        let feathered = resolve_vector(Some(&mask), CANVAS);
        for y in 0..32 {
            for x in 0..32 {
                assert_eq!(
                    feathered.u8_at(x, y),
                    vector(Some(&mask), CANVAS, x, y),
                    "feathered ({x}, {y})"
                );
            }
        }
    }
}
