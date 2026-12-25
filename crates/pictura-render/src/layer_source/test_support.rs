use std::sync::atomic::Ordering;
use std::sync::{Mutex, OnceLock};

use pictura_core::{Document, Layer};

use super::{cache, pass_key_hash, purge_source_cache, Key, Kind, BUDGET, DEFAULT_BUDGET};

pub(crate) struct TestBudget(usize);

impl TestBudget {
    pub(crate) fn new(bytes: usize) -> Self {
        Self(BUDGET.swap(bytes, Ordering::Relaxed))
    }
}

impl Drop for TestBudget {
    fn drop(&mut self) {
        BUDGET.store(self.0, Ordering::Relaxed);
        purge_source_cache();
    }
}

pub(super) fn cache_len() -> usize {
    cache()
        .lock()
        .unwrap_or_else(|e| e.into_inner())
        .entries
        .len()
}

pub(super) fn cache_has_key(key: Key) -> bool {
    cache()
        .lock()
        .unwrap_or_else(|e| e.into_inner())
        .entries
        .iter()
        .any(|entry| entry.key == key)
}

/// Pass-cache entries for one layer's content key, so a test that asserts a
/// single pass is not racing every other test that builds a styled layer.
fn pass_builds() -> &'static Mutex<std::collections::HashMap<u64, usize>> {
    static BUILDS: OnceLock<Mutex<std::collections::HashMap<u64, usize>>> = OnceLock::new();
    BUILDS.get_or_init(|| Mutex::new(std::collections::HashMap::new()))
}

/// Test-only: count one built pass group, cached or transient, by content key.
pub(crate) fn note_pass_build(layer: &Layer, doc: &Document) {
    let mut builds = pass_builds().lock().unwrap_or_else(|e| e.into_inner());
    *builds.entry(pass_key_hash(layer, doc)).or_insert(0) += 1;
}

/// How many times `layer`'s whole-layer pass was actually built, so a test
/// that asserts one build is not racing every other cache test's purge.
pub(crate) fn pass_build_count(layer: &Layer, doc: &Document) -> usize {
    pass_builds()
        .lock()
        .unwrap_or_else(|e| e.into_inner())
        .get(&pass_key_hash(layer, doc))
        .copied()
        .unwrap_or(0)
}

pub(crate) fn pass_cache_len() -> usize {
    cache_kind_count(Kind::Passes)
}

pub(super) fn cache_kind_count(kind: Kind) -> usize {
    cache()
        .lock()
        .unwrap_or_else(|e| e.into_inner())
        .entries
        .iter()
        .filter(|entry| entry.key.kind == kind)
        .count()
}

pub(super) fn set_budget_for_test(bytes: usize) {
    BUDGET.store(bytes, Ordering::Relaxed);
}

pub(super) fn restore_budget_for_test() {
    BUDGET.store(DEFAULT_BUDGET, Ordering::Relaxed);
}
