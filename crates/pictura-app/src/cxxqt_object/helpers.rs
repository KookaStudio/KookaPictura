pub(in crate::cxxqt_object) mod automate_raster;
pub(crate) mod browser;
mod geometry_admit;
mod image_processor_action;
pub(super) mod image_processor_directory;
pub(super) mod image_processor_job;
pub(in crate::cxxqt_object) mod image_processor_open_sources;
pub(super) mod image_processor_prepare;
pub(super) mod image_processor_publish;
pub(super) mod image_processor_source;
pub(super) mod image_processor_write;
pub(super) mod memory_gate;
pub(super) mod memory_report;
pub(super) mod safe_io;
pub(super) mod save_gate;

pub(in crate::cxxqt_object) use geometry_admit::{
    canvas_size_admits, image_size_admits, orient_admits, rotate_admits,
};

/// Whether a `width` × `height` document at `bits` per channel fits the default
/// [`pictura_codec::ImageBudget`].
pub(in crate::cxxqt_object) fn document_budget_allows(width: i32, height: i32, bits: i32) -> bool {
    document_fits(width, height, bits, &pictura_codec::ImageBudget::default())
}

/// `budget` with its document limit bounded by `room`, or unchanged without
/// one.
pub(in crate::cxxqt_object) fn bounded_budget(
    mut budget: pictura_codec::ImageBudget,
    room: Option<u64>,
) -> pictura_codec::ImageBudget {
    if let Some(bytes) = room {
        budget.max_document_bytes = budget.max_document_bytes.min(bytes);
    }
    budget
}

pub(in crate::cxxqt_object) fn effective_document_depth(
    doc: &pictura_core::Document,
) -> pictura_core::BitDepth {
    if doc.retains_source_depth() {
        doc.source.depth().unwrap_or(doc.depth)
    } else {
        doc.depth
    }
}

/// Sized like `ImageBudget`'s decoded allocation: four 8-bit planes, scaled by
/// depth.
fn document_fits(width: i32, height: i32, bits: i32, budget: &pictura_codec::ImageBudget) -> bool {
    if width < 1 || height < 1 || bits < 1 {
        return false;
    }
    let (width, height) = (width as u64, height as u64);
    if width > u64::from(budget.max_dimension) || height > u64::from(budget.max_dimension) {
        return false;
    }
    let bytes = width * height * 4 * (bits as u64).div_ceil(8);
    bytes <= budget.max_alloc_bytes && bytes <= budget.max_document_bytes
}

pub(super) static QT_DECODE: std::sync::Mutex<()> = std::sync::Mutex::new(());

/// Probe `bytes`, decode them to packed RGBA8888, and enforce the budget
/// against the actual decoded allocation.
///
/// Returns `(rgba, width, height)`, or `None` when a recognized header is over
/// budget, neither codec can decode the bytes, or the decoded allocation is over
/// budget.
///
/// A probed WebP container is decoded by the engine (Qt's WebP reader is an
/// optional plugin), as are JPEG 2000, AVIF and OpenEXR by their signatures, and a
/// probed PICT container is decoded by the engine (Qt has no PICT reader); every other container goes to Qt, whose runtime
/// decoders are the authoritative allow-list. The probe is only a fast-path
/// guard that pre-empts a recognized header, so a container the probe does not
/// recognize is still handed to Qt and capped afterwards.
pub(super) fn decode_import(bytes: &[u8]) -> Option<(Vec<u8>, u32, u32)> {
    let budget = pictura_codec::ImageBudget::default();
    if pictura_codec::is_jpeg2000(bytes) {
        return pictura_codec::decode_jpeg2000(bytes, budget);
    }
    if pictura_codec::is_avif(bytes) {
        return pictura_codec::decode_avif(bytes, budget);
    }
    if pictura_codec::is_exr(bytes) {
        return pictura_codec::decode_exr(bytes, budget);
    }
    let native = match pictura_codec::probe_image(bytes, budget) {
        Ok(probe) if probe.format == pictura_codec::ImageFormat::Pcx => {
            let image = pictura_codec::decode_pcx(bytes, budget).ok()?;
            return Some((image.rgba, image.width, image.height));
        }
        Ok(probe) if probe.format == pictura_codec::ImageFormat::Iff => {
            let image = pictura_codec::decode_iff(bytes, budget).ok()?;
            return Some((image.rgba, image.width, image.height));
        }
        Ok(probe) if probe.format == pictura_codec::ImageFormat::WebP => {
            pictura_codec::decode_webp(bytes, budget)
        }
        Ok(probe) if probe.format == pictura_codec::ImageFormat::Pict => {
            pictura_codec::decode_pict_rgba(bytes, budget)
        }
        Ok(_) => None,
        Err(pictura_codec::ImportError::UnknownContainer { .. }) => None,
        Err(_) => return None,
    };
    let (rgba, w, h) = match native {
        Some(decoded) => decoded,
        None => {
            // Qt's image plugin loader is not safe for concurrent readers; the
            // open workers can decode several files at once, so serialize the
            // Qt edge (the engine's WebP and PICT paths above stay parallel).
            static QT_DECODE: std::sync::Mutex<()> = std::sync::Mutex::new(());
            let _guard = QT_DECODE
                .lock()
                .unwrap_or_else(|poisoned| poisoned.into_inner());
            let mut width = 0i32;
            let mut height = 0i32;
            let rgba = super::qobject::decode_image_rgba(bytes, &mut width, &mut height);
            if width <= 0 || height <= 0 {
                return None;
            }
            (rgba, width as u32, height as u32)
        }
    };
    if w > budget.max_dimension || h > budget.max_dimension {
        return None;
    }
    if (w as u64) * (h as u64) * 4 > budget.max_alloc_bytes {
        return None;
    }
    if rgba.len() != (w as usize) * (h as usize) * 4 {
        return None;
    }
    Some((rgba, w, h))
}

