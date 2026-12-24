use super::*;

use crate::cxxqt_object::edit::Edit;
use core::pin::Pin;
use cxx_qt::CxxQtType;
use pictura_core::PsdRect;
use pictura_paint::healing::{
    move_layer, patch_layer, red_eye_layer, Adaptation, HealBlendMode, HealMode, HealStroke,
    MoveOptions, PatchOptions, Transfer,
};

fn native_healing_available(doc: &pictura_core::Document) -> bool {
    crate::cxxqt_object::helpers::effective_document_depth(doc) == pictura_core::BitDepth::Eight
}

pub(super) fn healing_begin(mut view: Pin<&mut PictureView>, diameter: i32, hardness: i32) -> bool {
    view.as_mut().rust_mut().begin_heal(diameter, hardness)
}

impl super::super::state::PictureViewRust {
    /// Begin a healing gesture on the active layer. False without a document, a
    /// layer target, or when another session owns the slot.
    pub(in crate::cxxqt_object) fn begin_heal(&mut self, diameter: i32, hardness: i32) -> bool {
        if crate::cxxqt_object::helpers::mask_editing(self) {
            return false;
        }
        if !self.slot_allows(super::super::document_session::SessionKind::Healing) {
            return false;
        }
        let begun = {
            let rust = &*self;
            let Some(doc) = rust.session.doc.as_ref() else {
                return false;
            };
            if !native_healing_available(doc) {
                return false;
            }
            let Some(path) = rust.layer_target.single() else {
                return false;
            };
            HealStroke::begin(
                doc,
                path,
                diameter.max(1) as u32,
                hardness.clamp(0, 100) as u8,
            )
            .map(|mut stroke| {
                if let Some(selection) = rust.session.selection.as_ref() {
                    stroke.set_selection(selection.coverage());
                }
                stroke
            })
        };
        match begun {
            Ok(stroke) => {
                self.session.live.set_heal_stroke(stroke);
                true
            }
            Err(_) => false,
        }
    }
}

pub(super) fn healing_configure_tip(
    mut view: Pin<&mut PictureView>,
    spacing: i32,
    angle: i32,
    roundness: i32,
    diffusion: i32,
) {
    if let Some(stroke) = view.as_mut().rust_mut().session.live.heal_stroke_mut() {
        stroke.configure_tip(
            spacing.clamp(1, 1000) as u16,
            angle,
            roundness.clamp(0, 100) as u8,
            diffusion.clamp(0, 7) as u8,
        );
    }
}

pub(super) fn healing_set_blend(mut view: Pin<&mut PictureView>, mode: i32) -> bool {
    let Some(mode) = HealBlendMode::from_i32(mode) else {
        return false;
    };
    let mut rust = view.as_mut().rust_mut();
    let Some(doc) = rust.session.doc.as_ref() else {
        return false;
    };
    if !matches!(
        doc.document_color_mode(),
        pictura_core::ColorMode::Rgb | pictura_core::ColorMode::Grayscale
    ) && mode != HealBlendMode::Normal
    {
        return false;
    }
    let Some(stroke) = rust.session.live.heal_stroke_mut() else {
        return false;
    };
    stroke.set_blend_mode(mode);
    true
}

pub(super) fn healing_set_pattern(
    mut view: Pin<&mut PictureView>,
    pattern: i32,
    preset: &[u8],
) -> bool {
    use pictura_codec::preset_library::{decode, Format, Kind, Payload};
    let (width, height, rgba) = if preset.is_empty() {
        let Some(tile) = usize::try_from(pattern)
            .ok()
            .and_then(pictura_render::builtin_pattern)
        else {
            return false;
        };
        (tile.width, tile.height, tile.rgba.to_vec())
    } else {
        let Ok(mut set) = decode(Kind::Patterns, Format::Native, preset) else {
            return false;
        };
        let Some(Payload::Pattern(tile)) = set.library.entries.pop().map(|row| row.payload) else {
            return false;
        };
        (tile.width, tile.height, tile.rgba.to_vec())
    };
    if width == 0 || height == 0 || rgba.len() != width as usize * height as usize * 4 {
        return false;
    }
    let mut data = rgba.as_chunks::<4>().0.to_vec();
    let mut rust = view.as_mut().rust_mut();
    let Some(doc) = rust.session.doc.as_ref() else {
        return false;
    };
    if !matches!(
        doc.document_color_mode(),
        pictura_core::ColorMode::Rgb | pictura_core::ColorMode::Grayscale
    ) {
        return false;
    }
    if doc.document_color_mode() == pictura_core::ColorMode::Grayscale {
        for pixel in &mut data {
            let gray = pictura_core::rec601_luma(pixel[0], pixel[1], pixel[2]);
            pixel[0] = gray;
            pixel[1] = gray;
            pixel[2] = gray;
        }
    }
    if data.iter().all(|pixel| pixel == &data[0]) {
        return false;
    }
    let Some(stroke) = rust.session.live.heal_stroke_mut() else {
        return false;
    };
    stroke.set_pattern_surface(pictura_paint::healing::RgbaImage {
        width: width as i32,
        height: height as i32,
        data,
    });
    true
}

