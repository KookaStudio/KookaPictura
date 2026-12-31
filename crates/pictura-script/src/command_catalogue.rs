//! The single declarative command table. The C++ shell builds its menus from
//! this data and a generated header carries the frozen identifiers.

mod const_names;
pub mod enablement;
mod entries;

use pictura_core::Edition;

/// The edition that first offered `id`. The 3D surface, the Measurement Log and
/// the Count overlay are Extended-only; the Timeline is all editions.
pub fn command_edition(id: &str) -> Edition {
    match id {
        "edit.preferences.3d"
        | "layer.rasterize.3d"
        | "view.show.3d.axis"
        | "view.show.count"
        | "window.panels.3d"
        | "window.panels.measurement.log"
        | "image.analysis.record.measurements"
        | "image.analysis.select.data.points.custom"
        | "image.analysis.set.measurement.scale.default"
        | "image.analysis.set.measurement.scale.custom"
        | "file.scripts.statistics" => Edition::Extended,
        id if id.starts_with("layer.smart.objects.stack.mode.") => Edition::Extended,
        _ => Edition::Standard,
    }
}

/// One command table row: a menu command (or a path-derived stub).
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct CommandSpec {
    pub id: &'static str,
    /// Top-level menu first, leaf last.
    pub path: &'static [&'static str],
    pub label: &'static str,
    pub shortcut: &'static str,
    pub implemented: bool,
    pub checkable: bool,
}

/// Every catalogue row, in menu order.
pub fn command_catalogue() -> &'static [CommandSpec] {
    entries::ROWS
}

/// The frozen C++ identifier name and value, in `commands.h` order.
pub fn const_names() -> &'static [(&'static str, &'static str)] {
    const_names::CONST_NAMES
}

/// The row for `id`, if the catalogue has it.
pub fn find(id: &str) -> Option<&'static CommandSpec> {
    command_catalogue().iter().find(|spec| spec.id == id)
}

/// The stable id derived from a command path, matching the C++ helper:
/// letters and digits lowercased, spaces and hyphens become `.`, everything
/// else dropped.
pub fn command_id_for_path(path: &[&str]) -> String {
    let mut id = String::new();
    for segment in path {
        for c in segment.chars() {
            if c.is_alphanumeric() {
                id.extend(c.to_lowercase());
            } else if c == ' ' || c == '-' {
                id.push('.');
            }
        }
        id.push('.');
    }
    id.pop();
    id
}

/// The id for `path` when the catalogue owns it. A path that derives an
/// unknown id is rejected rather than silently registering a handler for a
/// command no surface can reach.
pub fn id_for_path(path: &[&str]) -> Option<String> {
    let id = command_id_for_path(path);
    find(&id).map(|_| id)
}

