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

// [epb_share]
#[test]
fn pass_blocks_keep_to_their_share() {
    let _guard = locked();
    let buffer = PixelBuffer {
        width: 1,
        height: 4,
        channels: 4,
        data: vec![9u8; 16].into(),
    };
    let block = || {
        let pass = crate::layer_effects::EffectPass {
            rect: PsdRect {
                top: 0,
                left: 0,
                bottom: 2,
                right: 2,
            },
            mode: pictura_core::BlendMode::Normal,
            color: crate::layer_effects::EffectColor::Constant([0.5; 3]),
            alpha: Arc::new(vec![1.0; 4]),
        };
        Artifact::Passes(Arc::new(LayerPasses {
            below: vec![pass],
            ..Default::default()
        }))
    };
    set_source_cache_budget(64);
    let text = Key::new(Kind::Text, 21);
    let _ = lookup(text, || Artifact::Buffer(Arc::new(buffer)));
    let keys: Vec<Key> = (0..5).map(|i| Key::new(Kind::PassBlock, 100 + i)).collect();
    for &key in &keys {
        let _ = lookup(key, block);
    }
    let blocks: usize = {
        let cache = cache().lock().unwrap_or_else(|e| e.into_inner());
        cache
            .entries
            .iter()
            .filter(|e| e.key.kind == Kind::PassBlock)
            .map(|e| e.bytes)
            .sum()
    };
    let (kept_text, kept_new, kept_old) = (
        cache_has_key(text),
        cache_has_key(keys[4]),
        cache_has_key(keys[0]),
    );
    restore_budget_for_test();
    purge_source_cache();
    assert!(kept_text, "pass blocks do not evict another kind's entry");
    assert!(
        blocks <= 32,
        "pass blocks keep to half the budget: {blocks}"
    );
    assert!(
        kept_new && !kept_old,
        "the least recently used block goes first"
    );
}
