use super::{raw_tile_halo, render_pictura_raw_rgb16, tile::frame, with_raw_tile};
use pictura_core::PicturaRawSettings;

#[test]
fn raw_tile_scope_restores() {
    let full = frame(17, 15);
    with_raw_tile([3, 5], [40, 50], || {
        assert_eq!(frame(17, 15), ([3, 5], [40, 50]));
        let result = std::panic::catch_unwind(|| {
            with_raw_tile([0; 2], [1; 2], || panic!("interrupted tile"))
        });
        assert!(result.is_err());
        assert_eq!(frame(17, 15), ([3, 5], [40, 50]));
        assert_eq!(std::thread::spawn(|| frame(17, 15)).join().unwrap(), full);
    });
    assert_eq!(frame(17, 15), full);
}

#[test]
fn raw_tile_support() {
    let mut s = PicturaRawSettings::default();
    s.tools.flip_x = true;
    s.tools.rotation = Some(1);
    s.tools.crop = Some(Default::default());
    assert_eq!(raw_tile_halo(&s), Some(0));
    s.lens.profile_enabled = Some(1);
    s.lens.profile_distortion = Some(20);
    assert_eq!(raw_tile_halo(&s), None);
    s.lens.distortion_strength = Some(0);
    assert_eq!(raw_tile_halo(&s), Some(0));
    s.lens.distortion = Some(1);
    assert_eq!(raw_tile_halo(&s), None);
    s.lens.distortion = None;
    s.lens.perspective_scale = Some(105);
    assert_eq!(raw_tile_halo(&s), None);
    s.lens.perspective_scale = Some(100);
    s.tools.red_eyes.push(Default::default());
    assert_eq!(raw_tile_halo(&s), None);
    s.tools.red_eyes.clear();
    s.tools.spots.push(Default::default());
    assert_eq!(raw_tile_halo(&s), None);
    s.tools.spots.clear();
    s.tools.locals.push(Default::default());
    assert_eq!(raw_tile_halo(&s), None);
}

fn compare_tiles(s: &PicturaRawSettings) {
    let (w, h) = (169usize, 135usize);
    let pixels = |x: usize, y: usize, width: usize, height: usize| {
        let mut data = Vec::new();
        for row in y..y + height {
            for col in x..x + width {
                let v = ((col * 191 + row * 1937 + col * row * 127) % 38000 + 9000) as u16;
                data.extend([v, v + 5000, v + 700]);
            }
        }
        data
    };
    let whole = render_pictura_raw_rgb16(w, h, &pixels(0, 0, w, h), s).unwrap();
    let halo = raw_tile_halo(s).unwrap();
    for y in (0..h).step_by(43) {
        for x in (0..w).step_by(53) {
            let (left, top) = (x.saturating_sub(halo), y.saturating_sub(halo));
            let (right, bottom) = ((x + 53).min(w), (y + 43).min(h));
            let (tw, th) = ((right + halo).min(w) - left, (bottom + halo).min(h) - top);
            let block = with_raw_tile([left, top], [w, h], || {
                render_pictura_raw_rgb16(tw, th, &pixels(left, top, tw, th), s).unwrap()
            });
            for row in y..bottom {
                for col in x..right {
                    for channel in 0..3 {
                        let a = block[((row - top) * tw + col - left) * 3 + channel];
                        let b = whole[(row * w + col) * 3 + channel];
                        // Separable f32 sums begin at the left/top of each halo.
                        assert!(
                            a.abs_diff(b) <= 3,
                            "{col},{row} channel {channel}: {a} versus {b}"
                        );
                    }
                }
            }
        }
    }
}

#[test]
fn raw_tile_spatial_stages() {
    let mut s = PicturaRawSettings::default();
    s.basic.clarity = Some(60.0);
    s.effects.texture = Some(50);
    assert_eq!(raw_tile_halo(&s), Some(19));
    compare_tiles(&s);
    s.detail.noise_luminance = Some(40);
    s.detail.sharpen_amount = Some(70);
    s.detail.sharpen_radius = Some(2.4);
    s.detail.noise_color = Some(35);
    s.detail.noise_color_smoothness = Some(80);
    s.lens.remove_ca = Some(1);
    assert_eq!(raw_tile_halo(&s), Some(28));
    compare_tiles(&s);
    s.effects.grain_amount = Some(65);
    s.effects.grain_size = Some(85);
    s.effects.vignette_amount = Some(-50);
    s.effects.vignette_roundness = Some(55);
    s.lens.vignette_amount = Some(30);
    compare_tiles(&s);
    s.basic.clarity = None;
    s.effects.texture = None;
    s.detail = Default::default();
    s.lens.remove_ca = None;
    assert_eq!(raw_tile_halo(&s), Some(4));
    compare_tiles(&s);
}
