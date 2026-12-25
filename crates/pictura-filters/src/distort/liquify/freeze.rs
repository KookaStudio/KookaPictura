//! Mask Options: combining a selection, layer mask, transparency or Quick Mask
//! with the freeze mask.

use super::LiquifyMesh;

/// The five Mask Options buttons.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum FreezeCombine {
    Replace,
    Add,
    Subtract,
    Intersect,
    Invert,
}

impl LiquifyMesh {
    /// Combine `coverage`, one byte per layer pixel (255 frozen), with the
    /// freeze mask. False, changing nothing, when it is not the layer's size.
    /// ponytail: each node reads its own pixel, so detail finer than the mesh
    /// cell can be missed, as the freeze mask itself cannot hold it.
    pub fn combine_freeze(&mut self, coverage: &[u8], how: FreezeCombine) -> bool {
        let (w, h) = (self.width as usize, self.height as usize);
        if coverage.len() != w * h {
            return false;
        }
        let (cols, cell) = (self.cols, self.cell as usize);
        for (index, f) in self.freeze.iter_mut().enumerate() {
            let x = (index % cols * cell).min(w - 1);
            let y = (index / cols * cell).min(h - 1);
            let c = f32::from(coverage[y * w + x]) / 255.0;
            *f = match how {
                FreezeCombine::Replace => c,
                FreezeCombine::Add => f.max(c),
                FreezeCombine::Subtract => f.min(1.0 - c),
                FreezeCombine::Intersect => f.min(c),
                FreezeCombine::Invert => *f + c - 2.0 * *f * c,
            };
        }
        true
    }
}
