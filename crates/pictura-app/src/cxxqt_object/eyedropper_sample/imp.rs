use super::*;

use super::super::hit_testing::{mean_argb, sample_argb_scoped as sample_scoped, sample_box};
use super::super::picture::picture_region;
use cxx_qt::CxxQtType;
use pictura_core::PixelBuffer;
use pictura_render::planar::sample_planar_argb;

pub(crate) fn sample_argb_scoped(view: &PictureView, x: i32, y: i32, size: i32, scope: i32) -> u32 {
    let rust = view.rust();
    let Some(doc) = rust.session.doc.as_ref() else {
        return 0;
    };
    let path = rust.layer_target.single().unwrap_or_default();
    sample_scoped(doc, path, x, y, size, scope)
}

pub(crate) fn sample_argb_shown(view: &PictureView, x: i32, y: i32, size: i32) -> u32 {
    let rust = view.rust();
    let Some(doc) = rust.session.doc.as_ref() else {
        return 0;
    };
    sample_box(x, y, size, doc.width as i32, doc.height as i32)
        .map_or(0, |at| mean_planar_argb(&picture_region(doc, rust, at)))
}

/// The mean colour of every pixel of `pixels`, as ARGB.
pub(crate) fn mean_planar_argb(pixels: &PixelBuffer) -> u32 {
    let (width, height) = (pixels.width as i32, pixels.height as i32);
    mean_argb((0..height).flat_map(|y| (0..width).map(move |x| sample_planar_argb(pixels, x, y))))
}
