//! The Brush panel's rotatable bristle head: strands in 3D, turned and
//! projected to a unit square for a 2D painter.

use crate::bristle::{hash, unit, BristleTip, MAX_THICKNESS};

/// One strand of the turned head: a quadratic curve in `-1..=1` view
/// coordinates (x right, y down).
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct PreviewStrand {
    pub root: [f32; 2],
    pub control: [f32; 2],
    pub tip: [f32; 2],
    pub half_width: f32,
    /// 0 at the back of the head, 1 at the front.
    pub nearness: f32,
}

/// The pose the head is drawn in. Angles are in degrees.
#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct PreviewPose {
    /// The view's turn around the handle and its tip toward the viewer.
    pub yaw: f32,
    pub pitch: f32,
    /// The brush's own angle.
    pub angle: f32,
    pub pressure: f32,
    /// The projected pen tilt; see [`BristleTip::tracks`].
    pub lean: [f32; 2],
}

impl BristleTip {
    /// The head's strands, back to front, scaled to fit the unit square at
    /// every rotation. The same tip and pose always give the same strands.
    pub fn preview_strands(self, pose: PreviewPose) -> Vec<PreviewStrand> {
        let tip = self.sanitized();
        let count = tip.count();
        let length = tip.track_length(1.0);
        let half_width = 0.012 + f32::from(tip.thickness) / f32::from(MAX_THICKNESS) * 0.05;
        let bend = (1.0 - f32::from(tip.stiffness) / 100.0) * pose.pressure.clamp(0.0, 1.0);
        let (sin_a, cos_a) = pose.angle.to_radians().sin_cos();

        let mut strands: Vec<[[f32; 3]; 3]> = Vec::with_capacity(count);
        for i in 0..count {
            let seed = hash(i as u64);
            let (u, v) = head_position(tip, i, count);
            let r2 = (u * u + v * v).min(1.0);
            let trim = if tip.shape.is_point() {
                1.0 - 0.45 * r2
            } else if tip.shape.is_angle() {
                0.75 - 0.25 * u
            } else if tip.shape.is_curve() {
                0.7 + 0.3 * r2
            } else {
                1.0
            };
            let reach = length * trim * (0.95 + unit(seed) * 0.05);
            let splay = if tip.shape.is_fan() { 0.6 * reach } else { 0.0 };
            // The head's own frame: u across the brush, v through it, and the
            // bend trailing along v the way a stroke drags the hairs.
            let turn = |x: f32, y: f32| [cos_a * x - sin_a * y, sin_a * x + cos_a * y];
            let root = turn(u, v);
            let straight = turn(u + u * splay, v);
            let dragged = turn(u + u * splay, v + bend * reach * 0.7);
            let leaned = [0, 1].map(|k| dragged[k] + pose.lean[k] * reach);
            let drop = reach * (1.0 - 0.3 * bend);
            strands.push([
                [root[0], root[1], 0.0],
                [
                    (root[0] + straight[0]) * 0.5,
                    (root[1] + straight[1]) * 0.5,
                    drop * 0.6,
                ],
                [leaned[0], leaned[1], drop],
            ]);
        }

        // Fit the sphere around the head, so a drag turns it without a zoom.
        let mid = length * 0.5;
        let extent = strands
            .iter()
            .flatten()
            .map(|p| (p[0] * p[0] + p[1] * p[1] + (p[2] - mid).powi(2)).sqrt())
            .fold(1.0f32, f32::max)
            * 1.05;
        let (sin_y, cos_y) = pose.yaw.to_radians().sin_cos();
        let (sin_p, cos_p) = pose.pitch.to_radians().sin_cos();
        let view = |p: [f32; 3]| {
            let x = cos_y * p[0] - sin_y * p[1];
            let depth = sin_y * p[0] + cos_y * p[1];
            let z = p[2] - mid;
            (
                [x / extent, (z * cos_p + depth * sin_p) / extent],
                (depth * cos_p - z * sin_p) / extent,
            )
        };
        let mut out: Vec<PreviewStrand> = strands
            .into_iter()
            .map(|[root, control, end]| {
                let ((root, _), (control, depth), (end, _)) =
                    (view(root), view(control), view(end));
                PreviewStrand {
                    root,
                    control,
                    tip: end,
                    half_width: half_width / extent,
                    nearness: (depth * 0.5 + 0.5).clamp(0.0, 1.0),
                }
            })
            .collect();
        out.sort_by(|a, b| a.nearness.total_cmp(&b.nearness));
        out
    }
}