// ponytail: whole-surface sampling is capped until bounded compositing is available.
const HEALING_SOURCE_PIXEL_LIMIT: u64 = 4_194_304;

fn healing_source_size_supported(width: u32, height: u32) -> bool {
    u64::from(width) * u64::from(height) <= HEALING_SOURCE_PIXEL_LIMIT
}

fn healing_source_depth_supported(doc: &pictura_core::Document) -> bool {
    pictura_render::document_bit_depth(doc) == pictura_core::BitDepth::Eight
}

pub(super) fn healing_source_supported(view: &PictureView) -> bool {
    view.rust().session.doc.as_ref().is_some_and(|doc| {
        healing_source_size_supported(doc.width, doc.height)
            && healing_source_depth_supported(doc)
            && matches!(
                doc.document_color_mode(),
                pictura_core::ColorMode::Rgb | pictura_core::ColorMode::Grayscale
            )
    })
}

fn healing_source(
    view: &PictureView,
    sampling: i32,
    ignore_adjustments: bool,
) -> Option<pictura_paint::healing::RgbaImage> {
    use pictura_paint::stamp::{
        layer_surface, sample_scope, surface_from_composite, CloneSampling,
    };
    let rust = view.rust();
    let doc = rust.session.doc.as_ref()?;
    if !healing_source_supported(view) {
        return None;
    }
    let path = rust.layer_target.single()?;
    let sampling = CloneSampling::from_i32(sampling)?;
    let mut image = match sample_scope(doc, path, sampling, ignore_adjustments) {
        Some(scope) => surface_from_composite(&pictura_render::composite_rgba(&scope)),
        None => layer_surface(doc, path)?,
    };
    if doc.document_color_mode() == pictura_core::ColorMode::Grayscale
        && sampling == CloneSampling::CurrentLayer
    {
        for px in &mut image.data {
            px[1] = px[0];
            px[2] = px[0];
        }
    }
    Some(image)
}

pub(super) fn healing_set_source_current(
    mut view: Pin<&mut PictureView>,
    sampling: i32,
    ignore_adjustments: bool,
) -> bool {
    let Some(source) = healing_source(view.as_ref().get_ref(), sampling, ignore_adjustments) else {
        return false;
    };
    let mut rust = view.as_mut().rust_mut();
    let Some(stroke) = rust.session.live.heal_stroke_mut() else {
        return false;
    };
    stroke.set_source_surface(source);
    true
}

pub(super) fn healing_set_source(
    mut view: Pin<&mut PictureView>,
    source: &PictureView,
    sampling: i32,
    ignore_adjustments: bool,
) -> bool {
    let target_mode = view
        .as_ref()
        .get_ref()
        .rust()
        .session
        .doc
        .as_ref()
        .map(|doc| doc.document_color_mode());
    let source_mode = source
        .rust()
        .session
        .doc
        .as_ref()
        .map(|doc| doc.document_color_mode());
    if target_mode.is_none() || target_mode != source_mode {
        return false;
    }
    let Some(image) = healing_source(source, sampling, ignore_adjustments) else {
        return false;
    };
    let mut rust = view.as_mut().rust_mut();
    let Some(stroke) = rust.session.live.heal_stroke_mut() else {
        return false;
    };
    stroke.set_source_surface(image);
    true
}

pub(super) fn healing_dab(view: Pin<&mut PictureView>, x: f64, y: f64) -> bool {
    healing_dab_scaled(view, x, y, 1.0)
}

