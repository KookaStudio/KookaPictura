//! Copy-on-write Liquify nodes. A viewport worker pins its own mesh
//! revision while a brush dab copies only the blocks it writes.

use std::ops::{Index, IndexMut};
use std::sync::Arc;

use pictura_core::job::JobProgress;

const BLOCK: usize = 1024;

#[derive(Clone, Debug)]
pub(super) struct Nodes<T> {
    blocks: Arc<Vec<Arc<[T]>>>,
    len: usize,
}

impl<T: Copy> Nodes<T> {
    pub(super) fn filled(len: usize, value: T) -> Self {
        Self::filled_in_job(len, value, None).expect("Liquify mesh allocation")
    }

    pub(super) fn filled_in_job(
        len: usize,
        value: T,
        job: Option<&Arc<JobProgress>>,
    ) -> Option<Self> {
        let blocks_len = len.div_ceil(BLOCK);
        let mut blocks = Vec::new();
        blocks.try_reserve_exact(blocks_len).ok()?;
        let full: Arc<[T]> = vec![value; len.min(BLOCK)].into();
        for index in 0..blocks_len {
            if crate::cancel::cancelled(job)
                || (index > 0
                    && crate::cancel::checkpoint(
                        job,
                        "liquify-scale-allocate",
                        (index * BLOCK) as u64,
                    ))
            {
                return None;
            }
            let left = len - index * BLOCK;
            if left < BLOCK && index != 0 {
                blocks.push(vec![value; left].into());
            } else {
                blocks.push(full.clone());
            }
        }
        Some(Self {
            blocks: Arc::new(blocks),
            len,
        })
    }

    pub(super) fn len(&self) -> usize {
        self.len
    }

    pub(super) fn blocks(&self) -> impl Iterator<Item = &[T]> {
        self.blocks.iter().map(AsRef::as_ref)
    }

    pub(super) fn iter(&self) -> impl Iterator<Item = &T> {
        self.blocks().flatten()
    }

    pub(super) fn iter_mut(&mut self) -> impl Iterator<Item = &mut T> {
        Arc::make_mut(&mut self.blocks)
            .iter_mut()
            .flat_map(|block| Arc::make_mut(block).iter_mut())
    }

    pub(super) fn fill(&mut self, value: T) {
        *self = Self::filled(self.len, value);
    }
}

impl<T: PartialEq> PartialEq for Nodes<T> {
    fn eq(&self, other: &Self) -> bool {
        Arc::ptr_eq(&self.blocks, &other.blocks)
            || (self.len == other.len
                && self
                    .blocks
                    .iter()
                    .zip(other.blocks.iter())
                    .all(|(a, b)| Arc::ptr_eq(a, b) || a == b))
    }
}

impl<T> Index<usize> for Nodes<T> {
    type Output = T;

    fn index(&self, i: usize) -> &T {
        &self.blocks[i / BLOCK][i % BLOCK]
    }
}

impl<T: Copy> IndexMut<usize> for Nodes<T> {
    fn index_mut(&mut self, i: usize) -> &mut T {
        let table = Arc::make_mut(&mut self.blocks);
        &mut Arc::make_mut(&mut table[i / BLOCK])[i % BLOCK]
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn liquify_nodes_share_unchanged_blocks_across_preview_snapshots() {
        let mut live = Nodes::filled(4 * BLOCK + 13, [0f32; 2]);
        let preview = live.clone();
        assert!(Arc::ptr_eq(&live.blocks, &preview.blocks));
        live[BLOCK] = [3.0, 7.0];
        live[4 * BLOCK + 12] = [2.0, 1.0];
        assert!(!Arc::ptr_eq(&live.blocks, &preview.blocks));
        assert!(Arc::ptr_eq(&live.blocks[0], &preview.blocks[0]));
        assert!(Arc::ptr_eq(&live.blocks[3], &preview.blocks[3]));
        assert!(!Arc::ptr_eq(&live.blocks[1], &preview.blocks[1]));
        assert_eq!(preview[BLOCK], [0.0, 0.0]);
        assert_eq!(live[BLOCK], [3.0, 7.0]);
        assert_eq!(preview[4 * BLOCK + 12], [0.0, 0.0]);
        live[BLOCK] = [0.0, 0.0];
        live[4 * BLOCK + 12] = [0.0, 0.0];
        assert_eq!(live, preview);
    }
}
