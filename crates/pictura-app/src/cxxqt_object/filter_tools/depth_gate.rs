//! The depth and mode gates of the filters CS6 restricts: Adaptive Wide
//! Angle and Vanishing Point are missing from its 16- and 32-bpc filter
//! lists, and Lens Correction takes 8- and 16-bit RGB or Grayscale. Every
//! commit path refuses other documents.

use cxx_qt::CxxQtType;
use cxx_qt_lib::QString;
use pictura_core::{BitDepth, ColorMode, Document};

use super::super::qobject::PictureView;

/// Whether the mode the user sees is RGB or Grayscale: a CMYK or Lab
/// conversion keeps RGB working planes and records its mode separately.
fn rgb_or_gray(doc: &Document) -> bool {
    matches!(
        pictura_render::document_color_mode(doc),
        ColorMode::Rgb | ColorMode::Grayscale
    )
}

/// 8-bit RGB or Grayscale.
pub(in crate::cxxqt_object) fn document_supported(doc: &Document) -> bool {
    crate::cxxqt_object::helpers::effective_document_depth(doc) == BitDepth::Eight
        && rgb_or_gray(doc)
}

/// 8- or 16-bit RGB or Grayscale.
pub(in crate::cxxqt_object) fn lens_supported(doc: &Document) -> bool {
    matches!(
        crate::cxxqt_object::helpers::effective_document_depth(doc),
        BitDepth::Eight | BitDepth::Sixteen
    ) && rgb_or_gray(doc)
}

fn native_filter_refusal(doc: &Document, path: &str) -> Option<String> {
    match pictura_render::apply_image_native(doc, path) {
        Ok(false) => None,
        Ok(true) => Some("This filter cannot edit native high-depth pixel channels".to_string()),
        Err(error) => Some(error.to_string()),
    }
}

pub(in crate::cxxqt_object) fn native_target_refusal(
    rust: &crate::cxxqt_object::state::PictureViewRust,
) -> Option<String> {
    if crate::cxxqt_object::hit_testing::mask_editing(rust)
        || super::smart_apply::on_smart_object(rust)
    {
        return None;
    }
    layer_native_refusal(rust)
}

/// Why the active layer's native channels cannot be filtered, whatever mask is
/// being edited.
pub(super) fn layer_native_refusal(
    rust: &crate::cxxqt_object::state::PictureViewRust,
) -> Option<String> {
    let doc = rust.session.doc.as_ref()?;
    let path = rust.layer_target.single()?;
    native_filter_refusal(doc, path)
}

pub(super) fn filter_document_takes(view: &PictureView, kind: &QString) -> bool {
    let kind = kind.to_string();
    depth_refusal(&kind, view.rust().session.doc.as_ref()).is_none()
        && native_target_refusal(view.rust()).is_none()
        && super::smart_apply::smart_refusal(&kind, view.rust()).is_none()
}

