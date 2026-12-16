use super::*;
use crate::command_catalogue::command_catalogue;
use std::collections::HashSet;

fn state(mode_name: &str, bits: i32) -> DocumentState {
    DocumentState {
        document: true,
        mode: mode_bit(mode_name),
        depth: depth_bit(bits),
        selection: false,
        layers: 1,
    }
}

fn enabled(id: &str, state: &DocumentState) -> bool {
    requires(id)
        .unwrap_or_else(|| panic!("no enablement row for {id}"))
        .satisfied_by(state)
}

// The Help's 16-bit and 32-bit filter lists (docs/06-filters/filters-overview.md).
const HELP_16: &[&str] = &[
    "filter.liquify",
    "filter.vanishing.point",
    "filter.blur.average",
    "filter.blur.blur",
    "filter.blur.blur.more",
    "filter.blur.box.blur",
    "filter.blur.gaussian.blur",
    "filter.blur.lens.blur",
    "filter.blur.motion.blur",
    "filter.blur.radial.blur",
    "filter.blur.surface.blur",
    "filter.blur.shape.blur",
    "filter.lens.correction",
    "filter.noise.add.noise",
    "filter.noise.despeckle",
    "filter.noise.dust..scratches",
    "filter.noise.median",
    "filter.noise.reduce.noise",
    "filter.render.fibers",
    "filter.render.clouds",
    "filter.render.difference.clouds",
    "filter.render.lens.flare",
    "filter.sharpen.sharpen",
    "filter.sharpen.sharpen.edges",
    "filter.sharpen.sharpen.more",
    "filter.sharpen.smart.sharpen",
    "filter.sharpen.unsharp.mask",
    "filter.stylize.emboss",
    "filter.stylize.find.edges",
    "filter.stylize.solarize",
    "filter.video.de.interlace",
    "filter.video.ntsc.colors",
    "filter.other.custom",
    "filter.other.high.pass",
    "filter.other.maximum",
    "filter.other.minimum",
    "filter.other.offset",
];
const HELP_32: &[&str] = &[
    "filter.blur.average",
    "filter.blur.box.blur",
    "filter.blur.gaussian.blur",
    "filter.blur.motion.blur",
    "filter.blur.radial.blur",
    "filter.blur.shape.blur",
    "filter.blur.surface.blur",
    "filter.noise.add.noise",
    "filter.render.clouds",
    "filter.render.lens.flare",
    "filter.sharpen.smart.sharpen",
    "filter.sharpen.unsharp.mask",
    "filter.video.de.interlace",
    "filter.video.ntsc.colors",
    "filter.stylize.emboss",
    "filter.other.high.pass",
    "filter.other.maximum",
    "filter.other.minimum",
    "filter.other.offset",
];
// Pictura's own Filter-menu entries, outside the Help's lists.
const OWN_FILTERS: &[&str] = &[
    "filter.last",
    "filter.lastSettings",
    "filter.convertForSmartFilters",
    "filter.picturaRaw",
    "filter.digimarc.embed.watermark",
    "filter.digimarc.read.watermark",
    "filter.browse.filters.online",
];

#[test]
fn table_covers_the_catalogue() {
    let catalogue: HashSet<&str> = command_catalogue().iter().map(|spec| spec.id).collect();
    let mut seen = HashSet::new();
    for (id, _) in rows::ROWS {
        assert!(seen.insert(*id), "two enablement rows for {id}");
        assert!(
            catalogue.contains(id),
            "enablement row for an unknown id: {id}"
        );
    }
    for id in &catalogue {
        assert!(seen.contains(id), "no enablement row for {id}");
    }
}

#[test]
fn document_free_commands_stay_enabled() {
    let none = DocumentState::default();
    for id in ["file.new", "file.open", "edit.preferences.general"] {
        assert!(enabled(id, &none), "{id} needs no document");
    }
    for id in [
        "image.image.size",
        "select.all",
        "layer.new.layer",
        "edit.define.pattern",
        "view.zoomIn",
    ] {
        assert!(!enabled(id, &none), "{id} needs a document");
    }
}

