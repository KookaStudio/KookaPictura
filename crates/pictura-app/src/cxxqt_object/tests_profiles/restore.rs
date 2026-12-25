//! Whole-document restores on a 16507×16196 document: what the history walk and
//! the display cost for each kind of edit an undo can cross (#1098).

use super::super::document_session::DocumentSession;
use super::super::edit::Edit;
use super::super::helpers_composite::planes_of;
use super::{ms, pixel_layer, LayerTarget, PictureViewRust};
use crate::history::Restored;
use pictura_core::{BitDepth, Channel, ColorMode, Document, LayerMask, LayerStack, PsdRect};
use pictura_render::TileSource;
use std::time::{Duration, Instant};

const WIDTH: u32 = 16507;
const HEIGHT: u32 = 16196;

fn view() -> PictureViewRust {
    let mut doc = Document::new(WIDTH, HEIGHT, ColorMode::Rgb, BitDepth::Eight);
    doc.layers = LayerStack::from_layers(vec![
        pixel_layer("under", WIDTH, HEIGHT, (120, 170, 220)),
        pixel_layer("over", WIDTH, HEIGHT, (120, 170, 220)),
    ]);
    doc.channels.push(Channel {
        id: 0,
        data: vec![0u8; WIDTH as usize * HEIGHT as usize].into(),
    });
    let mut view = PictureViewRust {
        session: DocumentSession::with_document(doc),
        gpu_compute: false,
        ..Default::default()
    };
    view.composite_into_doc();
    view.reset_pyramid();
    view.apply_edit("Open", Edit::Record);
    view
}

/// The viewport the #1216 budget is set for.
const VIEWPORT: (u32, u32) = (1920, 1080);

/// Present the fit view of `source` as the canvas does after a restore: the
/// GUI thread's crop (stand-ins for what is missing), then the worker's build
/// of the exact visible tiles, timed apart.
fn present_fit(label: &str, view: &PictureViewRust, source: TileSource) {
    let t = Instant::now();
    let (level, fit) = view.fit_view(VIEWPORT.0, VIEWPORT.1);
    let (_, missing) = view.tile_crop(source, level, fit);
    ms(
        &format!("{label} visible presentation (GUI thread)"),
        t.elapsed(),
    );
    let t = Instant::now();
    let built = view.run_tile_job(&missing);
    ms(
        &format!("{label} visible tiles ({built} at level {level}, worker)"),
        t.elapsed(),
    );
}

/// Undo, then present it the way `show_restored` does, timing each half.
fn undo_and_show(label: &str, view: &mut PictureViewRust) {
    let session = &mut view.session;
    let doc = session.doc.as_mut().expect("document");
    let t = Instant::now();
    let restored = session
        .history
        .undo_live(doc, &mut session.selection, &mut LayerTarget::default())
        .expect("a state to undo");
    ms(&format!("{label} history ({restored:?})"), t.elapsed());
    let t = Instant::now();
    match restored {
        Restored::Region(rect) | Restored::Composite(rect) => {
            view.refresh_from_composite(rect);
        }
        Restored::Everywhere => view.reset_pyramid(),
    }
    ms(&format!("{label} display"), t.elapsed());
}

#[test]
#[ignore = "16507x16196 restore profile; run explicitly with --ignored --nocapture"]
fn structural_restore_profile() {
    let mut new_layer = view();
    let doc = new_layer.session.doc.as_mut().expect("document");
    assert!(pictura_render::add_layer(doc, -1, "Layer") >= 0);
    new_layer.apply_edit("New Layer", Edit::Inserted);
    undo_and_show("new layer", &mut new_layer);
    drop(new_layer);

    let mut reorder = view();
    let doc = reorder.session.doc.as_mut().expect("document");
    assert!(doc.layers.move_node(&[0], &[], 2).is_ok());
    let t = Instant::now();
    reorder.apply_edit("Reorder", Edit::Structural { damage: None });
    ms("identical reorder capture", t.elapsed());
    undo_and_show("identical reorder", &mut reorder);
    drop(reorder);

    let mut channel = view();
    let doc = channel.session.doc.as_mut().expect("document");
    doc.channels[0].data.as_mut_slice()[3] = 9;
    channel.apply_edit("Channel", Edit::Record);
    undo_and_show("channel", &mut channel);
    drop(channel);

    let mut solo = view();
    let doc = solo.session.doc.as_mut().expect("document");
    doc.layers[0].mask = Some(LayerMask {
        rect: PsdRect {
            top: 0,
            left: 0,
            bottom: 2048,
            right: 2048,
        },
        default_color: 255,
        data: Some(vec![128u8; 2048 * 2048].into()),
        ..LayerMask::default()
    });
    solo.layers.set_solo(Some("0".into()));
    solo.rebuild_mask_solo_source();
    let t = Instant::now();
    solo.reset_pyramid();
    ms("solo mask restore display (GUI thread)", t.elapsed());
    present_fit("solo mask", &solo, TileSource::Mask);
    drop(solo);

    let mut resize = view();
    let doc = resize.session.doc.as_mut().expect("document");
    pictura_render::resize_document(
        doc,
        WIDTH / 2,
        HEIGHT / 2,
        pictura_render::Resample::Nearest,
    )
    .expect("resize");
    resize.apply_edit("Image Size", Edit::Full);
    undo_and_show("resize", &mut resize);

    present_fit("full size", &resize, TileSource::Composite);

    let session = &mut resize.session;
    let doc = session.doc.as_mut().expect("document");
    let t = Instant::now();
    let restored = session
        .history
        .jump_live(1, doc, &mut session.selection, &mut LayerTarget::default())
        .expect("a state to jump to");
    ms(&format!("jump history ({restored:?})"), t.elapsed());
    let t = Instant::now();
    resize.reset_pyramid();
    ms("jump display", t.elapsed());

    let session = &mut resize.session;
    let doc = session.doc.as_mut().expect("document");
    session
        .history
        .jump_live(0, doc, &mut session.selection, &mut LayerTarget::default())
        .expect("a state to jump to");
    let t = Instant::now();
    resize.reset_pyramid();
    ms("deferred display", t.elapsed());
    present_fit("restored", &resize, TileSource::Composite);
}

