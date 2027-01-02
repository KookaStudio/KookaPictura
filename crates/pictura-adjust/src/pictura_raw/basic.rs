//! The Basic tab: the 11 PV2012 tone/colour controls, in pipeline order
//! WB (temperature/tint) -> exposure -> contrast -> highlights/shadows/whites/
//! blacks -> clarity -> vibrance -> saturation.

use pictura_core::{CrsSettings, LightParams};

use crate::color::skin_bump;
use crate::common::{hsl_to_rgb, rgb_to_hsl};
use crate::light::LightKernel;

use super::{box_blur, Planes};

pub(super) const MAX_CLARITY_RADIUS: usize = 16;

pub(crate) fn apply(p: &mut Planes, s: &CrsSettings) {
    let v = |x: Option<f64>| x.filter(|v| v.is_finite()).unwrap_or(0.0);
    let (wb_temp, wb_tint) = (v(s.temperature), v(s.tint));
    let exposure = v(s.exposure);
    let contrast = v(s.contrast);
    let (highlights, shadows) = (v(s.highlights), v(s.shadows));
    let (whites, blacks) = (v(s.whites), v(s.blacks));
    let clarity = v(s.clarity);
    let vibrance = v(s.vibrance);
    let saturation = v(s.saturation);
    if [
        wb_temp, wb_tint, exposure, contrast, highlights, shadows, whites, blacks, clarity,
        vibrance, saturation,
    ]
    .iter()
    .all(|x| *x == 0.0)
    {
        return;
    }

    let n = p.len();
    let (w, h) = (p.w, p.h);
    let Planes { r, g, b, .. } = p;

    if wb_temp != 0.0 || wb_tint != 0.0 {
        // ponytail: approximate JPEG/processed-file slider scale; the reference's
        // camera-matrix white balance is closed.
        let t = (wb_temp / 100.0) as f32;
        let ti = (wb_tint / 100.0) as f32;
        let (gr, gg, gb) = (1.0 + 0.20 * t, 1.0 - 0.10 * ti, 1.0 - 0.20 * t);
        for i in 0..n {
            if i.is_multiple_of(16384) && super::cancelled() {
                return;
            }
            r[i] = (r[i] * gr).clamp(0.0, 1.0);
            g[i] = (g[i] * gg).clamp(0.0, 1.0);
            b[i] = (b[i] * gb).clamp(0.0, 1.0);
        }
    }

    let light = LightKernel::new(&LightParams {
        exposure,
        contrast,
        highlights,
        shadows,
        whites,
        blacks,
    });
    if !light.is_identity() {
        for i in 0..n {
            if i.is_multiple_of(16384) && super::cancelled() {
                return;
            }
            [r[i], g[i], b[i]] = light.pixel([r[i], g[i], b[i]]);
        }
    }

    if clarity != 0.0 {
        // ponytail: local luminance detail against a fixed-radius box blur; the
        // radius is image-size relative and the reference's clarity kernel is closed.
        let (_, [width, height]) = super::tile::frame(w, h);
        let radius = (width.min(height) / 8).clamp(1, MAX_CLARITY_RADIUS);
        let yplane: Vec<f32> = (0..n)
            .map(|i| pictura_color::rec601::luma_f32(r[i], g[i], b[i]))
            .collect();
        let blurred = box_blur(&yplane, w, h, radius);
        let k = (clarity / 100.0) as f32;
        for i in 0..n {
            if i.is_multiple_of(16384) && super::cancelled() {
                return;
            }
            let detail = (yplane[i] - blurred[i]) * k;
            r[i] = (r[i] + detail).clamp(0.0, 1.0);
            g[i] = (g[i] + detail).clamp(0.0, 1.0);
            b[i] = (b[i] + detail).clamp(0.0, 1.0);
        }
    }

    if vibrance != 0.0 || saturation != 0.0 {
        // Vibrance falloff and skin damping match the shipped Vibrance kernel.
        let kv = vibrance / 100.0;
        let ks = saturation / 100.0;
        for i in 0..n {
            if i.is_multiple_of(16384) && super::cancelled() {
                return;
            }
            let (hue, s, l) = rgb_to_hsl(r[i] as f64, g[i] as f64, b[i] as f64);
            let keep = 1.0 - 0.5 * skin_bump(hue);
            let s = (s + kv * (1.0 - s) * keep).clamp(0.0, 1.0);
            let s = (s * (1.0 + ks)).clamp(0.0, 1.0);
            let (nr, ng, nb) = hsl_to_rgb(hue, s, l);
            r[i] = nr as f32;
            g[i] = ng as f32;
            b[i] = nb as f32;
        }
    }
}
