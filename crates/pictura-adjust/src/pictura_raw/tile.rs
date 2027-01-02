//! Coordinate context and sampling margins for synchronous Raw preview workers.

use pictura_core::PicturaRawSettings;
use std::cell::Cell;

use super::{basic, detail, effects, lens};

#[derive(Clone, Copy)]
struct Tile {
    origin: [usize; 2],
    size: [usize; 2],
}

thread_local! {
    static TILE: Cell<Option<Tile>> = const { Cell::new(None) };
}

/// Run an adjustment on this thread using post-geometry level coordinates.
/// `origin` includes the halo. `size` is the complete level's width and height.
/// A caller must apply source geometry before entering the adjustment pipeline.
pub fn with_raw_tile<T>(origin: [usize; 2], size: [usize; 2], f: impl FnOnce() -> T) -> T {
    struct Restore(Option<Tile>);
    impl Drop for Restore {
        fn drop(&mut self) {
            TILE.set(self.0);
        }
    }
    let _restore = Restore(TILE.replace(Some(Tile { origin, size })));
    f()
}

pub(super) fn frame(width: usize, height: usize) -> ([usize; 2], [usize; 2]) {
    match TILE.get() {
        Some(tile) => (tile.origin, tile.size),
        None => ([0, 0], [width, height]),
    }
}

/// Return the border needed around each output tile, or `None` if a complete
/// level is required. The source sampler handles crop, flip and rotation.
pub fn raw_tile_halo(settings: &PicturaRawSettings) -> Option<usize> {
    let tools = &settings.tools;
    let (distortion, _, transform) = lens::corrections(&settings.lens);
    if !tools.spots.is_empty()
        || !tools.red_eyes.is_empty()
        || !tools.locals.is_empty()
        || transform
        || distortion != 0
    {
        return None;
    }
    let mut halo = 0;
    if settings.basic.clarity.unwrap_or_default() != 0.0 {
        halo += basic::MAX_CLARITY_RADIUS;
    }
    if settings.effects.texture.unwrap_or_default() != 0 {
        halo += super::TEXTURE_RADIUS;
    }
    let d = &settings.detail;
    if d.noise_luminance.unwrap_or_default() > 0 {
        halo += 1;
    }
    if d.sharpen_amount.unwrap_or_default() > 0 {
        halo += detail::sharpen_radius(d).ceil() as usize;
    }
    if d.noise_color.unwrap_or_default() > 0 {
        halo += detail::color_radius(d).ceil() as usize;
    }
    if settings.lens.remove_ca == Some(1) {
        halo += 1;
    }
    // Grain smooths an independent noise field, not the adjusted pixels.
    if settings.effects.grain_amount.unwrap_or_default() != 0 {
        halo = halo.max(effects::grain_radius(&settings.effects).ceil() as usize);
    }
    Some(halo)
}