/// Where strand `i` leaves the ferrule: a sunflower disc for a round head, two
/// staggered rows for a flat one.
fn head_position(tip: BristleTip, i: usize, count: usize) -> (f32, f32) {
    if tip.shape.is_flat() {
        let u = if count <= 1 {
            0.0
        } else {
            2.0 * i as f32 / (count - 1) as f32 - 1.0
        };
        return (u, if i.is_multiple_of(2) { -0.08 } else { 0.08 });
    }
    const GOLDEN_ANGLE: f32 = 2.399_963_1;
    let radius = (i as f32 / count as f32).sqrt();
    let (sin, cos) = (i as f32 * GOLDEN_ANGLE).sin_cos();
    (radius * cos, radius * sin)
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::bristle::{BristleShape, MAX_LENGTH};

    fn pose() -> PreviewPose {
        PreviewPose {
            yaw: 20.0,
            pitch: 15.0,
            pressure: 0.5,
            ..PreviewPose::default()
        }
    }

    #[test]
    fn preview_turns_with_the_view() {
        let tip = BristleTip {
            shape: BristleShape::Flat,
            ..BristleTip::default()
        };
        let width = |yaw: f32| {
            let strands = tip.preview_strands(PreviewPose {
                yaw,
                ..PreviewPose::default()
            });
            let xs = || strands.iter().map(|s| s.root[0]);
            xs().fold(f32::MIN, f32::max) - xs().fold(f32::MAX, f32::min)
        };
        assert!(
            width(0.0) > width(90.0) * 4.0,
            "a flat head has a thin side"
        );
        assert!((width(0.0) - width(360.0)).abs() < 1e-3);
        assert_eq!(tip.preview_strands(pose()), tip.preview_strands(pose()));
    }

    #[test]
    fn preview_fits_at_every_rotation() {
        for shape in BristleShape::ALL {
            for length in [0, 100, MAX_LENGTH] {
                for step in 0..12 {
                    let strands = BristleTip {
                        shape,
                        length,
                        stiffness: 0,
                        ..BristleTip::default()
                    }
                    .preview_strands(PreviewPose {
                        yaw: step as f32 * 30.0,
                        pitch: step as f32 * 15.0 - 90.0,
                        angle: 45.0,
                        pressure: 1.0,
                        lean: [0.7, 0.7],
                    });
                    for p in strands.iter().flat_map(|s| [s.root, s.control, s.tip]) {
                        assert!(p[0].hypot(p[1]) <= 1.0, "{} left the view", shape.name());
                    }
                }
            }
        }
    }

    #[test]
    fn preview_follows_the_settings() {
        let base = BristleTip::default();
        let strands = |tip: BristleTip, pose| tip.preview_strands(pose);
        let dense = BristleTip {
            bristles: 100,
            ..base
        };
        let thick = BristleTip {
            thickness: MAX_THICKNESS,
            ..base
        };
        let now = strands(base, pose());
        assert!(strands(dense, pose()).len() > now.len());
        assert!(strands(thick, pose())[0].half_width > now[0].half_width);
        for changed in [
            PreviewPose {
                angle: 60.0,
                ..pose()
            },
            PreviewPose {
                pressure: 1.0,
                ..pose()
            },
            PreviewPose {
                lean: [0.5, 0.0],
                ..pose()
            },
        ] {
            assert_ne!(strands(base, changed), now);
        }
    }
}
