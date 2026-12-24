use super::*;
use pictura_codec::parse_exif;

/// A little-endian EXIF stream: IFD0 with Make, Model and the Exif IFD
/// pointer; the Exif IFD with FocalLength and FocalLengthIn35mmFilm.
fn exif(focal: u32, equivalent: u16) -> Exif {
    let mut t = b"II*\0\x08\0\0\0".to_vec();
    let entry = |t: &mut Vec<u8>, tag: u16, kind: u16, count: u32, value: u32| {
        t.extend(tag.to_le_bytes());
        t.extend(kind.to_le_bytes());
        t.extend(count.to_le_bytes());
        t.extend(value.to_le_bytes());
    };
    // IFD0 at 8: 3 entries (2 + 36 + 4 bytes) ends at 50; Make's text
    // at 50, Model's four bytes inline.
    t.extend(3u16.to_le_bytes());
    entry(&mut t, 0x010f, 2, 8, 50);
    entry(&mut t, 0x0110, 2, 4, u32::from_le_bytes(*b"X10\0"));
    entry(&mut t, 0x8769, 4, 1, 60);
    t.extend(0u32.to_le_bytes());
    t.extend(b"ACME Co\0\0\0");
    // Exif IFD at 60: 2 entries ends at 90; the rational at 90.
    t.extend(2u16.to_le_bytes());
    entry(&mut t, 0x920a, 5, 1, 90);
    entry(&mut t, 0xa405, 3, 1, u32::from(equivalent));
    t.extend(0u32.to_le_bytes());
    t.extend(focal.to_le_bytes());
    t.extend(1u32.to_le_bytes());
    parse_exif(&t)
}

#[test]
fn awa_hit_status_reports_superseded_requests() {
    let params = AwaParams::default();
    let warp = Arc::new(AwaWarp::solve(&params, 16, 16));
    let source = Arc::new(Mutex::new(super::worker::WorkspaceSource::Ready(Arc::new(
        AwaSource::new(
            16,
            16,
            [
                vec![0; 256].into(),
                vec![0; 256].into(),
                vec![0; 256].into(),
            ],
            None,
        ),
    ))));
    let mut session = Session {
        w: 16.0,
        h: 16.0,
        source,
        params: params.clone(),
        displayed_params: params.clone(),
        warp: Some(warp.clone()),
        candidate: Some((1, warp.clone(), params.clone())),
        pending_display: None,
        generation: 1,
        displayed_generation: 1,
        displayed_view_id: 42,
        next_request: 42,
        wanted_view: None,
        wanted_detail: None,
        ready_view: None,
        ready_detail: None,
        wanted_hit: None,
        ready_hit: None,
        wanted_selection: None,
        ready_selection: None,
        displayed_mesh: Vec::new(),
        displayed_geometry: Vec::new(),
        scheduler: Scheduler::default(),
        exif_lens: None,
        camera: String::new(),
        lens: String::new(),
        auto: None,
        auto_on: false,
    };
    let first = session.request_hit([2.0, 3.0], false);
    assert_eq!(session.hit_status(first), 1);
    let second = session.request_hit([-1.0, 3.0], false);
    assert_eq!(session.hit_status(first), -2);
    assert_eq!(session.hit_status(second), 2);
    session.request_render(Surface::Viewport, [0.0, 0.0], 1.0, 16, 16, false, false);
    let viewport_id = session.wanted_view.unwrap().id;
    session.pending_display = Some((1, viewport_id, warp, params));
    assert!(session.present());
    assert_eq!(session.hit_status(second), -2);
}

#[test]
fn exif_prefills_the_lens() {
    let e = exif(10, 15);
    assert_eq!(lens_from_exif(&e), Some([10.0, 1.5]));
    // The field's range follows the crop factor.
    let (low, high) = focal_range(0.57);
    assert!((low - 4.05).abs() < 1e-9 && (high - 121.41).abs() < 1e-9);
    assert!((focal_range(0.1).1 - 692.037).abs() < 1e-9);
    assert_eq!(exif_text(&e, &[0x010f, 0x0110]), "ACME Co X10");
    // A full-frame 50 mm lens shows as it is; a 200 mm one is past the
    // range and clamped to its top.
    assert_eq!(lens_from_exif(&exif(50, 50)), Some([50.0, 1.0]));
    assert_eq!(lens_from_exif(&exif(200, 200)), Some([69.2, 1.0]));
    assert_eq!(lens_from_exif(&Exif::default()), None);
}

#[test]
fn kept_sets_are_found_by_id_and_zero_is_empty() {
    assert!(awa_constraints(0).unwrap().is_empty());
    let set = Arc::new(vec![AwaConstraint {
        points: vec![[0.1, 0.1], [0.9, 0.2]],
        polygon: false,
        orientation: AwaOrientation::Horizontal,
    }]);
    let id = register(set.clone());
    assert_eq!(awa_constraints(id).unwrap(), set);
    for _ in 0..KEPT {
        register(Arc::default());
    }
    assert!(awa_constraints(id).is_none(), "the oldest set is dropped");
}
