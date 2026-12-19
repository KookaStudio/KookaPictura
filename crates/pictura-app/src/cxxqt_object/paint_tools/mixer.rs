//! Mixer Brush sampled-load capture and transport.

use super::super::helpers_composite::{buffer_to_image, rgba_image};
use super::super::picture::picture_region;
use super::super::qobject::PictureView;
use core::pin::Pin;
use cxx_qt::CxxQtType;
use cxx_qt_lib::QImage;
use pictura_core::PsdRect;
use pictura_paint::healing::RgbaImage;
use pictura_paint::Stroke;

/// The sampled load as an RGBA surface, or `None` for an empty sample.
pub(super) fn sampled_load_image(sampled_load: &QImage) -> Option<RgbaImage> {
    (sampled_load.width() > 0 && sampled_load.height() > 0).then(|| RgbaImage {
        width: sampled_load.width(),
        height: sampled_load.height(),
        data: (0..sampled_load.height())
            .flat_map(|y| {
                (0..sampled_load.width()).map(move |x| {
                    let c = sampled_load.pixel_color(x, y);
                    [
                        c.red() as u8,
                        c.green() as u8,
                        c.blue() as u8,
                        c.alpha() as u8,
                    ]
                })
            })
            .collect(),
    })
}

pub(super) fn sample_mixer_load(
    mut view: Pin<&mut PictureView>,
    x: i32,
    y: i32,
    size: i32,
) -> QImage {
    let size = size.clamp(1, 5000);
    view.as_mut().settle_pending_composite();
    let rust = view.rust();
    let Some(doc) = rust.session.doc.as_ref() else {
        return QImage::default();
    };
    let left = x - size / 2;
    let top = y - size / 2;
    let rect = PsdRect {
        left,
        top,
        right: left + size,
        bottom: top + size,
    };
    let pixels = picture_region(doc, rust, rect);
    buffer_to_image(&pixels)
}

pub(super) fn mixer_sampled_load(view: &PictureView) -> QImage {
    let load = view
        .rust()
        .session
        .live
        .stroke()
        .and_then(Stroke::mixer_sampled_load);
    load.map_or_else(QImage::default, |load| {
        let bytes = load.data.into_iter().flatten().collect();
        rgba_image(bytes, load.width, load.height)
    })
}
