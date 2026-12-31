//! Smart-object conversion bridge command.
//!
//! `Convert to Smart Object` authors an embedded source from the layer's raster
//! and attaches it while keeping the raster proxy, so the composite is
//! unchanged. Each successful command records exactly one undo state; a refusal
//! records nothing.

use super::helpers::{decode_import, safe_io};
use super::impl_core::save_jobs::ffi::SmartObjectEditorRevision;
use super::impl_core::Outcome;
use super::open_jobs::{convert_placed_rgba, placed_in_document_space};
use super::qobject;
use super::PictureViewRust;
use crate::cxxqt_object::edit::{structural, structural_after, Edit};
use core::pin::Pin;
use cxx_qt::CxxQtType;
use cxx_qt_lib::QString;
use pictura_codec::Policy;
use pictura_core::{Document, SmartObjectKind};

impl qobject::PictureView {
    /// Whether `path` resolves to a convertible raster pixel layer. Read-only.
    pub fn layer_can_convert_to_smart_object(&self, path: &QString) -> bool {
        self.rust()
            .session
            .doc
            .as_ref()
            .is_some_and(|doc| pictura_render::can_convert_to_smart_object(doc, &path.to_string()))
    }

    /// `Convert to Smart Object`: author an embedded source from `path`'s raster
    /// and attach it, keeping the raster proxy. Records one "Convert to Smart
    /// Object" state on success; false (no state) for an ineligible target.
    pub fn convert_to_smart_object(mut self: Pin<&mut Self>, path: &QString) -> bool {
        let path = path.to_string();
        let mut changed = false;
        self.as_mut().edit("Convert to Smart Object", |rust| {
            let before = rust
                .session
                .doc
                .as_ref()
                .and_then(|doc| pictura_render::damage::influence(doc, &path));
            let Some(doc) = rust.session.doc.as_mut() else {
                return Edit::None;
            };
            changed = pictura_render::convert_to_smart_object(doc, &path);
            if changed {
                let after = rust
                    .session
                    .doc
                    .as_ref()
                    .and_then(|doc| pictura_render::damage::influence(doc, &path));
                structural(before, after)
            } else {
                Edit::None
            }
        });
        changed
    }

    /// `File > Place…`: read `file_path`, decode it as a PSD/PSB source, append
    /// it as a topmost channel-less embedded smart-object layer, and fit an
    /// oversized source to the canvas. Records one "Place" state on success;
    /// empty (no state) when the file is missing, unreadable, or not a PSD/PSB
    /// document.
    pub fn place_smart_object(self: Pin<&mut Self>, file_path: &QString) -> QString {
        self.place_now(file_path, true)
    }

    /// `File > Place…` for a raster image: read `file_path`, decode it, colour
    /// convert it to the working space, embed it as a channel-less smart object
    /// (no raster proxy), fit an oversized source to the canvas, recomposite,
    /// and record one "Place" state. Returns the new layer's path, or an empty
    /// string recording nothing on any refusal (no document, missing/unreadable
    /// file, unsupported format, over budget, or a non-8-bit document).
    pub fn place_image(self: Pin<&mut Self>, file_path: &QString) -> QString {
        self.place_now(file_path, false)
    }

    fn place_now(mut self: Pin<&mut Self>, file_path: &QString, native: bool) -> QString {
        let policy = self.as_mut().take_place_policy(native);
        let file = file_path.to_string();
        let mut created = String::new();
        self.as_mut().edit("Place", |rust| {
            let Some(doc) = rust.session.doc.as_mut() else {
                return Edit::None;
            };
            let Some(path) = place_file(doc, &file, native, PlaceOptions::default(), policy) else {
                return Edit::None;
            };
            created = path;
            land_place(rust, &created)
        });
        QString::from(created.as_str())
    }

    /// The colour policy a raster Place converts with: the one-shot override
    /// the profile prompt set, else the view's policy. A native place leaves
    /// the override for the next raster.
    fn take_place_policy(mut self: Pin<&mut Self>, native: bool) -> Policy {
        let mut rust = self.as_mut().rust_mut();
        if native {
            return rust.colors.color_policy();
        }
        rust.colors
            .take_override()
            .unwrap_or(rust.colors.color_policy())
    }

    /// Whether `path` resolves to a replaceable smart-object layer. Read-only.
    pub fn layer_can_replace_smart_object_contents(&self, path: &QString) -> bool {
        self.rust().session.doc.as_ref().is_some_and(|doc| {
            pictura_render::can_replace_smart_object_contents(doc, &path.to_string())
        })
    }

