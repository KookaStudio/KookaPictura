use std::sync::atomic::{AtomicBool, AtomicU32};

use super::*;

fn texture(x: u32, y: u32) -> u8 {
    let a = ((x * 19 + y * 31 + (x / 7) * (y / 5)) % 83) as f64;
    let x = f64::from(x);
    let y = f64::from(y);
    (120.0
        + 43.0 * (x * 0.12 + y * 0.17).sin()
        + 39.0 * (x * 0.2 - y * 0.11).sin()
        + 27.0 * (x * 0.32 + y * 0.27).cos()
        + a * 0.4) as u8
}

fn crop(name: &str, x0: u32, w: u32, h: u32) -> Layer {
    let mut rgba = Vec::new();
    for y in 0..h {
        for x in x0..x0 + w {
            let value = texture(x, y);
            rgba.extend([value, value, value, 255]);
        }
    }
    source_layer(name, w, h, &rgba)
}

fn cancelled() -> AtomicBool {
    AtomicBool::new(false)
}

fn estimate(layers: &[Layer], layout: Layout) -> Result<Plan, Error> {
    plan(layers, layout, &cancelled(), &AtomicU32::new(0))
}

fn landmarks() -> [(f64, f64); 12] {
    std::array::from_fn(|i| (16.0 + (i % 4) as f64 * 24.0, 25.0 + (i / 4) as f64 * 28.0))
}

#[test]
fn photomerge_planar_layouts() {
    for (layout, expected) in [
        (
            Layout::Perspective,
            [1.01, 0.02, -10.0, 0.11, 0.92, 3.0, 0.002, 0.0, 1.0],
        ),
        (
            Layout::Collage,
            [0.97, -0.12, -9.0, 0.12, 0.97, 8.0, 0.0, 0.0, 1.0],
        ),
    ] {
        let pairs = landmarks().map(|point| Pair {
            a: point,
            b: apply_h(&expected, point.0, point.1).unwrap(),
        });
        let model = fit(layout, &pairs, 3.0).unwrap();
        for pair in pairs {
            let (x, y) = apply_h(&model, pair.a.0, pair.a.1).unwrap();
            assert!((x - pair.b.0).hypot(y - pair.b.1) <= 3.0);
        }
        if layout == Layout::Collage {
            assert!((model[0].hypot(model[3]) - model[1].hypot(model[4])).abs() < 0.000001);
            assert_eq!(model[6..8], [0.0, 0.0]);
        }
    }
    let inputs = [
        crop("before", 0, 192, 144),
        crop("middle", 24, 192, 144),
        crop("after", 48, 192, 144),
    ];
    let plan = estimate(&inputs, Layout::Perspective).unwrap();
    assert_eq!(plan.maps[1].forward(52.0, 41.0), Some((52.0, 41.0)));
}

#[test]
fn photomerge_matches_chain() {
    let layers = [
        crop("left", 0, 192, 144),
        crop("middle", 110, 192, 144),
        crop("right", 220, 192, 144),
    ];
    let plan = estimate(&layers, Layout::Reposition).unwrap();
    assert_eq!(plan.maps.len(), 3);
    for (map, expected_x) in plan.maps.iter().zip([-110.0, 0.0, 110.0]) {
        let mapped = map.forward(0.0, 0.0).unwrap();
        assert!((mapped.0 - expected_x).abs() <= 1.0);
        assert!(mapped.1.abs() <= 1.0);
        assert_eq!(
            map.forward(10.0, 20.0),
            Some((mapped.0 + 10.0, mapped.1 + 20.0))
        );
    }
}

#[test]
fn photomerge_renders_projected_layouts() {
    let layers = [crop("a", 0, 256, 256), crop("b", 0, 256, 256)];
    let point: (f64, f64) = (240.0, 246.0);
    let mut marked = layers.clone();
    for y in 242..250 {
        for x in 236..244 {
            let at = y * 256 + x;
            for (channel, sample) in marked[1].channels_mut().iter_mut().zip([255, 0, 0, 255]) {
                channel.data[at] = sample;
            }
        }
    }
    let focal: f64 = 192.0;
    let dy = point.1 - 128.0;
    let dx = point.0 - 128.0;
    let theta = (dx / focal).atan();
    let reduced = dy / dx.hypot(focal);
    let mut heights = Vec::new();
    for (layout, height) in [
        (Layout::Cylindrical, focal * reduced),
        (Layout::Spherical, focal * reduced.atan()),
    ] {
        let panorama = estimate(&layers, layout).unwrap();
        for map in &panorama.maps {
            let (x, y) = map.forward(point.0, point.1).unwrap();
            assert!((x - focal * theta).abs() <= 3.0);
            assert!((y - height).abs() <= 3.0);
        }
        let rendered = render(&marked, &panorama, false, &cancelled(), &AtomicU32::new(0)).unwrap();
        let layer = &rendered.layers[1];
        let x = focal * theta - f64::from(panorama.bounds.layers[1].left);
        let y = height - f64::from(panorama.bounds.layers[1].top);
        let w = layer.rect.width() as usize;
        let strongest = (0..layer.rect.height() as usize)
            .flat_map(|row| (0..w).map(move |col| (col, row)))
            .filter(|&(col, row)| {
                let at = row * w + col;
                let [r, g, b, a] = std::array::from_fn(|c| layer.channels()[c].data[at]);
                r > 240 && g < 15 && b < 15 && a > 240
            })
            .map(|(col, row)| (col as f64 + 0.5 - x).hypot(row as f64 + 0.5 - y))
            .reduce(f64::min)
            .expect("projected marker rendered");
        assert!(strongest <= 3.0, "projected marker error was {strongest}");
        heights.push(height);
    }
    assert!(heights[0] - heights[1] > 6.0);
}