/// Brush size/hardness step for a `[`/`]` key event, or `0` when the key is not
/// a brush bracket or `paint_tool` is false.
///
/// `key` is the Qt key value (`[` = 0x5B, `]` = 0x5D, `{` = 0x7B, `}` = 0x7D);
/// `native_scan_code` is the Linux evdev code (`[` = 34, `]` = 35), so the
/// binding follows the physical key on EU/Scandinavian layouts. A magnitude of
/// `1` is a diameter step and `5` a hardness step; the caller picks the target.
pub(super) fn brush_shortcut_delta(
    key: i32,
    native_scan_code: u32,
    shift: bool,
    paint_tool: bool,
) -> i32 {
    const KEY_BRACKET_LEFT: i32 = 0x5B;
    const KEY_BRACKET_RIGHT: i32 = 0x5D;
    const KEY_BRACE_LEFT: i32 = 0x7B;
    const KEY_BRACE_RIGHT: i32 = 0x7D;
    const EVDEV_LEFT: u32 = 34;
    const EVDEV_RIGHT: u32 = 35;
    if !paint_tool {
        return 0;
    }
    let left = key == KEY_BRACKET_LEFT || key == KEY_BRACE_LEFT || native_scan_code == EVDEV_LEFT;
    let right =
        key == KEY_BRACKET_RIGHT || key == KEY_BRACE_RIGHT || native_scan_code == EVDEV_RIGHT;
    match (shift, left, right) {
        (false, true, _) => -1,
        (false, _, true) => 1,
        (true, true, _) => -5,
        (true, _, true) => 5,
        _ => 0,
    }
}

/// Opt-in timing for the paint path, using the same `PICTURA_PAINT_TIMING`
/// switch the Qt side reads. Every phase also feeds the `PICTURA_METRICS`
/// totals. A no-op unless one of them is set, so normal runs and tests pay only
/// an `Instant::now()` per phase.
pub(crate) mod paint_timing {
    use std::cell::RefCell;
    use std::sync::OnceLock;
    use std::time::{Duration, Instant};

    pub(crate) fn level() -> u8 {
        static LEVEL: OnceLock<u8> = OnceLock::new();
        *LEVEL.get_or_init(|| {
            std::env::var("PICTURA_PAINT_TIMING")
                .ok()
                .and_then(|v| v.parse().ok())
                .unwrap_or(0)
        })
    }

    #[derive(Default)]
    struct Phase {
        count: u32,
        total: Duration,
        max: Duration,
    }

    #[derive(Default)]
    struct Stats {
        title: String,
        phases: Vec<(&'static str, Phase)>,
    }

    thread_local! {
        static STATS: RefCell<Option<Stats>> = const { RefCell::new(None) };
    }

    /// Open a stroke's timing session. No-op unless timing is enabled.
    pub(crate) fn start(title: &str) {
        if level() == 0 {
            return;
        }
        STATS.with(|s| {
            *s.borrow_mut() = Some(Stats {
                title: title.to_string(),
                phases: Vec::new(),
            });
        });
    }

    /// Accumulate `dt` under `label` into the stroke session and the metrics
    /// totals. No-op unless one of them is enabled.
    pub(crate) fn record(label: &'static str, dt: Duration) {
        crate::cxxqt_object::metrics::record_phase(label, dt);
        if level() == 0 {
            return;
        }
        STATS.with(|s| {
            let mut slot = s.borrow_mut();
            let Some(stats) = slot.as_mut() else {
                return;
            };
            match stats.phases.iter_mut().find(|(l, _)| *l == label) {
                Some((_, p)) => {
                    p.count += 1;
                    p.total += dt;
                    p.max = p.max.max(dt);
                }
                None => stats.phases.push((
                    label,
                    Phase {
                        count: 1,
                        total: dt,
                        max: dt,
                    },
                )),
            }
        });
    }