    /// `Replace Contents…`: read `file_path`, swap the embedded source of the
    /// smart object at `path`, and keep the layer's transform. Records one
    /// "Replace Contents" state on success; false (no state) when the file is
    /// unreadable, not a PSD/PSB document, or the target is ineligible.
    pub fn replace_smart_object_contents(
        mut self: Pin<&mut Self>,
        path: &QString,
        file_path: &QString,
    ) -> bool {
        self.as_mut()
            .apply_smart_object_source(path, file_path, "Replace Contents")
    }

    /// `Edit Contents`: apply the edited `file_path` as the embedded source of
    /// the smart object at `path`. Shares `replace_smart_object_contents`'s
    /// engine path; records one "Edit Contents" state on success, false (no
    /// state) on the same refusals.
    pub fn commit_smart_object_edit(
        mut self: Pin<&mut Self>,
        path: &QString,
        file_path: &QString,
    ) -> bool {
        self.as_mut()
            .apply_smart_object_source(path, file_path, "Edit Contents")
    }

    /// Whether Edit Contents can open an embedded or supported local linked source.
    /// The linked check reads only the document record.
    pub fn layer_can_edit_smart_object_contents(&self, path: &QString) -> bool {
        !self.rust().session.read_only()
            && (!super::pdf_export::import::linked_source_editor_path(self, path).is_empty()
                || self.rust().session.doc.as_ref().is_some_and(|doc| {
                    pictura_render::can_edit_smart_object_contents(doc, &path.to_string())
                }))
    }

    /// Shared body of Replace Contents and Edit Contents: read `file_path`,
    /// swap the embedded source at `path` with its bytes, and record `label` on
    /// success. A read/parse/eligibility failure returns false and records
    /// nothing.
    fn apply_smart_object_source(
        mut self: Pin<&mut Self>,
        path: &QString,
        file_path: &QString,
        label: &str,
    ) -> bool {
        let file = file_path.to_string();
        let path = path.to_string();
        let name = std::path::Path::new(&file)
            .file_stem()
            .map(|stem| stem.to_string_lossy().into_owned())
            .unwrap_or_default();
        let bytes = std::fs::read(&file).ok();
        let mut changed = false;
        self.as_mut().edit(label, |rust| {
            let before = rust
                .session
                .doc
                .as_ref()
                .and_then(|doc| pictura_render::damage::influence(doc, &path));
            let (Some(bytes), Some(doc)) = (bytes.as_deref(), rust.session.doc.as_mut()) else {
                return Edit::None;
            };
            changed = pictura_render::replace_smart_object_contents(doc, &path, &name, bytes);
            if changed {
                let after = rust
                    .session
                    .doc
                    .as_ref()
                    .and_then(|doc| pictura_render::damage::influence(doc, &path));
                structural(before, after)
            } else {
                Edit::None
            }
        });
        changed
    }

    /// Whether `path` resolves to a rasterizable smart-object layer. Read-only.
    pub fn layer_can_rasterize_smart_object(&self, path: &QString) -> bool {
        self.rust()
            .session
            .doc
            .as_ref()
            .is_some_and(|doc| pictura_render::can_rasterize_smart_object(doc, &path.to_string()))
    }

    /// `Rasterize Smart Object`: consume the object at `path`, keeping its raster
    /// proxy (or materializing the embedded source), and drop the preserved
    /// blocks. Records one "Rasterize Smart Object" state on success; false (no
    /// state) for an ineligible target.
    pub fn rasterize_smart_object(mut self: Pin<&mut Self>, path: &QString) -> bool {
        let path = path.to_string();
        let mut changed = false;
        self.as_mut().edit("Rasterize Smart Object", |rust| {
            let before = rust
                .session
                .doc
                .as_ref()
                .and_then(|doc| pictura_render::damage::influence(doc, &path));
            let Some(doc) = rust.session.doc.as_mut() else {
                return Edit::None;
            };
            changed = pictura_render::rasterize_smart_object(doc, &path);
            if changed {
                let after = rust
                    .session
                    .doc
                    .as_ref()
                    .and_then(|doc| pictura_render::damage::influence(doc, &path));
                structural(before, after)
            } else {
                Edit::None
            }
        });
        changed
    }