#[test]
fn photomerge_auto_chooses_one_layout() {
    assert!(!prefer_cylinder(Some(0.4), Some(0.400_000_7)));
    assert!(prefer_cylinder(Some(0.4), Some(0.42)));
    assert!(prefer_cylinder(None, Some(0.42)));
    let layers = [
        crop("a", 0, 192, 144),
        crop("b", 50, 192, 144),
        crop("c", 100, 192, 144),
    ];
    let plan = estimate(&layers, Layout::Auto).unwrap();
    assert!(matches!(
        plan.layout(),
        Layout::Perspective | Layout::Cylindrical
    ));
    assert_eq!(plan.maps.len(), layers.len());
    assert!(plan
        .maps
        .iter()
        .all(|map| map.curved.is_some() == (plan.layout() == Layout::Cylindrical)));
}

#[test]
fn photomerge_rejects_bad_registration() {
    let blank = source_layer("blank", 96, 96, &vec![200; 96 * 96 * 4]);
    let unrelated = [crop("image", 0, 192, 144), blank];
    assert!(matches!(
        estimate(&unrelated, Layout::Perspective),
        Err(Error::Registration(_))
    ));
    let singular = Map::new([1.0, 0.0, 0.0, 0.0, 1.0, 0.0, -0.02, 0.0, 1.0], None).unwrap();
    assert!(matches!(singular.bounds(100, 100), Err(Error::Projection)));
    let reflected = Map::new([-1.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 1.0], None).unwrap();
    assert!(matches!(reflected.bounds(100, 100), Err(Error::Projection)));
}

#[test]
fn photomerge_blend_masks_are_optional() {
    let layers = [crop("first", 0, 192, 144), crop("second", 60, 192, 144)];
    let progress = AtomicU32::new(0);
    let plain = render(
        &layers,
        &estimate(&layers, Layout::Reposition).unwrap(),
        false,
        &cancelled(),
        &progress,
    )
    .unwrap();
    let blend = render(
        &layers,
        &estimate(&layers, Layout::Reposition).unwrap(),
        true,
        &cancelled(),
        &progress,
    )
    .unwrap();
    assert_eq!(plain.layers.len(), layers.len());
    assert_eq!(blend.layers.len(), layers.len());
    for (index, (plain, masked)) in plain.layers.iter().zip(blend.layers.iter()).enumerate() {
        assert!(plain.mask.is_none());
        let mask = masked.mask.as_ref().unwrap();
        assert_eq!(mask.rect, masked.rect);
        let samples = mask.data.as_ref().unwrap();
        let unique = if index == 0 {
            0
        } else {
            masked.rect.width() as usize - 1
        };
        assert_eq!(samples[unique], 255);
        assert_eq!(plain.rect, masked.rect);
        assert!(plain
            .channels()
            .iter()
            .zip(masked.channels())
            .all(|(a, b)| a.data == b.data));
    }
    assert!(blend.layers[1]
        .mask
        .as_ref()
        .unwrap()
        .data
        .as_ref()
        .unwrap()
        .iter()
        .any(|&v| v > 0 && v < 255));
}

#[test]
fn photomerge_checks_output_bounds() {
    let good = checked_bounds(&[[-2.8, -10.1, 23.1, 25.0], [1.0, -4.0, 17.0, 22.1]]).unwrap();
    assert_eq!((good.width, good.height), (27, 36));
    assert_eq!((good.union.left, good.union.top), (-3, -11));
    for bounds in [
        [0.0, 0.0, f64::INFINITY, 10.0],
        [-f64::MAX, 0.0, f64::MAX, 10.0],
        [0.0, 0.0, 16_385.0, 1.0],
        [0.0, 0.0, 6_000.0, 5_000.0],
    ] {
        assert!(matches!(checked_bounds(&[bounds]), Err(Error::OutputLimit)));
    }
    assert!(matches!(
        checked_bounds(&[[0.0, 0.0, 5000.0, 4000.0]; 2]),
        Err(Error::OutputLimit)
    ));
}

#[test]
fn photomerge_caps_seam_grid() {
    let (width, height) = (1999, 1001);
    let mut rgba = vec![0u8; width * height * 4];
    let alpha = |x, y| 4 * (y * width + x) + 3;
    for y in 10..height - 10 {
        for x in 10..230 {
            rgba[alpha(x, y)] = 255;
        }
        rgba[alpha(width - 1, y)] = 193;
    }
    let first = source_layer("strip", width as u32, height as u32, &rgba);
    let second = crop("overlap", 0, 210, height as u32);
    let mut document = output_document(width as u32, height as u32, vec![first, second]);
    let cells = apply_masks(&mut document, &cancelled()).unwrap();
    assert!(cells <= 1_000_000);
    let thin = document.layers[0]
        .mask
        .as_ref()
        .unwrap()
        .data
        .as_ref()
        .unwrap();
    let at = 300 * width + width - 1;
    assert_eq!(thin[at], 255);
    assert_eq!(document.layers[0].channels()[3].data[at], 193);
    assert_eq!(
        document.layers[0].channels()[3].data[301 * width + width - 2],
        0
    );
    assert_eq!(thin.len(), width * height);

    let region = pictura_core::PsdRect {
        left: width as i32 - 2,
        top: 300,
        right: width as i32,
        bottom: 301,
    };
    let (rendered, _, _) =
        crate::composite_with_blend_time(crate::CompositeRequest::region(&document, region, false));
    assert_eq!(rendered.channels, 4);
    assert_eq!(&rendered.data.as_slice()[6..8], &[0, 193]);
}