pub(super) fn healing_dab_scaled(
    mut view: Pin<&mut PictureView>,
    x: f64,
    y: f64,
    scale: f64,
) -> bool {
    let mut rust = view.as_mut().rust_mut();
    let Some(stroke) = rust.session.live.heal_stroke_mut() else {
        return false;
    };
    // A dab only grows the mask; the pixels change on commit.
    stroke.dab_scaled(x as f32, y as f32, scale as f32);
    true
}

pub(super) fn healing_preview(
    mut view: Pin<&mut PictureView>,
    source_x: i32,
    source_y: i32,
    anchor_x: f64,
    anchor_y: f64,
    scale_x: f64,
    scale_y: f64,
    angle: f64,
    x: &mut i32,
    y: &mut i32,
) -> cxx_qt_lib::QImage {
    let mut rust = view.as_mut().rust_mut();
    let session = &mut rust.session;
    let (Some(stroke), Some(doc)) = (session.live.heal_stroke_mut(), session.doc.as_ref()) else {
        return Default::default();
    };
    let transform = pictura_paint::stamp::SourceTransform {
        scale_x: scale_x as f32,
        scale_y: scale_y as f32,
        angle_deg: angle as f32,
    };
    if transform.scale_x == 0.0 || transform.scale_y == 0.0 {
        return Default::default();
    }
    let Some(result) = stroke.preview(
        doc,
        (source_x, source_y),
        (anchor_x as f32, anchor_y as f32),
        transform,
        (*x, *y),
    ) else {
        return Default::default();
    };
    let pixels = pictura_render::composite_region(&result.document, result.dirty);
    *x = result.dirty.left;
    *y = result.dirty.top;
    let display = pictura_codec::display_to_srgb(&result.document, &pixels);
    super::super::helpers_composite::buffer_to_image(&display)
}

pub(super) fn healing_commit(
    mut view: Pin<&mut PictureView>,
    mode: i32,
    use_source: bool,
    source_x: i32,
    source_y: i32,
    texture_only: bool,
) -> bool {
    let source = use_source.then_some((source_x, source_y));
    let transfer = if texture_only {
        Transfer::TextureOnly
    } else {
        Transfer::Full
    };
    let heal_mode = HealMode::from_i32(mode).unwrap_or_default();
    let outcome = {
        let stroke = view.as_mut().rust_mut().session.live.take_heal_stroke();
        let Some(stroke) = stroke else {
            return false;
        };
        let mut rust = view.as_mut().rust_mut();
        let Some(doc) = rust.session.doc.as_mut() else {
            return false;
        };
        if !native_healing_available(doc) {
            return false;
        }
        match stroke.finish(doc, heal_mode, source, transfer, None) {
            Ok(outcome) => outcome,
            Err(_) => return false,
        }
    };
    let Some(outcome) = outcome else {
        return false;
    };
    let label = if source.is_some() {
        "Healing Brush"
    } else {
        "Spot Healing Brush"
    };
    {
        let mut rust = view.as_mut().rust_mut();
        rust.session.doc.set(Some(outcome.document));
    }
    view.as_mut()
        .edit(label, |_| Edit::regions(vec![outcome.dirty], true));
    true
}

pub(super) fn healing_commit_transformed(
    mut view: Pin<&mut PictureView>,
    source_x: i32,
    source_y: i32,
    anchor_x: f64,
    anchor_y: f64,
    scale_x: f64,
    scale_y: f64,
    angle: f64,
) -> bool {
    if scale_x == 0.0 || scale_y == 0.0 {
        return false;
    }
    let outcome = {
        let Some(stroke) = view.as_mut().rust_mut().session.live.take_heal_stroke() else {
            return false;
        };
        let mut rust = view.as_mut().rust_mut();
        let Some(doc) = rust.session.doc.as_mut() else {
            return false;
        };
        if !native_healing_available(doc) {
            return false;
        }
        let transform = pictura_paint::stamp::SourceTransform {
            scale_x: scale_x as f32,
            scale_y: scale_y as f32,
            angle_deg: angle as f32,
        };
        match stroke.finish(
            doc,
            HealMode::default(),
            Some((source_x, source_y)),
            Transfer::Full,
            Some(((anchor_x as f32, anchor_y as f32), transform)),
        ) {
            Ok(Some(outcome)) => outcome,
            _ => return false,
        }
    };
    view.as_mut()
        .rust_mut()
        .session
        .doc
        .set(Some(outcome.document));
    view.as_mut().edit("Healing Brush", |_| {
        Edit::regions(vec![outcome.dirty], true)
    });
    true
}