    /// Self-test probe: `<kind>:<payload-len>` for `path`'s smart object, or
    /// empty when the layer has none. Read-only.
    pub fn layer_smart_object_state(&self, path: &QString) -> QString {
        let state = self
            .rust()
            .session
            .doc
            .as_ref()
            .and_then(|doc| pictura_render::resolve_path(doc, &path.to_string()))
            .and_then(|layer| layer.smart_object())
            .map(|so| {
                let kind = match so.kind {
                    SmartObjectKind::Embedded => "embedded",
                    SmartObjectKind::External => "external",
                    SmartObjectKind::Alias => "alias",
                    SmartObjectKind::Unresolved => "unresolved",
                };
                format!("{kind}:{}", so.payload().map_or(0, <[u8]>::len))
            })
            .unwrap_or_default();
        QString::from(state.as_str())
    }

    /// Whether `path` resolves to a layer carrying a non-empty embedded payload.
    /// Read-only.
    pub fn layer_can_export_smart_object_contents(&self, path: &QString) -> bool {
        self.rust().session.doc.as_ref().is_some_and(|doc| {
            pictura_render::smart_object_source_bytes(doc, &path.to_string()).is_some()
        })
    }

    /// `Export Contents…`: write the embedded source of the smart object at
    /// `path` to `dest` byte-for-byte. Read-only: records no history state,
    /// clears no link sets, and does not recomposite. Returns true only when the
    /// write succeeds.
    pub fn export_smart_object_contents(&self, path: &QString, dest: &QString) -> bool {
        let Some(bytes) = self
            .rust()
            .session
            .doc
            .as_ref()
            .and_then(|doc| pictura_render::smart_object_source_bytes(doc, &path.to_string()))
        else {
            return false;
        };
        write_source_to_path(&dest.to_string(), &bytes)
    }
}

/// Write `bytes` to `dest` byte-for-byte, returning true only when the write
/// succeeds.
pub(crate) fn write_source_to_path(dest: &str, bytes: &[u8]) -> bool {
    super::helpers::safe_io::write_atomically(dest, bytes, false).is_ok()
}

pub(in crate::cxxqt_object) fn write_embedded_editor_psb(
    view: &qobject::PictureView,
    path: &QString,
    file: &QString,
) -> bool {
    let rust = view.rust();
    let Some(doc) = rust.session.doc.as_ref() else {
        return false;
    };
    let path = path.to_string();
    let Some(layer) = pictura_render::resolve_path(doc, &path) else {
        return false;
    };
    let Some(bytes) = layer.smart_object().and_then(|object| object.payload()) else {
        return false;
    };
    let file = file.to_string();
    if bytes.starts_with(b"8BPS\0\x02") {
        return write_source_to_path(&file, bytes);
    }
    let Ok(source) = pictura_codec::read_psd(bytes) else {
        return false;
    };
    // The writer uses the source container to translate preserved PSD tag
    // framing while streaming a version-2 PSB to the temporary file.
    safe_io::write_atomically_with(&file, false, |out| {
        pictura_codec::write_psd_to(out, &source, true, None).map_err(std::io::Error::other)
    })
    .is_ok()
}

fn embedded_identity(doc: &Document, path: &str) -> Option<u64> {
    pictura_render::can_replace_smart_object_contents(doc, path)
        .then(|| pictura_render::resolve_path(doc, path).map(|layer| layer.content_identity()))
        .flatten()
}

pub(in crate::cxxqt_object) fn embedded_source_identity(
    view: &qobject::PictureView,
    path: &QString,
) -> u64 {
    let rust = view.rust();
    if rust.session.read_only() {
        return 0;
    }
    rust.session
        .doc
        .as_ref()
        .and_then(|doc| embedded_identity(doc, &path.to_string()))
        .unwrap_or_default()
}

pub(in crate::cxxqt_object) fn start_embedded_source_update(
    view: Pin<&mut qobject::PictureView>,
    path: &QString,
    file: &QString,
    expected: u64,
) -> bool {
    if expected == 0 || embedded_source_identity(view.as_ref().get_ref(), path) != expected {
        return false;
    }
    let path = path.to_string();
    let file = file.to_string();
    view.start_job(
        "Edit Contents",
        move |doc| {
            if embedded_identity(doc, &path)? != expected {
                return None;
            }
            let before = pictura_render::damage::influence(doc, &path);
            let name = std::path::Path::new(&file).file_name()?.to_str()?;
            let bytes = std::fs::read(&file).ok()?;
            if !pictura_render::apply_embedded_editor_source(doc, &path, name, bytes) {
                return None;
            }
            Some(Outcome {
                rect: pictura_render::damage::union(
                    before,
                    pictura_render::damage::influence(doc, &path),
                ),
                count: 1,
                ..Default::default()
            })
        },
        |_, outcome| Edit::Structural {
            damage: outcome.rect.map(|rect| vec![rect]),
        },
    )
}