/// A soloed mask's display plane on an 8000² document: the same fill on one
/// core and on every core. Small enough not to swap on a 7 GiB machine.
#[test]
#[ignore = "8000x8000 solo mask profile; run explicitly with --ignored --nocapture"]
fn solo_mask_profile() {
    const SIDE: u32 = 8000;
    let mut doc = Document::new(SIDE, SIDE, ColorMode::Rgb, BitDepth::Eight);
    doc.layers = LayerStack::from_layers(vec![pixel_layer("under", SIDE, SIDE, (120, 170, 220))]);
    doc.layers[0].mask = Some(LayerMask {
        rect: PsdRect {
            top: 0,
            left: 0,
            bottom: 2048,
            right: 2048,
        },
        default_color: 255,
        data: Some(vec![128u8; 2048 * 2048].into()),
        ..LayerMask::default()
    });
    let mask = doc.layers[0].mask.as_ref().expect("mask");

    let one = rayon::ThreadPoolBuilder::new()
        .num_threads(1)
        .build()
        .expect("a one-thread pool");
    let t = Instant::now();
    let serial = one.install(|| super::super::impl_core::mask_display_plane(mask, SIDE, SIDE));
    ms("solo mask plane (1 thread)", t.elapsed());
    drop(serial);

    let t = Instant::now();
    let plane = super::super::impl_core::mask_display_plane(mask, SIDE, SIDE);
    ms("solo mask plane (all cores)", t.elapsed());
    let t = Instant::now();
    let pyramid = pictura_render::ViewPyramid::rebuild(planes_of(&plane).expect("rgba"));
    ms("solo mask whole pyramid (the old display)", t.elapsed());
    drop((pyramid, plane));

    // The tile display: no document-sized plane, only the visible tiles.
    let mut view = PictureViewRust {
        session: DocumentSession::with_document(doc.clone()),
        gpu_compute: false,
        ..Default::default()
    };
    view.composite_into_doc();
    view.layers.set_solo(Some("0".into()));
    view.rebuild_mask_solo_source();
    let t = Instant::now();
    view.reset_pyramid();
    ms("solo mask restore display (GUI thread)", t.elapsed());
    present_fit("solo mask", &view, TileSource::Mask);
}

/// A History panel jump back across brush strokes on a 21000² document
/// (#1608): the history walk and the display, timed apart. The document is
/// built as New Document and New Layer build it, then painted with 15 long
/// 400 px strokes, each its own history state.
#[test]
#[ignore = "21000x21000 jump profile; run explicitly with --release --ignored --nocapture"]
fn jump_back_across_strokes_profile() {
    use pictura_paint::stroke::Stroke;
    use pictura_paint::{Rgba, StrokeConfig, StrokeSample};

    const STROKES: usize = 15;
    const BACK: usize = 12;
    let (mut view, created, path) = new_layer_view(21_000);
    let cfg = StrokeConfig {
        color: Rgba {
            r: 200,
            g: 30,
            b: 30,
            a: 255,
        },
        diameter: 400,
        hardness: 100,
        opacity: 100,
        flow: 100,
        ..StrokeConfig::default()
    }
    .sanitized();
    let t = Instant::now();
    for s in 0..STROKES {
        let doc = view.session.doc.as_mut().expect("document");
        let mut stroke = Stroke::begin_at(doc, &path, cfg).expect("a stroke");
        let (x0, x1) = (1_500.0 + s as f32 * 800.0, 4_500.0 + s as f32 * 800.0);
        for i in 0..=120 {
            let t = i as f32 / 120.0;
            stroke.sample(
                doc,
                StrokeSample {
                    x: x0 + (x1 - x0) * t,
                    y: 2_000.0 + 15_500.0 * t,
                    pressure: 1.0,
                },
            );
        }
        let rect = stroke.finish().expect("the stroke paints");
        view.apply_edit("Brush", Edit::regions(vec![rect], false));
    }
    ms(
        &format!("{STROKES} strokes painted and recorded"),
        t.elapsed(),
    );
    let layer = &view.session.doc.as_ref().expect("document").layers[created];
    println!("painted layer rect {:?}", layer.rect);

    let session = &mut view.session;
    let doc = session.doc.as_mut().expect("document");
    let to = session.history.index() - BACK;
    let t = Instant::now();
    let restored = session
        .history
        .jump_live(to, doc, &mut session.selection, &mut LayerTarget::default())
        .expect("a state to jump to");
    ms(
        &format!("jump back {BACK} history ({restored:?})"),
        t.elapsed(),
    );
    let t = Instant::now();
    match restored {
        Restored::Region(rect) | Restored::Composite(rect) => {
            view.refresh_from_composite(rect);
        }
        Restored::Everywhere => view.reset_pyramid(),
    }
    ms(&format!("jump back {BACK} display"), t.elapsed());
    present_fit("jump back", &view, TileSource::Composite);
    tile_job_phases(&view);
}

