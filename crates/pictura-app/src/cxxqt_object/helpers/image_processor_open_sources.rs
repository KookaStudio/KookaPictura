//! Owned, admitted snapshots for Image Processor's Open Files source.

use cxx_qt::CxxQtType as _;
use pictura_core::{
    memory::{self, Reservation},
    BitDepth, BlendMode, ColorMode, Document, Knockout, LayerKind,
};

use super::super::qobject::PictureView;

pub(in crate::cxxqt_object) const MAX_OPEN_SOURCES: usize = 32;

pub(in crate::cxxqt_object) struct OpenProcessorSource {
    pub name: String,
    pub document: Document,
    pub has_selection: bool,
    _reservation: Reservation<'static>,
}

pub(in crate::cxxqt_object) fn snapshot(
    view: &PictureView,
    name: String,
) -> Result<OpenProcessorSource, String> {
    let source = &view.rust().session;
    if source.compatibility.access.is_read_only() {
        return Err("Read-only documents are unavailable in Image Processor.".into());
    }
    let doc = source
        .doc
        .as_ref()
        .ok_or("The open document is no longer available.")?;
    let mut snapshot = snapshot_document(doc, name)?;
    snapshot.has_selection = source.selection.is_some();
    Ok(snapshot)
}

fn snapshot_document(doc: &Document, name: String) -> Result<OpenProcessorSource, String> {
    let pixels = u64::from(doc.width) * u64::from(doc.height);
    if pixels == 0 || pixels > 16_000_000 || doc.width > 8192 || doc.height > 8192 {
        return Err(
            "Open images are limited to 8192 pixels per side and 16 million pixels.".into(),
        );
    }
    if !matches!(
        doc.document_color_mode(),
        ColorMode::Rgb | ColorMode::Grayscale
    ) || !matches!(
        doc.document_bit_depth(),
        BitDepth::Eight | BitDepth::Sixteen
    ) || doc.layers.len() > 128
        || doc.channels.len() > 16
        || doc.image_resources.len() > 1024 * 1024
        || doc.guides.len() > 4096
        || doc.slices.len() > 4096
        || doc.annotations != Default::default()
        || !doc.saved_paths.is_empty()
        || !doc.work_path.is_empty()
        || doc.text_styles != Default::default()
        || doc.layers.iter().any(|layer| {
            let width = i64::from(layer.rect.right) - i64::from(layer.rect.left);
            let height = i64::from(layer.rect.bottom) - i64::from(layer.rect.top);
            layer.kind() != LayerKind::Pixel
                || layer.blend != BlendMode::Normal
                || layer.mask.is_some()
                || layer.vector_mask.is_some()
                || layer.blend_if.is_some()
                || layer.clipping
                || layer.knockout != Knockout::None
                || !layer.extra_blocks().is_empty()
                || !(0..=8192).contains(&width)
                || !(0..=8192).contains(&height)
        })
    {
        return Err("Open Files supports plain RGB or grayscale pixel documents within the processing limits.".into());
    }
    let clone_bytes = crate::history::tile_table_bytes(doc)
        .checked_add(8 * 1024 * 1024)
        .ok_or("Open document memory estimate overflow.")?;
    let reservation = memory::governor()
        .reserve(clone_bytes, "an Image Processor open document")
        .map_err(|error| error.to_string())?;
    Ok(OpenProcessorSource {
        name,
        document: doc.clone(),
        has_selection: false,
        _reservation: reservation,
    })
}

#[cfg(test)]
mod tests {
    use super::*;
    use pictura_core::{Layer, LayerContent};

    #[test]
    fn open_snapshot_owns_current_pixels_and_keeps_source_unchanged() {
        let rgba = [17, 91, 126, 255];
        let doc = Document::from_rgba("Edited", 1, 1, &rgba);
        let source = snapshot_document(&doc, "edited".into()).unwrap();
        assert_eq!(source.name, "edited");
        assert_eq!(source.document, doc);
        let mut edited_after_snapshot = doc.clone();
        edited_after_snapshot.width = 3;
        assert_eq!(source.document.width, 1);
    }

    #[test]
    fn open_snapshot_writes_originally_unsaved_edited_pixels() {
        use pictura_script::image_processor::model::ImageProcessorSettings;
        use std::sync::atomic::AtomicBool;

        let dir = std::env::temp_dir().join(format!(
            "pictura-processor-open-{:016x}",
            u64::from_le_bytes(pictura_codec::os_random())
        ));
        std::fs::create_dir(&dir).unwrap();
        let pixels = [255, 0, 0, 255, 0, 255, 0, 255];
        let doc = Document::from_rgba("Edited", 2, 1, &pixels);
        let source = snapshot_document(&doc, "edited.jpg".into()).unwrap();
        let mut settings = ImageProcessorSettings::default();
        settings.psd.enabled = true;
        let result = super::super::image_processor_job::run_open_sources(
            vec![source],
            &dir,
            &settings,
            &AtomicBool::new(false),
            None,
        )
        .unwrap();
        assert_eq!(result.outputs, [dir.join("PSD/edited.psd")]);
        let written = std::fs::read(&result.outputs[0]).unwrap();
        let reopened = pictura_codec::read_psd(&written).unwrap();
        use crate::cxxqt_object::image_view::current_buffer;
        use pictura_render::planar::buffer_to_rgba_bytes;
        assert_eq!(
            buffer_to_rgba_bytes(&current_buffer(&reopened, false)),
            pixels
        );
        assert_eq!(buffer_to_rgba_bytes(&current_buffer(&doc, false)), pixels);
        std::fs::remove_dir_all(dir).unwrap();
    }

    #[test]
    fn scratch_action_failure_names_document_and_publishes_nothing() {
        use pictura_script::{image_processor::model::ImageProcessorSettings, ActionLibrary};
        use std::sync::atomic::AtomicBool;

        let dir = std::env::temp_dir().join(format!(
            "pictura-processor-action-error-{:016x}",
            u64::from_le_bytes(pictura_codec::os_random())
        ));
        std::fs::create_dir(&dir).unwrap();
        let pixels = [255, 0, 0, 255, 0, 255, 0, 255];
        let doc = Document::from_rgba("Edited", 2, 1, &pixels);
        let source = snapshot_document(&doc, "edited.jpg".into()).unwrap();
        let mut settings = ImageProcessorSettings::default();
        settings.psd.enabled = true;
        let result = super::super::image_processor_job::run_open_sources(
            vec![source],
            &dir,
            &settings,
            &AtomicBool::new(false),
            Some(&(ActionLibrary::empty(), 0)),
        );
        let failure = match result {
            Err(failure) => failure,
            Ok(_) => panic!("missing scratch action should fail"),
        };
        assert!(failure.report.outputs.is_empty());
        assert_eq!(failure.report.warnings.len(), 1);
        assert!(failure.report.warnings[0].contains("edited.jpg"));
        assert_eq!(std::fs::read_dir(&dir).unwrap().count(), 0);
        std::fs::remove_dir_all(dir).unwrap();
    }

    #[test]
    fn open_snapshot_refuses_complex_or_oversized_sources() {
        let mut doc = Document::new(1, 1, ColorMode::Rgb, BitDepth::Eight);
        doc.layers.push(Layer::new(LayerContent::Pixel)).unwrap();
        doc.layers[0].blend = BlendMode::Multiply;
        assert!(snapshot_document(&doc, "blended".into()).is_err());
        doc.width = 8193;
        assert!(snapshot_document(&doc, "oversized".into()).is_err());
    }
}