pub(in crate::cxxqt_object) fn smart_object_editor_revision(
    view: &qobject::PictureView,
) -> SmartObjectEditorRevision {
    let rust = view.rust();
    let session = &rust.session;
    SmartObjectEditorRevision {
        generation: session.document_generation,
        content: session.content_revision,
        metadata: session.persisted_metadata_revision,
        print: session.print_revision,
        history: session.history.current_id().unwrap_or_default(),
    }
}

pub(in crate::cxxqt_object) fn acknowledge_smart_object_editor_save(
    view: Pin<&mut qobject::PictureView>,
    expected: &SmartObjectEditorRevision,
) -> bool {
    if smart_object_editor_revision(view.as_ref().get_ref()) != *expected {
        return false;
    }
    let mut rust = view.rust_mut();
    rust.session.saved_print_revision = rust.session.print_revision;
    rust.session.save_publication_uncertain = false;
    rust.session.mark_saved();
    true
}

pub(in crate::cxxqt_object) fn detach_smart_object_editor(view: Pin<&mut qobject::PictureView>) {
    view.rust_mut().path = None;
}

/// The General pane's placement choices.
#[derive(Clone, Copy)]
struct PlaceOptions {
    /// Scale a source larger than the canvas to fit it.
    fit: bool,
    /// Keep a raster source as a smart object instead of a pixel layer.
    smart_raster: bool,
}

impl Default for PlaceOptions {
    fn default() -> Self {
        Self {
            fit: true,
            smart_raster: true,
        }
    }
}

/// Place `file` into `doc` as a topmost layer, returning its path: a native
/// PSD/PSB embeds its bytes, any other image is decoded, converted with
/// `policy`, and embedded without a raster proxy, or rasterized when `options`
/// asks for a pixel layer. Touches only `doc`, so it runs on a document job's
/// snapshot.
fn place_file(
    doc: &mut Document,
    file: &str,
    native: bool,
    options: PlaceOptions,
    policy: Policy,
) -> Option<String> {
    let name = std::path::Path::new(file)
        .file_stem()
        .map(|stem| stem.to_string_lossy().into_owned())
        .unwrap_or_default();
    let path = if native {
        let bytes = std::fs::read(file).ok()?;
        pictura_render::place_smart_object(doc, &name, &bytes)?
    } else {
        let bytes = safe_io::read_capped(file, safe_io::import_file_limit())?;
        let (rgba, width, height) = decode_import(&bytes)?;
        let rgba = convert_placed_rgba(&bytes, rgba, width, height, policy);
        let rgba = placed_in_document_space(doc, rgba, width, height);
        pictura_render::record_placed_cmyk(doc, &rgba);
        let payload = pictura_render::raster_smart_object_payload(
            doc.mode, doc.depth, &name, width, height, &rgba,
        )?;
        pictura_render::place_embedded_raster(doc, &name, width, height, payload)?
    };
    if options.fit {
        pictura_render::fit_smart_object_to_canvas(doc, &path);
    }
    center_on_canvas(doc, &path);
    if !native && !options.smart_raster && !pictura_render::rasterize_smart_object(doc, &path) {
        return None;
    }
    Some(path)
}

fn center_on_canvas(doc: &mut Document, path: &str) {
    let (canvas_w, canvas_h) = (doc.width as i32, doc.height as i32);
    let Some(layer) = pictura_render::resolve_path_mut(doc, path) else {
        return;
    };
    let (width, height) = (layer.rect.width(), layer.rect.height());
    layer.rect.left = (canvas_w - width) / 2;
    layer.rect.top = (canvas_h - height) / 2;
    layer.rect.right = layer.rect.left + width;
    layer.rect.bottom = layer.rect.top + height;
}

/// Select a landed placement and damage what it covers.
fn land_place(rust: &mut PictureViewRust, path: &str) -> Edit {
    rust.select_only_layer(path);
    let after = rust
        .session
        .doc
        .as_ref()
        .and_then(|doc| pictura_render::damage::influence(doc, path));
    structural_after(after.map(|rect| vec![rect]))
}

