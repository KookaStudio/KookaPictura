//! The budget setter the app drives from Memory Usage (#1944).

use std::sync::Arc;

use pictura_core::PixelBuffer;

use super::tests::locked;
use super::*;

// [lsc_budget_memory]
#[test]
fn lowering_the_budget_evicts_at_once() {
    let _guard = locked();
    let buffer = || PixelBuffer {
        width: 1,
        height: 4,
        channels: 4,
        data: vec![9u8; 16].into(),
    };
    let (old, new) = (Key::new(Kind::Text, 11), Key::new(Kind::Text, 12));
    let _ = lookup(old, || Artifact::Buffer(Arc::new(buffer())));
    let _ = lookup(new, || Artifact::Buffer(Arc::new(buffer())));
    assert!(cache_has_key(old) && cache_has_key(new));
    set_source_cache_budget(16);
    let resident = cache().lock().unwrap_or_else(|e| e.into_inner()).bytes;
    let (kept_old, kept_new) = (cache_has_key(old), cache_has_key(new));
    restore_budget_for_test();
    purge_source_cache();
    assert!(resident <= 16, "resident bytes drop to the budget at once");
    assert!(!kept_old, "the least recently used entry goes first");
    assert!(kept_new, "the newest entry fits and stays");
}
