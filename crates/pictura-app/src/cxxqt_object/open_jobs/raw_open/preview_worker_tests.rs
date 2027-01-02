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

fn tile_sources() -> Vec<Source> {
    let dir = super::super::tests::temp_dir();
    let path = dir.join("tiles.dng");
    std::fs::write(&path, super::super::tests::fixture_dng(130, 98, true, None)).unwrap();
    let mut pending = super::super::tests::pending_with(
        &path,
        &super::super::tests::stores(&dir, super::super::store::StoreKind::Database),
    );
    let raw = Arc::make_mut(&mut pending.source);
    raw.look.crop = pictura_codec::DngCrop {
        x: 2.0,
        y: 4.0,
        width: 125.0,
        height: 91.0,
    };
    raw.look.orientation = 6;
    let camera = Source::camera(&pending);
    let rgb: Vec<_> = (0..131 * 99)
        .flat_map(|i| [(i * 47) as u8, (i * 13) as u8, (i * 19) as u8, 255])
        .collect();
    let doc = Document::from_rgba("chart", 131, 99, &rgb);
    let mut bytes = Vec::new();
    let packed: Vec<u8> = rgb
        .as_chunks::<4>()
        .0
        .iter()
        .flat_map(|p| [p[0], p[1], p[2]])
        .collect();
    pictura_codec::write_jpeg_rgb(&mut bytes, &packed, 131, 99, 95).unwrap();
    let path = super::super::tests::write(&dir, "tiles.jpg", &bytes);
    let jpeg = super::super::tests::pending_with(
        &path,
        &super::super::tests::stores(&dir, super::super::store::StoreKind::Database),
    );
    let mut smart = doc.clone();
    assert!(pictura_render::convert_to_smart_object(&mut smart, "0"));
    vec![
        camera,
        Source::camera(&jpeg),
        Source::Layer(Arc::new(doc), "0".into()),
        Source::Layer(Arc::new(smart), "0".into()),
    ]
}

#[test]
fn raw_preview_tiles_match_whole_level() {
    for source in tile_sources() {
        for level in [0, 1] {
            for blur in [false, true] {
                let mut settings = PicturaRawSettings::default();
                settings.basic.exposure = Some(0.25);
                settings.tools.rotation = Some(1);
                settings.tools.flip_x = true;
                settings.tools.crop = Some(pictura_core::RawCrop {
                    x: 0.1,
                    y: 0.05,
                    width: 0.85,
                    height: 0.9,
                    angle_deg: 0.0,
                });
                if blur {
                    settings.basic.clarity = Some(40.0);
                    settings.detail.sharpen_amount = Some(25);
                    settings.detail.sharpen_radius = Some(1.5);
                }
                let flags = if blur { 0 } else { 8 };
                let full = source
                    .render(&settings, 0, level)
                    .unwrap()
                    .finish(false, flags)
                    .unwrap();
                let layout = source.tile_layout(&settings, level).unwrap();
                assert_eq!(layout.size, [full.width, full.height]);
                for y in (0..full.height).step_by(43) {
                    for x in (0..full.width).step_by(47) {
                        let rect = PsdRect {
                            left: x as i32,
                            top: y as i32,
                            right: x as i32 + 47,
                            bottom: y as i32 + 43,
                        };
                        let tile = source.render_tile(&settings, level, rect, flags).unwrap();
                        let (expected, w, h) = full.crop(rect, false).unwrap();
                        assert_eq!(tile.size, [w, h]);
                        if blur {
                            // A rolling f32 sum starts at a different position in each halo.
                            assert!(expected
                                .iter()
                                .zip(&tile.rgba)
                                .all(|(a, b)| a.abs_diff(*b) <= 1));
                        } else {
                            assert_eq!(tile.rgba, expected);
                            assert_eq!(tile.bytes(true), full.crop(rect, true).unwrap().0);
                        }
                    }
                }
            }
        }
    }
}

#[test]
fn raw_preview_tiles_bound_work() {
    let mut settings = PicturaRawSettings::default();
    settings.detail.sharpen_amount = Some(80);
    settings.detail.sharpen_radius = Some(2.0);
    for source in tile_sources() {
        let layout = source.tile_layout(&settings, 0).unwrap();
        let tile = PsdRect {
            left: 32,
            top: 32,
            right: 48,
            bottom: 48,
        };
        let work = layout.work(tile, 0).unwrap();
        assert_eq!((work.width(), work.height()), (20, 20));
        let mut detail = RawPreviewDetail::new(Some(source));
        let text = QString::from(pictura_codec::pictura_raw_to_text(&settings));
        raw_preview_tile_submit(&mut detail, &text, 1, 0, 32, 32, 16, 16, 0);
        wait(&mut detail, 1);
        assert_eq!(raw_preview_size(&detail), [16, 16]);
        assert_eq!(detail.prepared.as_ref().unwrap().rgba.len(), 16 * 16 * 4);
        assert_eq!(detail.prepared.as_ref().unwrap().developed_pixels, 20 * 20);
        assert!(raw_preview_histogram(&detail).is_empty());
    }
}

#[test]
fn raw_preview_tile_fallback() {
    let mut detail = layer();
    let mut settings = PicturaRawSettings::default();
    settings.lens.distortion = Some(50);
    let text = QString::from(pictura_codec::pictura_raw_to_text(&settings));
    assert_eq!(raw_preview_tile_size(&detail, &text, 0), [3, 1, 0]);
    raw_preview_submit(&mut detail, &text, 1, 0, 0, 0);
    wait(&mut detail, 1);
    assert_eq!(raw_preview_size(&detail), [3, 1]);
}