#[test]
fn filters_follow_the_help_depth_lists() {
    let (rgb8, rgb16, rgb32) = (state("rgb", 8), state("rgb", 16), state("rgb", 32));
    for (id, _) in rows::ROWS
        .iter()
        .filter(|(id, _)| id.starts_with("filter."))
    {
        if OWN_FILTERS.contains(id) {
            continue;
        }
        assert_eq!(requires(id).unwrap().source, Source::Help, "{id}");
        assert!(enabled(id, &rgb8), "{id} in 8-bit");
        assert_eq!(enabled(id, &rgb16), HELP_16.contains(id), "{id} in 16-bit");
        assert_eq!(enabled(id, &rgb32), HELP_32.contains(id), "{id} in 32-bit");
    }
    assert!(enabled("filter.blur.gaussian.blur", &rgb32));
    assert!(!enabled("filter.artistic.cutout", &rgb32));
    assert!(!enabled("filter.noise.median", &rgb32));
    assert!(enabled("filter.noise.median", &rgb16));
    assert!(!enabled("filter.artistic.cutout", &rgb16));
    assert!(!enabled("filter.filter.gallery", &rgb16));
}

#[test]
fn filters_refuse_bitmap_and_indexed() {
    for (id, _) in rows::ROWS
        .iter()
        .filter(|(id, _)| id.starts_with("filter."))
    {
        if OWN_FILTERS.contains(id) {
            continue;
        }
        let row = requires(id).unwrap();
        assert!(
            !row.satisfied_by(&state("indexed", 8)),
            "{id} in Indexed Color"
        );
        assert!(!row.satisfied_by(&state("bitmap", 1)), "{id} in Bitmap");
    }
    assert!(enabled("filter.blur.gaussian.blur", &state("cmyk", 8)));
}

#[test]
fn adjustments_follow_the_help_depth_lists() {
    let rgb32 = state("rgb", 32);
    for id in [
        "image.adjustments.levels",
        "image.adjustments.exposure",
        "image.adjustments.huesaturation",
        "image.adjustments.channel.mixer",
        "image.adjustments.photo.filter",
        "layer.new.adjustment.layer.vibrance",
        "layer.new.adjustment.layer.levels",
    ] {
        assert!(enabled(id, &rgb32), "{id} in 32-bit");
    }
    for id in [
        "image.adjustments.curves",
        "image.adjustments.vibrance",
        "image.auto.tone",
        "layer.new.adjustment.layer.curves",
    ] {
        assert!(!enabled(id, &rgb32), "{id} in 32-bit");
        assert!(enabled(id, &state("rgb", 16)), "{id} in 16-bit");
    }
}

#[test]
fn variations_requires_eight_bit() {
    assert!(enabled("image.adjustments.variations", &state("rgb", 8)));
    assert!(!enabled("image.adjustments.variations", &state("rgb", 16)));
    assert!(!enabled("image.adjustments.variations", &state("rgb", 32)));
}

#[test]
fn selection_commands_need_a_selection() {
    let mut rgb = state("rgb", 8);
    let ids = ["select.deselect", "select.inverse", "select.modify.feather"];
    for id in ids {
        assert!(!enabled(id, &rgb), "{id} with no selection");
    }
    rgb.selection = true;
    for id in ids {
        assert!(enabled(id, &rgb), "{id} with a selection");
    }
    let mut rgb32 = state("rgb", 32);
    rgb32.selection = true;
    assert!(enabled("select.inverse", &rgb32));
    assert!(enabled("select.modify.border", &rgb32));
    assert!(!enabled("select.modify.feather", &rgb32));
}

#[test]
fn merging_needs_two_layers() {
    let mut rgb = state("rgb", 8);
    assert!(!enabled("layer.merge.layers", &rgb));
    rgb.layers = 2;
    assert!(enabled("layer.merge.layers", &rgb));
}

#[test]
fn mode_and_depth_names_map_to_bits() {
    let modes = [
        "bitmap",
        "grayscale",
        "duotone",
        "indexed",
        "rgb",
        "cmyk",
        "lab",
        "multichannel",
    ];
    let bits: u8 = modes.iter().map(|name| mode_bit(name)).fold(0, |all, bit| {
        assert_eq!(all & bit, 0, "two modes share a bit");
        all | bit
    });
    assert_eq!(bits, mode::ALL);
    assert_eq!(mode_bit(""), 0);
    assert_eq!(
        [1, 8, 16, 32]
            .map(depth_bit)
            .iter()
            .fold(0, |all, bit| all | bit),
        depth::ALL
    );
    assert_eq!(depth_bit(0), 0);
}

#[test]
fn a_loading_tab_passes_only_unrestricted_rows() {
    let loading = DocumentState {
        document: true,
        ..DocumentState::default()
    };
    assert!(enabled("view.show.guides", &loading));
    assert!(enabled("image.image.size", &loading));
    assert!(!enabled("filter.blur.gaussian.blur", &loading));
    assert!(!enabled("image.adjustments.curves", &loading));
}