    /// Print and close the session, if one is open. No-op unless enabled.
    pub(crate) fn report() {
        if level() == 0 {
            return;
        }
        STATS.with(|s| {
            let Some(stats) = s.borrow_mut().take() else {
                return;
            };
            for line in report_lines(&stats) {
                eprintln!("{line}");
            }
        });
    }

    fn report_lines(stats: &Stats) -> Vec<String> {
        let total: Duration = stats.phases.iter().map(|(_, p)| p.total).sum();
        let mut lines = vec![format!(
            "[paint-timing] ===== {} (sum of phases {:.2}ms) =====",
            stats.title,
            total.as_secs_f64() * 1000.0
        )];
        for (label, p) in &stats.phases {
            let avg = if p.count > 0 {
                p.total.as_secs_f64() * 1000.0 / f64::from(p.count)
            } else {
                0.0
            };
            lines.push(format!(
                "[paint-timing]   {label:<26} n={:<4} total={:>8.2}ms avg={:>7.3}ms max={:>7.3}ms",
                p.count,
                p.total.as_secs_f64() * 1000.0,
                avg,
                p.max.as_secs_f64() * 1000.0,
            ));
        }
        lines
    }

    /// A scope timer; records its elapsed time under `label` on drop.
    pub(crate) struct Scope(&'static str, Instant);

    impl Scope {
        pub(crate) fn new(label: &'static str) -> Self {
            Self(label, Instant::now())
        }
    }

    impl Drop for Scope {
        fn drop(&mut self) {
            record(self.0, self.1.elapsed());
        }
    }

    #[cfg(test)]
    mod tests {
        use super::{report_lines, Duration, Phase, Stats};

        #[test]
        fn paint_timing_report_keeps_phase_labels() {
            let phase = |ms: u64| Phase {
                count: 1,
                total: Duration::from_millis(ms),
                max: Duration::from_millis(ms),
            };
            let stats = Stats {
                title: "brush".into(),
                phases: vec![("dab_raster", phase(2)), ("region_blit", phase(3))],
            };
            let lines = report_lines(&stats);
            assert!(lines[0].starts_with("[paint-timing] ===== brush (sum of phases 5.00ms)"));
            assert!(lines[1].contains("dab_raster") && lines[1].contains("n=1"));
            assert!(lines[2].contains("region_blit"));
        }
    }
}

#[cfg(test)]
mod tests {
    use crate::cxxqt_object::geometry::TileSet;
    use crate::cxxqt_object::layer_codec::adjustment_kind;
    use crate::cxxqt_object::layer_codec::adjustment_layer;
    use pictura_core::PsdRect;
    use pictura_render::TILE;

    #[test]
    fn channel_mixer_adjustment_layer() {
        let layer = adjustment_layer("channel-mixer", None).expect("channel mixer");
        assert_eq!(layer.adjustment().map(|d| d.key), Some(*b"mixr"));
        assert!(matches!(
            pictura_render::decode_adjustment(layer.adjustment().expect("block")),
            Some(pictura_render::Adjustment::ChannelMixer(_))
        ));
        assert_eq!(adjustment_kind(&layer), "channel-mixer");
    }

    #[test]
    fn adjustment_layer_covers_every_kind_and_rejects_unknown() {
        let layers = pictura_render::ADJUSTMENT_CATALOGUE
            .iter()
            .filter(|entry| !entry.fill && entry.layer != pictura_render::LayerEntry::None);
        for entry in layers {
            let kind = entry.kind.name();
            let layer = adjustment_layer(kind, None).unwrap_or_else(|| panic!("{kind} should map"));
            assert!(
                layer.adjustment().is_some(),
                "{kind} carries adjustment data"
            );
            assert_eq!(layer.name, entry.title);
            assert_eq!(adjustment_kind(&layer), kind, "{kind} reports its own kind");
        }
        assert!(adjustment_layer("bogus", None).is_none());
        assert!(adjustment_layer("match-color", None).is_none());
    }

    #[test]
    fn color_lookup_layer_names_none_preset() {
        let layer = adjustment_layer("color-lookup", None).expect("color lookup");
        let block = layer.adjustment().expect("clrL block");
        assert_eq!(block.key, *b"clrL");
        assert_eq!(
            pictura_render::color_lookup_preset_index(block),
            Some(0),
            "the stored name resolves to the None preset"
        );
        assert_eq!(pictura_render::preset_kind_of(block), Some("color-lookup"));
    }