/// A `side`² RGB document built as New Document and New Layer build it: a
/// white Background and an empty "Layer 1" selected, each recorded. Returns
/// the view, the new layer's index and its path.
pub(super) fn new_layer_view(side: u32) -> (PictureViewRust, usize, String) {
    use super::super::edit::insertion_edit;
    let n = side as usize;
    let canvas = PsdRect {
        top: 0,
        left: 0,
        bottom: side as i32,
        right: side as i32,
    };
    let mut doc =
        Document::with_uniform_composite(side, side, ColorMode::Rgb, BitDepth::Eight, 255);
    let channels = (0..4)
        .map(|id| Channel {
            id: if id == 3 { -1 } else { id },
            data: pictura_core::Plane::filled(n, n, 1, 255),
        })
        .collect();
    doc.layers
        .push(pictura_codec::layer_from_parts(pictura_core::LayerParts {
            name: "Background".to_string(),
            rect: canvas,
            opacity: 255,
            fill: 255,
            visible: true,
            channels,
            ..Default::default()
        }))
        .expect("the layer is added");
    super::super::open_jobs::make_background(doc.layers.first_mut().expect("the layer"));
    pictura_render::DocumentComposite::new(&mut doc)
        .refresh(pictura_render::CompositeScope::Full, false);
    let mut view = PictureViewRust {
        gpu_compute: false,
        ..Default::default()
    };
    view.replace_document(
        Some(doc),
        crate::history::History::default(),
        LayerTarget::default(),
        None,
    );
    view.select_only_layer("0");
    let target = view.layer_target.clone();
    assert!(view.session.record(&target, "New"));

    let doc = view.session.doc.as_mut().expect("document");
    let created = pictura_render::add_layer(doc, -1, "Layer 1");
    let path = created.to_string();
    let edit = insertion_edit(doc, &path);
    view.layer_target.select_only(&path);
    view.apply_edit("New Layer", edit);

    (view, created as usize, path)
}

/// The fit view's tile job split into its phases (#1610): the level-0
/// composite of each chunk, its premultiplication, and the halvings (the
/// remainder of a whole `region_level` pass), over the chunks the job reads.
fn tile_job_phases(view: &PictureViewRust) {
    let doc = view.session.doc.as_ref().expect("document");
    let (level, fit) = view.fit_view(VIEWPORT.0, VIEWPORT.1);
    let level = level as usize;
    let size = (doc.width, doc.height);
    let tile = pictura_render::TILE_SIDE as i32;
    let (mut composite, mut premultiply, mut total) =
        (Duration::ZERO, Duration::ZERO, Duration::ZERO);
    let mut top = fit.top;
    while top < fit.bottom {
        let strip = PsdRect {
            top,
            bottom: (top + tile).min(fit.bottom),
            ..fit
        };
        let t = Instant::now();
        drop(pictura_render::region_level(
            &|r| pictura_render::composite_region(doc, r),
            size,
            strip,
            level,
        ));
        total += t.elapsed();
        let footprint = PsdRect {
            top: strip.top << level,
            left: 0,
            bottom: (strip.bottom << level).min(size.1 as i32),
            right: size.0 as i32,
        };
        let step = 1u64 << level;
        let rows = ((8u64 << 20) / u64::from(size.0) / step * step).max(step) as i32;
        let mut y = footprint.top;
        while y < footprint.bottom {
            let chunk = PsdRect {
                top: y,
                bottom: (y + rows).min(footprint.bottom),
                ..footprint
            };
            let t = Instant::now();
            let buffer = pictura_render::composite_region(doc, chunk);
            composite += t.elapsed();
            let t = Instant::now();
            drop(pictura_render::premultiply_planar(&buffer));
            premultiply += t.elapsed();
            y = chunk.bottom;
        }
        top = strip.bottom;
    }
    ms("phase: level-0 composite", composite);
    ms("phase: premultiply", premultiply);
    ms(
        "phase: halvings and paste (remainder)",
        total.saturating_sub(composite + premultiply),
    );
    ms("phase: whole region_level passes", total);
}
