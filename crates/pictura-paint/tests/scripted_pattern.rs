use pictura_paint::bucket::{scripted_pattern_at_center, scripted_pattern_work_admitted};
use pictura_paint::healing::RgbaImage;

// The exact layout geometry (Brick's shifted tint cell, Cross Weave's marker
// placements, the dense Random/Spiral coverage and Symmetry's coverage) is
// checked in `pictura-paint::scripted::tests`; this integration test covers the
// public determinism and distinctness contract.
#[test]
fn scripted_pattern_geometry_and_determinism() {
    let tile = RgbaImage {
        width: 3,
        height: 2,
        data: vec![
            [255, 0, 0, 255],
            [0, 255, 0, 255],
            [0, 0, 255, 255],
            [255, 255, 0, 255],
            [0, 255, 255, 255],
            [255, 0, 255, 255],
        ],
    };
    let render = |script| {
        (-32..32)
            .flat_map(|y| (-32..32).map(move |x| (x, y)))
            .map(|(x, y)| scripted_pattern_at_center(&tile, script, x, y, (0.0, 0.0)))
            .collect::<Vec<_>>()
    };
    let layouts: Vec<_> = (1..=5).map(render).collect();
    for (index, layout) in layouts.iter().enumerate() {
        assert_eq!(
            *layout,
            render(index as i32 + 1),
            "script must be deterministic"
        );
        for previous in &layouts[..index] {
            assert_ne!(layout, previous, "scripts must produce distinct layouts");
        }
    }
}

#[test]
fn scripted_pattern_bounds() {
    assert!(scripted_pattern_work_admitted(1, 1));
    assert!(scripted_pattern_work_admitted(4096, 2048));
    assert!(!scripted_pattern_work_admitted(4096, 4096));
    assert!(!scripted_pattern_work_admitted(0, 1));
    assert!(!scripted_pattern_work_admitted(i32::MAX, i32::MAX));
}