/// Why `kind` may not commit on `doc`, whichever path (Last Filter
/// included) asks for it.
pub(in crate::cxxqt_object) fn depth_refusal(kind: &str, doc: Option<&Document>) -> Option<String> {
    let Some(doc) = doc else {
        return Some(
            match kind {
                "lens-correction" => {
                    "Lens Correction needs an 8- or 16-bit RGB or Grayscale document"
                }
                "adaptive-wide-angle" => {
                    "Adaptive Wide Angle needs an 8-bit RGB or Grayscale document"
                }
                "vanishing-point" => "Vanishing Point needs an 8-bit RGB or Grayscale document",
                _ => "No document",
            }
            .to_string(),
        );
    };
    if matches!(
        doc.document_color_mode(),
        ColorMode::Bitmap | ColorMode::Indexed
    ) {
        return Some("Filters are unavailable in Bitmap and Indexed documents".to_string());
    }
    if kind == "lighting-effects" && doc.document_color_mode() != ColorMode::Rgb {
        return Some("Lighting Effects requires an RGB document".to_string());
    }
    let existing = match kind {
        "adaptive-wide-angle" => Some((
            "Adaptive Wide Angle",
            document_supported as fn(&Document) -> bool,
            "an 8-bit",
        )),
        "vanishing-point" => Some((
            "Vanishing Point",
            document_supported as fn(&Document) -> bool,
            "an 8-bit",
        )),
        "lens-correction" => Some((
            "Lens Correction",
            lens_supported as fn(&Document) -> bool,
            "an 8- or 16-bit",
        )),
        _ => None,
    };
    if let Some((name, takes, what)) = existing {
        return (!takes(doc)).then(|| format!("{name} needs {what} RGB or Grayscale document"));
    }
    let depth = crate::cxxqt_object::helpers::effective_document_depth(doc);
    if matches!(depth, BitDepth::One | BitDepth::Eight) {
        return None;
    }
    // These cells have no confirmed CS6 rule or describe later extensions.
    if matches!(
        kind,
        "field-blur"
            | "iris-blur"
            | "tilt-shift"
            | "blur-gallery"
            | "path-blur"
            | "spin-blur"
            | "oil-paint"
            | "lighting-effects"
            | "picture-frame"
            | "hdr-toning"
            | "embed-watermark"
    ) || pictura_filters::catalogue::descriptor(kind).is_none()
    {
        return None;
    }
    let hdr = matches!(
        kind,
        "average"
            | "box-blur"
            | "gaussian-blur"
            | "motion-blur"
            | "radial-blur"
            | "shape-blur"
            | "surface-blur"
            | "add-noise"
            | "clouds"
            | "difference-clouds"
            | "lens-flare"
            | "smart-sharpen"
            | "unsharp-mask"
            | "de-interlace"
            | "ntsc-colors"
            | "emboss"
            | "high-pass"
            | "maximum"
            | "minimum"
            | "offset"
    );
    let sixteen_only = matches!(
        kind,
        "liquify"
            | "blur"
            | "blur-more"
            | "lens-blur"
            | "despeckle"
            | "dust-and-scratches"
            | "median"
            | "reduce-noise"
            | "fibers"
            | "sharpen"
            | "sharpen-edges"
            | "sharpen-more"
            | "find-edges"
            | "solarize"
            | "custom"
    );
    let allowed = hdr || (depth == BitDepth::Sixteen && sixteen_only);
    (!allowed).then(|| format!("{kind} is unavailable at this bit depth"))
}

pub(in crate::cxxqt_object) fn filter_params_allowed(
    kind: &str,
    params: &[f64],
    doc: Option<&Document>,
) -> bool {
    if depth_refusal(kind, doc).is_some() {
        return false;
    }
    if kind == "smart-sharpen"
        && doc.is_some_and(|doc| {
            crate::cxxqt_object::helpers::effective_document_depth(doc) == BitDepth::ThirtyTwo
        })
    {
        let spec = pictura_filters::FilterKind::SmartSharpen.spec();
        return ["shadow_amount", "highlight_amount"]
            .iter()
            .all(|key| spec.value(params, key).unwrap_or_default() == 0.0);
    }
    true
}

#[cfg(test)]
mod availability_tests {
    use super::*;