/// Commands whose handler opens a modal dialog or reaches the unsaved prompt.
/// The control server refuses these before running the handler. Parameterised
/// filter dialogs are derived from the filter table at the call site.
pub fn modal_ids() -> &'static [&'static str] {
    &[
        "file.new",
        "file.open",
        "file.openAs",
        "file.openAsSmartObject",
        "file.place",
        "file.fileInfo",
        "file.save",
        "file.saveAs",
        "file.saveCopy",
        "file.exportAs",
        "file.export.zoomify",
        "file.export.paths.to.illustrator",
        "file.scripts.export.layers.to.files",
        "file.scripts.layer.comps.to.files",
        "file.scripts.layer.comps.to.pdf",
        "file.scripts.load.files.into.stack",
        "file.scripts.statistics",
        "file.automate.batch",
        "file.automate.conditional.mode.change",
        "file.automate.contact.sheet.ii",
        "file.automate.create.droplet",
        "file.automate.pdf.presentation",
        "file.automate.photomerge",
        "file.automate.picture.package",
        "file.automate.web.photo.gallery",
        "file.scripts.image.processor",
        "file.automate.crop.and.straighten.photos",
        "file.quickExportPng",
        "file.saveForWeb",
        "file.print",
        "file.print.one.copy",
        "file.revert",
        "file.close",
        "file.closeAll",
        "file.exit",
        "edit.fill",
        "edit.stroke",
        "edit.puppet.warp",
        "edit.auto.align.layers",
        "edit.auto.blend.layers",
        "edit.keyboardShortcuts",
        "edit.find.and.replace.text",
        "edit.pdfPresets",
        "edit.presets.preset.manager",
        "edit.assignProfile",
        "edit.convertProfile",
        "edit.colorSettings",
        "edit.preferences.general",
        "edit.preferences.interface",
        "edit.preferences.file.handling",
        "edit.preferences.performance",
        "edit.preferences.transparency..gamut",
        "edit.preferences.unitsRulers",
        "edit.preferences.guidesGridSlices",
        "edit.preferences.type",
        "edit.preferences.agentControl",
        "image.apply.image",
        "image.calculations",
        "image.image.size",
        "image.canvas.size",
        "image.rotate.arbitrary",
        "image.trim",
        "image.mode.bitmap",
        "image.mode.grayscale",
        "image.mode.indexed.color",
        "image.mode.duotone",
        "image.mode.multichannel",
        "image.mode.color.table",
        "image.adjustments.brightnesscontrast",
        "image.adjustments.levels",
        "image.adjustments.curves",
        "image.adjustments.exposure",
        "image.adjustments.vibrance",
        "image.adjustments.huesaturation",
        "image.adjustments.color.balance",
        "image.adjustments.black..white",
        "image.adjustments.photo.filter",
        "image.adjustments.channel.mixer",
        "image.adjustments.color.lookup",
        "image.adjustments.posterize",
        "image.adjustments.threshold",
        "image.adjustments.gradient.map",
        "image.adjustments.selective.color",
        "image.adjustments.shadowshighlights",
        "image.adjustments.light",
        "image.adjustments.hdr.toning",
        "image.adjustments.match.color",
        "image.adjustments.replace.color",
        "image.adjustments.variations",
        "select.color.range",
        "select.refine.edge",
        "select.modify.border",
        "select.modify.smooth",
        "select.modify.expand",
        "select.modify.contract",
        "select.modify.feather",
        "select.save",
        "select.load",
        "type.warp.text",
        "type.replace.all.missing.fonts",
        "filter.filter.gallery",
        "filter.lens.correction",
        "filter.picturaRaw",
        "filter.digimarc.read.watermark",
        "view.newGuide",
        "view.show.extraOptions",
        "view.pixel.aspect.ratio.custom.ratio",
        "view.pixel.aspect.ratio.delete.preset",
        "view.pixel.aspect.ratio.reset.presets",
        "view.screenMode.fullWithMenuBar",
        "view.screenMode.full",
        "layer.new.layer",
        "layer.new.group",
        "layer.new.groupFromLayers",
        "layer.new.fill.solidColor",
        "layer.new.fill.gradient",
        "layer.new.fill.layer.pattern",
        "layer.new.adjustment.layer.brightnesscontrast",
        "layer.new.adjustment.layer.levels",
        "layer.new.adjustment.layer.curves",
        "layer.new.adjustment.layer.exposure",
        "layer.new.adjustment.layer.vibrance",
        "layer.new.adjustment.layer.huesaturation",
        "layer.new.adjustment.layer.color.balance",
        "layer.new.adjustment.layer.black..white",
        "layer.new.adjustment.layer.photo.filter",
        "layer.new.adjustment.layer.channel.mixer",
        "layer.new.adjustment.layer.color.lookup",
        "layer.new.adjustment.layer.invert",
        "layer.new.adjustment.layer.posterize",
        "layer.new.adjustment.layer.threshold",
        "layer.new.adjustment.layer.gradient.map",
        "layer.new.adjustment.layer.selective.color",
        "layer.new.adjustment.layer.light",
        "layer.new.adjustment.layer.clarity.and.dehaze",
        "layer.smartObject.replaceContents",
        "layer.smartObject.exportContents",
        "layer.smartObject.convertToLinked",
        "layer.smartObject.inspectLink",
        "layer.smartObject.relinkToFile",
        "layer.smartObject.updateModified",
        "layer.smartObject.updateAllModified",
        "layer.layer.style.blending.options",
        "layer.layer.style.drop.shadow",
        "layer.layer.style.inner.shadow",
        "layer.layer.style.outer.glow",
        "layer.layer.style.inner.glow",
        "layer.layer.style.bevel..emboss",
        "layer.layer.style.satin",
        "layer.layer.style.color.overlay",
        "layer.layer.style.gradient.overlay",
        "layer.layer.style.pattern.overlay",
        "layer.layer.style.stroke",
        "layer.layer.style.global.light",
        "layer.layer.style.scale.effects",
        "layer.contentOptions",
        "panel.layers.panelOptions",
        "panel.layers.refineMask",
        "panel.layers.maskOptions",
        "panel.history.newSnapshot",
        "panel.history.options",
        "paragraph.justification",
        "panel.properties.autoOptions",
        "panel.properties.curvesDisplay",
        "panel.properties.savePreset",
        "panel.properties.loadPreset",
        "actions.newAction",
        "actions.newSet",
        "actions.options",
        "actions.playbackOptions",
        "actions.insertMenuItem",
        "actions.insertStop",
        "actions.insertConditional",
        "actions.insertPath",
        "actions.load",
        "actions.replace",
        "actions.save",
        "actions.clear",
        "actions.reset",
        "window.workspace.new",
        "window.workspace.delete",
        "window.workspace.rename",
        "window.workspace.keyboardShortcuts",
        "help.checkForUpdates",
        "help.system.info",
        "help.about",
    ]
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn every_path_derived_id_matches_its_path() {
        let frozen: std::collections::HashSet<&str> =
            const_names().iter().map(|(_, value)| *value).collect();
        for spec in command_catalogue() {
            if spec.path.is_empty() {
                assert!(
                    spec.id.starts_with("panel.")
                        || spec.id.starts_with("actions.")
                        || spec.id.starts_with("character.")
                        || spec.id.starts_with("paragraph."),
                    "empty-path id is not a panel command: {}",
                    spec.id
                );
                continue;
            }
            if !frozen.contains(spec.id) {
                assert_eq!(
                    command_id_for_path(spec.path),
                    spec.id,
                    "path-derived id drifted for {:?}",
                    spec.path
                );
            }
        }
    }

    #[test]
    fn unknown_path_is_rejected() {
        assert!(id_for_path(&["File", "New…"]).is_some());
        assert!(id_for_path(&["File", "Not A Command"]).is_none());
    }

    #[test]
    fn modal_ids_exist_in_the_catalogue() {
        for id in modal_ids() {
            assert!(find(id).is_some(), "modal id is not in the catalogue: {id}");
        }
    }

    #[test]
    fn linked_source_commands_are_modal() {
        for id in [
            "layer.smartObject.convertToLinked",
            "layer.smartObject.inspectLink",
            "layer.smartObject.relinkToFile",
            "layer.smartObject.updateModified",
            "layer.smartObject.updateAllModified",
        ] {
            assert!(modal_ids().contains(&id), "{id}");
        }
    }

    #[test]
    fn ids_are_unique() {
        let mut seen = std::collections::HashSet::new();
        for spec in command_catalogue() {
            assert!(seen.insert(spec.id), "duplicate command id {}", spec.id);
        }
    }

    #[test]
    fn actions_panel_has_its_documented_default() {
        let spec = find("window.panels.actions").expect("actions panel row");
        assert_eq!(spec.shortcut, "F9");
    }

    #[test]
    fn default_shortcuts_are_unique() {
        let mut owners = std::collections::HashMap::new();
        for spec in command_catalogue() {
            if spec.shortcut.is_empty() {
                continue;
            }
            if let Some(previous) = owners.insert(spec.shortcut, spec.id) {
                panic!(
                    "{} is the default of both {} and {}",
                    spec.shortcut, previous, spec.id
                );
            }
        }
    }

    #[test]
    fn cs6_function_key_panels() {
        let expected = [
            ("window.panels.brushes", "F5"),
            ("window.panels.color", "F6"),
            ("window.panels.layers", "F7"),
            ("window.panels.info", "F8"),
            ("window.panels.actions", "F9"),
        ];
        for (id, shortcut) in expected {
            let spec = find(id).unwrap_or_else(|| panic!("{id} row"));
            assert_eq!(spec.shortcut, shortcut, "{id} default");
        }
    }

    #[test]
    fn proof_colors_owns_ctrl_y() {
        assert_eq!(
            find("view.proof.colors")
                .expect("proof colors row")
                .shortcut,
            "Ctrl+Y"
        );
        assert_eq!(find("edit.redo").expect("redo row").shortcut, "");
    }

    #[test]
    fn extended_only_command_ids() {
        let extended: std::collections::BTreeSet<&str> = command_catalogue()
            .iter()
            .filter(|spec| command_edition(spec.id) == Edition::Extended)
            .map(|spec| spec.id)
            .collect();
        let expected: std::collections::BTreeSet<&str> = [
            "edit.preferences.3d",
            "file.scripts.statistics",
            "image.analysis.record.measurements",
            "image.analysis.select.data.points.custom",
            "image.analysis.set.measurement.scale.custom",
            "image.analysis.set.measurement.scale.default",
            "layer.rasterize.3d",
            "layer.smart.objects.stack.mode.entropy",
            "layer.smart.objects.stack.mode.kurtosis",
            "layer.smart.objects.stack.mode.maximum",
            "layer.smart.objects.stack.mode.mean",
            "layer.smart.objects.stack.mode.median",
            "layer.smart.objects.stack.mode.minimum",
            "layer.smart.objects.stack.mode.none",
            "layer.smart.objects.stack.mode.range",
            "layer.smart.objects.stack.mode.skewness",
            "layer.smart.objects.stack.mode.standard.deviation",
            "layer.smart.objects.stack.mode.summation",
            "layer.smart.objects.stack.mode.variance",
            "view.show.3d.axis",
            "view.show.count",
            "window.panels.3d",
            "window.panels.measurement.log",
        ]
        .into_iter()
        .collect();
        assert_eq!(extended, expected);
        assert_eq!(command_edition("window.panels.timeline"), Edition::Standard);
    }

    #[test]
    fn stamp_visible_owns_ctrl_alt_shift_e() {
        assert_eq!(
            find("layer.stamp.visible")
                .expect("stamp visible row")
                .shortcut,
            "Ctrl+Alt+Shift+E"
        );
        assert_eq!(find("file.exportAs").expect("export as row").shortcut, "");
    }
}
