//! Fonts for SVG text. `usvg` drops a text whose font it cannot select, so
//! one is always offered while the system has any.

use std::sync::atomic::{AtomicBool, Ordering};

use resvg::usvg::fontdb::{Database, Family, Query};
use resvg::usvg::{Font, FontData, FontKey, FontResolver, FontdbResolver};

pub(super) struct Fonts<'a> {
    system: FontdbResolver,
    missing: &'a AtomicBool,
}

impl<'a> Fonts<'a> {
    /// Raises `missing` when a text gets no font.
    pub(super) fn new(missing: &'a AtomicBool, load: fn(&mut Database)) -> Self {
        let system = FontdbResolver::new(move || {
            let mut db = Database::new();
            load(&mut db);
            if let Some(family) = default_family(&db) {
                db.set_serif_family(family);
            }
            db
        });
        Self { system, missing }
    }
}

/// An installed family for `usvg`'s last resort, which is the generic serif
/// and often names a font that is absent. `None` when it needs no change.
fn default_family(db: &Database) -> Option<String> {
    let find = |family| {
        db.query(&Query {
            families: &[family],
            ..Default::default()
        })
    };
    if find(Family::Serif).is_some() {
        return None;
    }
    let id = ["Liberation Serif", "Noto Serif", "DejaVu Serif"]
        .into_iter()
        .find_map(|name| find(Family::Name(name)))
        .or_else(|| find(Family::SansSerif))
        .or_else(|| db.faces().next().map(|face| face.id))?;
    Some(db.face(id)?.families.first()?.0.clone())
}

impl FontResolver for Fonts<'_> {
    fn select_font(&self, font: &Font) -> Option<FontKey> {
        let key = self.system.select_font(font);
        if key.is_none() {
            self.missing.store(true, Ordering::Relaxed);
        }
        key
    }

    fn select_fallback(&self, c: char, font: &Font, used: &[FontKey]) -> Option<FontKey> {
        self.system.select_fallback(c, font, used)
    }

    fn load(&self, key: FontKey) -> Option<FontData> {
        self.system.load(key)
    }
}
