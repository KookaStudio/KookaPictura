//! Colour layers collected by the motif-frame recipes.

use std::f32::consts::PI;

use super::super::geometry::{fill, place, stroke, Contour};
use super::super::{uses, FrameOptions};
use crate::photorust::pixmap::{Pixmap, Rgba8};

/// What a motif frame draws, collected by colour so each colour goes down in
/// one pass: vines under leaves under flowers, as CS6 layers them.
#[derive(Default)]
pub(super) struct Layers {
    vine: Vec<Contour>,
    leaves: Vec<Contour>,
    flowers: Vec<Contour>,
    /// Flowers laid down half see-through, for the frames CS6 draws soft.
    soft: Vec<Contour>,
    /// The Advanced tab's Angle, added to every flower and leaf.
    pub(super) turn: f32,
}

impl Layers {
    pub(super) fn flower(&mut self, shape: &[Contour], x: f32, y: f32, radius: f32, turn: f32) {
        self.flowers
            .extend(place(shape, x, y, radius, turn + self.turn));
    }

    pub(super) fn soft_flower(&mut self, shape: &[Contour], x: f32, y: f32, radius: f32, turn: f32) {
        self.soft
            .extend(place(shape, x, y, radius, turn + self.turn));
    }

    /// A leaf with its stalk at `(x, y)`, reaching `length` towards `angle`.
    pub(super) fn leaf(&mut self, shape: &[Contour], x: f32, y: f32, length: f32, angle: f32) {
        // The shape hangs from (0, -1) down to (0, 1): turn +y onto the angle,
        // and put the middle half a length out so the stalk lands on the point.
        let half = length * 0.5;
        let angle = angle + self.turn;
        let (cx, cy) = (x + half * angle.cos(), y + half * angle.sin());
        self.leaves
            .extend(place(shape, cx, cy, half, angle - PI / 2.0));
    }

    pub(super) fn line(&mut self, points: &[(f32, f32)], width: f32) {
        // Never finer than a pixel: thinner, a stem breaks up into dots.
        self.vine.extend(stroke(points, width.max(1.0)));
    }

    pub(super) fn with_turn(turn: f32) -> Self {
        Self { turn, ..Self::default() }
    }

    pub(super) fn draw(&self, pixmap: &mut Pixmap, options: &FrameOptions, frame: u32) {
        let used = uses(frame);
        if used.vine {
            fill(pixmap, &self.vine, Rgba8::rgb(options.vine), 1.0);
        }
        if used.leaf && options.leaf != 0 {
            // Little Flowers and Snowflakes are soft, as CS6 draws them.
            let alpha = if matches!(frame, 24 | 25) { 0.7 } else { 1.0 };
            fill(
                pixmap,
                &self.leaves,
                Rgba8::rgb(options.leaf_colour),
                alpha,
            );
        }
        if used.flower && options.flower != 0 {
            fill(
                pixmap,
                &self.soft,
                Rgba8::rgb(options.flower_colour),
                0.45,
            );
            let alpha = if matches!(frame, 24 | 25) { 0.8 } else { 1.0 };
            fill(
                pixmap,
                &self.flowers,
                Rgba8::rgb(options.flower_colour),
                alpha,
            );
        }
    }
}