    #[test]
    fn filter_depth_matrix() {
        let rgb8 = Document::new(1, 1, ColorMode::Rgb, BitDepth::Eight);
        let rgb16 = Document::new(1, 1, ColorMode::Rgb, BitDepth::Sixteen);
        let rgb32 = Document::new(1, 1, ColorMode::Rgb, BitDepth::ThirtyTwo);
        let bitmap = Document::new(1, 1, ColorMode::Bitmap, BitDepth::One);
        let indexed = Document::new(1, 1, ColorMode::Indexed, BitDepth::Eight);
        for doc in [&bitmap, &indexed] {
            assert!(depth_refusal("gaussian-blur", Some(doc)).is_some());
        }
        assert!(depth_refusal("smart-blur", Some(&rgb8)).is_none());
        for kind in ["smart-blur", "displace", "colored-pencil"] {
            assert!(depth_refusal(kind, Some(&rgb16)).is_some(), "{kind}");
            assert!(depth_refusal(kind, Some(&rgb32)).is_some(), "{kind}");
        }
        for kind in ["gaussian-blur", "difference-clouds", "smart-sharpen"] {
            assert!(depth_refusal(kind, Some(&rgb16)).is_none(), "{kind}");
            assert!(depth_refusal(kind, Some(&rgb32)).is_none(), "{kind}");
        }
        assert!(depth_refusal("lens-blur", Some(&rgb16)).is_none());
        assert!(depth_refusal("lens-blur", Some(&rgb32)).is_some());
        assert!(depth_refusal("path-blur", Some(&rgb32)).is_none());
        let sixteen = [
            "liquify",
            "average",
            "blur",
            "blur-more",
            "box-blur",
            "gaussian-blur",
            "lens-blur",
            "motion-blur",
            "radial-blur",
            "surface-blur",
            "shape-blur",
            "lens-correction",
            "add-noise",
            "despeckle",
            "dust-and-scratches",
            "median",
            "reduce-noise",
            "fibers",
            "clouds",
            "difference-clouds",
            "lens-flare",
            "sharpen",
            "sharpen-edges",
            "sharpen-more",
            "smart-sharpen",
            "unsharp-mask",
            "emboss",
            "find-edges",
            "solarize",
            "de-interlace",
            "ntsc-colors",
            "custom",
            "high-pass",
            "maximum",
            "minimum",
            "offset",
        ];
        let thirty_two = [
            "average",
            "box-blur",
            "gaussian-blur",
            "motion-blur",
            "radial-blur",
            "shape-blur",
            "surface-blur",
            "add-noise",
            "clouds",
            "difference-clouds",
            "lens-flare",
            "smart-sharpen",
            "unsharp-mask",
            "de-interlace",
            "ntsc-colors",
            "emboss",
            "high-pass",
            "maximum",
            "minimum",
            "offset",
        ];
        let unresolved = [
            "field-blur",
            "iris-blur",
            "tilt-shift",
            "blur-gallery",
            "path-blur",
            "spin-blur",
            "oil-paint",
            "lighting-effects",
            "picture-frame",
            "hdr-toning",
            "embed-watermark",
        ];
        for spec in pictura_filters::catalogue::all().filter(|spec| spec.menu) {
            let id = spec.id;
            let expected16 = sixteen.contains(&id) || unresolved.contains(&id);
            let expected32 = thirty_two.contains(&id) || unresolved.contains(&id);
            assert_eq!(
                depth_refusal(id, Some(&rgb16)).is_none(),
                expected16,
                "16-bit {id}"
            );
            assert_eq!(
                depth_refusal(id, Some(&rgb32)).is_none(),
                expected32,
                "32-bit {id}"
            );
        }
        let mut notice_only = rgb8.clone();
        notice_only
            .source
            .set_native(Some(BitDepth::Sixteen), None)
            .unwrap();
        assert!(!notice_only.retains_source_depth());
        assert!(depth_refusal("smart-blur", Some(&notice_only)).is_none());
        let mut retained_indexed = rgb8.clone();
        retained_indexed
            .source
            .set_encoding(Some(ColorMode::Indexed), Some([0; 768]))
            .unwrap();
        assert_eq!(retained_indexed.mode, ColorMode::Rgb);
        assert!(depth_refusal("gaussian-blur", Some(&retained_indexed)).is_some());
        let mut retained_cmyk = rgb8.clone();
        retained_cmyk
            .source
            .set_encoding(Some(ColorMode::Cmyk), None)
            .unwrap();
        assert_eq!(retained_cmyk.mode, ColorMode::Rgb);
        assert!(depth_refusal("lens-correction", Some(&retained_cmyk)).is_some());
    }
    #[test]
    fn filter_mode_matrix() {
        let rgb = Document::new(1, 1, ColorMode::Rgb, BitDepth::Eight);
        assert!(depth_refusal("lighting-effects", Some(&rgb)).is_none());
        for mode in [ColorMode::Grayscale, ColorMode::Cmyk, ColorMode::Lab] {
            let mut retained = rgb.clone();
            retained.source.set_encoding(Some(mode), None).unwrap();
            assert!(depth_refusal("lighting-effects", Some(&retained)).is_some());
        }
    }

    #[test]
    fn native_filter_preserves_authoritative_channels() {
        use crate::cxxqt_object::tests::pixel_layer;
        use pictura_core::{Samples, SourceChannels};

        for depth in [BitDepth::Sixteen, BitDepth::ThirtyTwo] {
            let mut doc = Document::new(1, 1, ColorMode::Rgb, BitDepth::Eight);
            doc.source.set_native(Some(depth), None).unwrap();
            let mut layer = pixel_layer("native", 1, 1, (20, 40, 60));
            let sample = || match depth {
                BitDepth::Sixteen => Samples::U16(vec![12345].into()),
                BitDepth::ThirtyTwo => Samples::F32(vec![1.5].into()),
                _ => unreachable!(),
            };
            layer.source_channels = Some(SourceChannels::new(
                depth,
                layer.rect,
                vec![(0, sample()), (1, sample()), (2, sample())],
            ));
            doc.layers = pictura_core::LayerStack::from_layers(vec![layer]);
            assert!(native_filter_refusal(&doc, "0").is_some());
            doc.layers[0].source_channels = None;
            assert!(native_filter_refusal(&doc, "0").is_none());
        }
    }
}
