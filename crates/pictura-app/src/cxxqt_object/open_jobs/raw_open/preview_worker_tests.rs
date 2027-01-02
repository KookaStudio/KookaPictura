use super::*;
use pictura_core::job::JobProgress;

fn layer() -> RawPreviewDetail {
    let doc = Document::from_rgba(
        "chart",
        3,
        1,
        &[0, 0, 0, 255, 255, 255, 255, 255, 64, 128, 192, 255],
    );
    RawPreviewDetail::new(Some(Source::Layer(Arc::new(doc), "0".into())))
}

fn wait(detail: &mut RawPreviewDetail, generation: u64) {
    while raw_preview_ready(detail, generation) == 0 {
        if let Some(active) = &detail.job {
            while !active.handle.is_finished() {
                std::thread::yield_now();
            }
        }
    }
    assert_eq!(raw_preview_ready(detail, generation), 1);
}

#[test]
fn raw_preview_worker_pixels_and_histogram() {
    let mut detail = layer();
    raw_preview_submit(&mut detail, &QString::default(), 1, 512, 0, 3);
    wait(&mut detail, 1);
    let frame = detail.prepared.as_ref().unwrap();
    assert_eq!(
        frame.rgba,
        [0, 0, 0, 255, 255, 255, 255, 255, 64, 128, 192, 255]
    );
    assert_eq!(
        frame.display.as_deref(),
        Some(&[0, 0, 255, 255, 255, 0, 0, 255, 64, 128, 192, 255][..])
    );
    for (plane, mid) in raw_preview_histogram(&detail)
        .as_chunks::<256>()
        .0
        .iter()
        .zip([64, 128, 192, 116])
    {
        assert_eq!(plane[0], 1);
        assert_eq!(plane[255], 1);
        assert_eq!(plane[mid], 1);
        assert_eq!(plane.iter().sum::<u32>(), 3);
    }
    assert_eq!(raw_preview_histogram(&detail).len(), 1024);
    let dir = super::super::tests::temp_dir();
    let path = dir.join("coarse.dng");
    std::fs::write(&path, super::super::tests::fixture_dng(16, 12, true, None)).unwrap();
    let pending = super::super::tests::pending_with(
        &path,
        &super::super::tests::stores(&dir, super::super::store::StoreKind::Database),
    );
    let expected = imp::preview_rgba(&pending, &pending.seed, 8).unwrap();
    let mut raw = RawPreviewDetail::new(Some(Source::camera(&pending)));
    let text = QString::from(pictura_codec::pictura_raw_to_text(&pending.seed));
    raw_preview_submit(&mut raw, &text, 2, 8, 0, 8);
    wait(&mut raw, 2);
    assert_eq!(raw_preview_size(&raw), [16, 12]);
    let frame = raw.prepared.as_ref().unwrap();
    assert_eq!(frame.rgba, expected.0);
    assert_eq!(frame.display.as_ref().unwrap().len(), frame.rgba.len());
}

#[test]
fn raw_preview_coalesces_cancelled_requests() {
    let mut detail = layer();
    let token = JobProgress::new();
    let (release, blocked) = std::sync::mpsc::channel();
    detail.job = Some(Active {
        request: Request {
            generation: 1,
            level: 0,
        },
        token: token.clone(),
        handle: std::thread::spawn(move || {
            blocked.recv().ok()?;
            None
        }),
    });
    let text = QString::default();
    raw_preview_submit(&mut detail, &text, 2, 32, 0, 0);
    raw_preview_submit(&mut detail, &text, 3, 32, 0, 0);
    assert!(token.cancelled());
    assert_eq!(detail.queued.as_ref().unwrap().request.generation, 3);
    assert_eq!(raw_preview_ready(&mut detail, 3), 0);
    release.send(()).unwrap();
    wait(&mut detail, 3);
    assert_eq!(raw_preview_ready(&mut detail, 2), -1);
    assert_eq!(raw_preview_ready(&mut detail, 3), 1);
    raw_preview_submit(&mut detail, &text, 4, 0, 0, 0);
    let token = detail.job.as_ref().unwrap().token.clone();
    drop(detail);
    assert!(token.cancelled());
}