pub(super) fn healing_cancel(mut view: Pin<&mut PictureView>) {
    view.as_mut().rust_mut().session.live.clear_heal_stroke();
}

pub(super) fn healing_active(view: &PictureView) -> bool {
    view.rust().session.live.heal_stroke().is_some()
}

pub(super) fn patch_selection(
    mut view: Pin<&mut PictureView>,
    dx: i32,
    dy: i32,
    content_aware: bool,
    destination: bool,
    transparent: bool,
) -> bool {
    let options = PatchOptions {
        dx,
        dy,
        content_aware,
        destination,
        transparent,
    };
    let dirty = {
        let mut rust = view.as_mut().rust_mut();
        let rust = &mut *rust;
        let (Some(doc), Some(selection), Some(path)) = (
            rust.session.doc.as_mut(),
            rust.session.selection.as_ref(),
            rust.layer_target.single(),
        ) else {
            return false;
        };
        if !native_healing_available(doc) {
            return false;
        }
        match patch_layer(doc, path, &selection.coverage(), options) {
            Ok(Some(dirty)) => dirty,
            _ => return false,
        }
    };
    view.as_mut()
        .edit("Patch Tool", |_| Edit::regions(vec![dirty], true));
    true
}

pub(super) fn content_aware_move(
    mut view: Pin<&mut PictureView>,
    dx: i32,
    dy: i32,
    extend: bool,
    adaptation: i32,
) -> bool {
    let options = MoveOptions {
        dx,
        dy,
        extend,
        adaptation: Adaptation::from_i32(adaptation).unwrap_or_default(),
    };
    let dirty = {
        let mut rust = view.as_mut().rust_mut();
        let rust = &mut *rust;
        let (Some(doc), Some(selection), Some(path)) = (
            rust.session.doc.as_mut(),
            rust.session.selection.as_mut(),
            rust.layer_target.single(),
        ) else {
            return false;
        };
        if !native_healing_available(doc) {
            return false;
        }
        match move_layer(doc, path, &selection.coverage(), options) {
            Ok(Some(dirty)) => {
                *selection = selection.translate(dx, dy);
                dirty
            }
            _ => return false,
        }
    };
    view.as_mut().rust_mut().session.touch_selection();
    view.as_mut()
        .edit("Content-Aware Move", |_| Edit::regions(vec![dirty], true));
    true
}

pub(super) fn red_eye(
    mut view: Pin<&mut PictureView>,
    x: i32,
    y: i32,
    width: i32,
    height: i32,
    pupil: i32,
    darken: i32,
) -> bool {
    let rect = PsdRect {
        top: y,
        left: x,
        bottom: y + height.max(0),
        right: x + width.max(0),
    };
    let dirty = {
        let mut rust = view.as_mut().rust_mut();
        let rust = &mut *rust;
        let (Some(doc), Some(path)) = (rust.session.doc.as_mut(), rust.layer_target.single())
        else {
            return false;
        };
        if !native_healing_available(doc) {
            return false;
        }
        let (pupil, darken) = (pupil.clamp(0, 100) as u32, darken.clamp(0, 100) as u32);
        match red_eye_layer(doc, path, rect, pupil, darken) {
            Ok(Some(dirty)) => dirty,
            _ => return false,
        }
    };
    view.as_mut()
        .edit("Red Eye Tool", |_| Edit::regions(vec![dirty], true));
    true
}

#[cfg(test)]
mod source_size_tests {
    #[test]
    fn healing_source_depth() {
        use pictura_core::{BitDepth, Document};
        let mut source = Document::from_rgba("Source", 2, 2, &[255; 16]);
        assert!(super::healing_source_depth_supported(&source));
        for depth in [BitDepth::Sixteen, BitDepth::ThirtyTwo] {
            pictura_render::convert_bit_depth(&mut source, depth).expect("native source depth");
            assert_eq!(source.document_bit_depth(), depth);
            assert!(!super::healing_source_depth_supported(&source));
        }
    }

    #[test]
    fn healing_source_limit() {
        assert!(super::healing_source_size_supported(2048, 2048));
        assert!(!super::healing_source_size_supported(2049, 2048));
        assert!(!super::healing_source_size_supported(u32::MAX, u32::MAX));
    }
}
