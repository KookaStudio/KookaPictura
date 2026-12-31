use super::*;

/// Import the SVG at `path` as an untitled document, with a warning for each
/// kind of content left out. The error is the reason shown to the user.
fn decode_svg(
    path: &str,
    gpu: bool,
    progress: &dyn Fn(u8, &str),
) -> Result<(OpenedDocument, Vec<String>), String> {
    use super::super::super::helpers::safe_io;

    progress(5, "Reading file");
    let bytes = safe_io::read_capped(path, safe_io::import_file_limit())
        .ok_or("the file could not be read")?;
    progress(25, "Decoding");
    let budget = pictura_codec::ImageBudget::default();
    let imported = pictura_render::import_svg(&bytes, budget)?;
    let mut doc = imported.document;
    progress(70, "Compositing");
    store_opened_composite(&mut doc, gpu);
    progress(90, "Preparing layers");
    let target = LayerTarget::for_opened(&doc, None);
    let history = history_for(&mut doc, &target, "Open");
    let opened = OpenedDocument {
        preview: None,
        doc,
        history,
        target,
        path: OpenedPath::Set(None),
        source_format: "psd".to_string(),
        pdf_password: None,
        compatibility: NativeCompatibility::default(),
        exr_source: None,
    };
    Ok((opened, imported.warnings))
}

pub fn open_svg_start(mut view: Pin<&mut PictureView>, path: &QString) {
    let path = path.to_string();
    let gpu = view.rust().gpu_compute;
    start(&mut view, move |progress| {
        // The parser and renderer are third-party; a panic must still end the
        // open.
        let result =
            std::panic::catch_unwind(AssertUnwindSafe(|| decode_svg(&path, gpu, progress)))
                .unwrap_or_else(|_| Err("the operation stopped unexpectedly".into()));
        match result {
            Ok((opened, warnings)) => (Some(opened), "ok".to_string(), warnings),
            Err(reason) => (None, format!("error:{reason}"), Vec::new()),
        }
    });
}