/// Start one File > Place item as a document job: the read, decode, colour
/// conversion and embedding run on a worker and land as one "Place" state,
/// with the new layer's path in `document_op_result`. `native` sends a PSD/PSB
/// through the native path; `fit` scales an oversized source to the canvas, and
/// `smart_raster` keeps a raster source as a smart object. False (nothing
/// started) on a read-only view, a pending job, or an active transform.
pub(in crate::cxxqt_object) fn start_place_job(
    mut view: Pin<&mut qobject::PictureView>,
    file_path: &QString,
    native: bool,
    fit: bool,
    smart_raster: bool,
) -> bool {
    if view.rust().session.read_only() {
        return false;
    }
    let policy = view.as_mut().take_place_policy(native);
    let file = file_path.to_string();
    let options = PlaceOptions { fit, smart_raster };
    view.start_job(
        "Place",
        move |doc| {
            place_file(doc, &file, native, options, policy).map(|path| Outcome {
                path,
                ..Outcome::default()
            })
        },
        |rust, outcome| land_place(rust, &outcome.path),
    )
}

#[cfg(test)]
mod tests {
    use super::{place_file, write_source_to_path, PlaceOptions};
    use pictura_codec::{Policy, Profile};
    use pictura_core::{ColorMode, Document, PsdRect};

    /// A white 2×2 document converted to CMYK with the coated profile.
    fn coated_cmyk_doc() -> Document {
        let white = [[255, 255, 255, 255]; 4].concat();
        let mut doc = Document::from_rgba("Layer 1", 2, 2, &white);
        pictura_render::convert_mode_with_profiles(
            &mut doc,
            ColorMode::Cmyk,
            Some(&Profile::coated_cmyk()),
            None,
            Default::default(),
        )
        .expect("converts");
        doc
    }

    /// Pure red as the coated profile shows it, without dither.
    fn coated_red() -> [u8; 3] {
        let mut doc = Document::from_rgba("red", 1, 1, &[255, 0, 0, 255]);
        pictura_render::convert_mode_with_profiles(
            &mut doc,
            ColorMode::Cmyk,
            Some(&Profile::coated_cmyk()),
            None,
            pictura_codec::ConversionOptions {
                dither: false,
                ..Default::default()
            },
        )
        .expect("converts");
        first_rgb(&doc)
    }

    fn first_rgb(doc: &Document) -> [u8; 3] {
        let shown = pictura_render::composite_rgba(doc);
        let n = shown.width as usize * shown.height as usize;
        [shown.data[0], shown.data[n], shown.data[2 * n]]
    }

    /// Place `bytes` written to a temporary `.ext` file into `doc`.
    fn place_bytes(doc: &mut Document, bytes: &[u8], ext: &str, native: bool) -> String {
        place_bytes_with(doc, bytes, ext, native, PlaceOptions::default())
    }

    fn place_bytes_with(
        doc: &mut Document,
        bytes: &[u8],
        ext: &str,
        native: bool,
        options: PlaceOptions,
    ) -> String {
        let file = std::env::temp_dir().join(format!(
            "kooka-pictura-place-{}-{:?}.{ext}",
            std::process::id(),
            std::thread::current().id()
        ));
        std::fs::write(&file, bytes).expect("writes");
        let path = place_file(doc, &file.to_string_lossy(), native, options, Policy::Off);
        std::fs::remove_file(&file).expect("cleanup");
        path.expect("places")
    }

    // [pcg_cmyk_mapped]
    #[test]
    fn place_file_maps_a_raster_through_the_cmyk_profile() {
        let mut doc = coated_cmyk_doc();
        let expected = coated_red();
        assert_ne!(expected, [255, 0, 0], "pure red is out of the coated gamut");
        let red = [255, 0, 0, 255].repeat(4);
        let png = pictura_codec::encode_png_rgba(&red, 2, 2).expect("encodes");
        place_bytes(&mut doc, &png, "png", false);
        assert_eq!(first_rgb(&doc), expected);
    }

    // [pcg_psd_mapped]
    #[test]
    fn place_file_maps_a_psd_through_the_cmyk_profile() {
        let mut doc = coated_cmyk_doc();
        let red = Document::from_rgba("red", 2, 2, &[255, 0, 0, 255].repeat(4));
        let psd = pictura_codec::write_psd(&red).expect("writes");
        let path = place_bytes(&mut doc, &psd, "psd", true);
        assert_eq!(first_rgb(&doc), coated_red());
        let payload = pictura_render::smart_object_source_bytes(&doc, &path).expect("payload");
        assert_eq!(payload, psd, "the embedded bytes are the file's");
    }