    /// The shell's layer-row kind names the same kind the preset store does for
    /// every catalogue kind, because both route through one block-to-kind map.
    #[test]
    fn layer_row_kind_matches_the_store_kind() {
        for kind in pictura_render::AdjustmentKind::ALL.iter().copied() {
            let Some(block) = pictura_render::layer_default(kind, pictura_render::Defaults::rgb())
            else {
                continue;
            };
            assert_eq!(
                pictura_render::preset_kind_of(&block),
                Some(kind.name()),
                "{}",
                kind.name()
            );
            let layer = adjustment_layer(kind.name(), None)
                .unwrap_or_else(|| panic!("{} has a layer", kind.name()));
            assert_eq!(adjustment_kind(&layer), kind.name(), "{}", kind.name());
        }
        // A layer with no adjustment content reports no kind.
        let layer = pictura_codec::layer_from_parts(pictura_core::LayerParts::default());
        assert_eq!(adjustment_kind(&layer), "");
    }

    fn r(top: i32, left: i32, w: i32, h: i32) -> PsdRect {
        PsdRect {
            top,
            left,
            bottom: top + h,
            right: left + w,
        }
    }

    #[test]
    fn a_diagonal_decomposes_into_tiles_not_its_bounding_box() {
        let mut tiles = TileSet::default();
        tiles.reset(8 * TILE as u32, 8 * TILE as u32);
        for i in 0..8 {
            tiles.mark(r(i * TILE, i * TILE, TILE, TILE));
        }
        let regions = tiles.regions(r(0, 0, 8 * TILE, 8 * TILE));
        assert!(regions.len() > 1, "a diagonal is more than one rect");
        let sum: i64 = regions
            .iter()
            .map(|rect| rect.width() as i64 * rect.height() as i64)
            .sum();
        let bbox = (8 * TILE as i64) * (8 * TILE as i64);
        assert!(sum < bbox / 2, "tiles cover less than half the bbox");
    }

    #[test]
    fn a_filled_blob_collapses_to_its_union() {
        let mut tiles = TileSet::default();
        tiles.reset(8 * TILE as u32, 8 * TILE as u32);
        for y in 0..4 {
            for x in 0..4 {
                tiles.mark(r(y * TILE, x * TILE, TILE, TILE));
            }
        }
        let union = r(0, 0, 4 * TILE, 4 * TILE);
        assert_eq!(tiles.regions(union), vec![union]);
    }

    #[test]
    fn an_empty_tile_set_falls_back_to_the_union() {
        let union = r(3, 4, 5, 6);
        assert_eq!(TileSet::default().regions(union), vec![union]);
        let mut tiles = TileSet::default();
        tiles.reset(128, 128);
        assert_eq!(tiles.regions(union), vec![union]);
    }

    #[test]
    fn a_single_tile_collapses_to_a_small_union() {
        let mut tiles = TileSet::default();
        tiles.reset(256, 256);
        let dab = r(70, 130, 8, 8);
        tiles.mark(dab);
        assert_eq!(
            tiles.regions(dab),
            vec![dab],
            "a lone tile composite would cover 64x64 for an 8x8 dab"
        );
    }
}

#[cfg(test)]
mod budget_tests {
    use super::{bounded_budget, document_fits};

    fn budget(document: u64) -> pictura_codec::ImageBudget {
        pictura_codec::ImageBudget {
            max_dimension: 30_000,
            max_alloc_bytes: 2 * 1024 * 1024 * 1024,
            max_document_bytes: document,
            max_tiled_bytes: document,
        }
    }

    #[test]
    fn budget_judges_sides_then_bytes() {
        let budget = budget(2 * 1024 * 1024 * 1024);
        assert!(document_fits(17_000, 17_000, 8, &budget));
        assert!(!document_fits(17_000, 17_000, 16, &budget));
        assert!(!document_fits(30_000, 30_000, 8, &budget));
        assert!(!document_fits(30_001, 1, 8, &budget));
        assert!(!document_fits(0, 10, 8, &budget));
        assert!(document_fits(30_000, 1, 1, &budget));
    }

    #[test]
    fn budget_honours_the_document_limit() {
        let budget = budget(1024);
        assert!(document_fits(10, 10, 8, &budget));
        assert!(!document_fits(100, 100, 8, &budget));
    }

    #[test]
    fn a_resize_document_limit_drops_the_allocation_floor() {
        const GIB: u64 = 1024 * 1024 * 1024;
        const MIB: u64 = 1024 * 1024;
        let budget = budget(2 * GIB);
        let low = bounded_budget(budget, Some(456 * MIB));
        assert!(
            !document_fits(17_000, 17_000, 8, &low),
            "the reported 17000x17000 target is refused on 456 MB"
        );
        let high = bounded_budget(budget, Some(8 * GIB));
        assert!(document_fits(17_000, 17_000, 8, &high));
        let unknown = bounded_budget(budget, None);
        assert_eq!(unknown.max_document_bytes, 2 * GIB);
    }
}