    fn exr(name: &str) -> Vec<u8> {
        std::fs::read(
            std::path::Path::new(env!("CARGO_MANIFEST_DIR"))
                .join("../pictura-codec/tests/fixtures/exr")
                .join(name),
        )
        .expect("OpenEXR fixture")
    }

    /// Placed in an empty copy of its own document, an image shows the values
    /// it was opened with, clipped at white. Four 8-bit levels cover rounding
    /// to sRGB, whose steps near white span two linear ones, and the dither.
    #[test]
    fn exr_places_at_its_own_brightness_in_a_linear_document() {
        for (name, colours) in [("rgb-half.exr", 3), ("gray-half.exr", 1)] {
            let bytes = exr(name);
            let budget = pictura_codec::ImageBudget::default();
            let mut doc = pictura_codec::decode_exr_document(&bytes, "host", budget)
                .unwrap()
                .doc;
            let all = PsdRect {
                top: 0,
                left: 0,
                bottom: doc.height as i32,
                right: doc.width as i32,
            };
            let before = pictura_render::hdr_scene_region(&doc, all, true).unwrap();
            for smart_raster in [true, false] {
                doc.layers = Default::default();
                place_bytes_with(
                    &mut doc,
                    &bytes,
                    "exr",
                    false,
                    PlaceOptions {
                        fit: true,
                        smart_raster,
                    },
                );
                let after = pictura_render::hdr_scene_region(&doc, all, false).unwrap();
                for (i, (got, want)) in after.iter().zip(&before).enumerate() {
                    for c in 0..colours {
                        let want = want[c].clamp(0.0, 1.0);
                        assert!(
                            (got[c] - want).abs() <= 4.0 / 255.0,
                            "{name} pixel {i}: {got:?} for {want}"
                        );
                    }
                }
            }
        }
    }

    // [pane_place_raster]
    #[test]
    fn a_raster_place_can_make_a_pixel_layer() {
        let options = PlaceOptions {
            fit: false,
            smart_raster: false,
        };
        let mut doc = Document::from_rgba("Layer 1", 2, 2, &[255; 16]);
        let red = [255, 0, 0, 255].repeat(12);
        let png = pictura_codec::encode_png_rgba(&red, 4, 3).expect("encodes");
        let path = place_bytes_with(&mut doc, &png, "png", false, options);
        let layer = pictura_render::resolve_path(&doc, &path).expect("placed");
        assert!(layer.smart_object().is_none());
        assert_eq!((layer.rect.width(), layer.rect.height()), (4, 3));
        assert_eq!((layer.rect.left, layer.rect.right), (-1, 3), "centred");
        assert_eq!(first_rgb(&doc), [255, 0, 0]);

        let mut wide = Document::from_rgba("Layer 1", 8, 9, &[255; 288]);
        for fit in [true, false] {
            let path = place_bytes_with(
                &mut wide,
                &png,
                "png",
                false,
                PlaceOptions { fit, ..options },
            );
            let rect = pictura_render::resolve_path(&wide, &path)
                .expect("placed")
                .rect;
            assert_eq!((rect.left, rect.top), (2, 3), "a smaller file is centred");
        }

        let source = Document::from_rgba("red", 4, 3, &red);
        let psd = pictura_codec::write_psd(&source).expect("writes");
        let path = place_bytes_with(&mut doc, &psd, "psd", true, options);
        let layer = pictura_render::resolve_path(&doc, &path).expect("placed");
        assert!(layer.smart_object().is_some());
        assert_eq!((layer.rect.width(), layer.rect.height()), (4, 3));
    }

    #[test]
    fn write_source_to_path_reports_success_and_failure() {
        let bytes = b"source-payload-bytes";
        let dest = std::env::temp_dir().join(format!(
            "kooka-pictura-write-source-{}.bin",
            std::process::id()
        ));
        let dest = dest.to_string_lossy().into_owned();
        assert!(write_source_to_path(&dest, bytes));
        assert_eq!(std::fs::read(&dest).expect("read back"), bytes);
        std::fs::remove_file(&dest).expect("cleanup");

        let bad = std::env::temp_dir()
            .join(format!(
                "kooka-pictura-missing-dir-{}/nested/out.bin",
                std::process::id()
            ))
            .to_string_lossy()
            .into_owned();
        assert!(!write_source_to_path(&bad, bytes));
        assert!(!std::path::Path::new(&bad).exists());
    }
}
