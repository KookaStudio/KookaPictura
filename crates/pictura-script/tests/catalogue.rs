//! Catalogue golden and frozen-id drift checks.

use pictura_script::command_catalogue::{command_catalogue, command_id_for_path, const_names};

#[test]
fn view_state_commands_match_their_ui_roles() {
    use pictura_script::command::{definition, CommandClass};
    use pictura_script::command_catalogue::{find, modal_ids};

    for id in [
        "view.200",
        "view.print.size",
        "view.extras",
        "view.lock.slices",
        "view.show.all",
        "view.show.none",
        "view.show.extraOptions",
        "view.show.target.path",
        "view.show.layer.edges",
        "view.show.grid",
        "view.show.count",
        "view.show.slices",
        "view.show.notes",
        "view.show.pixel.grid",
    ] {
        assert_eq!(
            definition(id).unwrap().class,
            CommandClass::NonRecordable,
            "{id}"
        );
    }
    assert_eq!(
        definition("view.clear.slices").unwrap().class,
        CommandClass::AppNative
    );
    assert!(modal_ids().contains(&"view.show.extraOptions"));
    assert!(modal_ids().contains(&"edit.puppet.warp"));
    assert!(find("view.align").is_none());
    assert!(find("view.align.to").is_none());
}

#[test]
fn arrange_layout_commands_are_non_recordable() {
    use pictura_script::command::{definition, CommandClass};

    for id in [
        "window.arrange.tile.all.vertically",
        "window.arrange.tile.all.horizontally",
        "window.arrange.2.up.horizontal",
        "window.arrange.2.up.vertical",
        "window.arrange.3.up.horizontal",
        "window.arrange.3.up.vertical",
        "window.arrange.3.up.stacked",
        "window.arrange.4.up",
        "window.arrange.6.up",
        "window.arrange.match.rotation",
    ] {
        assert_eq!(
            definition(id).unwrap().class,
            CommandClass::NonRecordable,
            "{id}"
        );
    }
}

#[test]
fn golden_catalogue_matches_the_captured_table() {
    let golden = include_str!("golden/catalogue.tsv");
    let rows: Vec<&str> = golden.lines().filter(|line| !line.is_empty()).collect();
    let catalogue = command_catalogue();
    assert_eq!(rows.len(), catalogue.len(), "catalogue row count drifted");
    for (index, (line, spec)) in rows.iter().zip(catalogue).enumerate() {
        let fields: Vec<&str> = line.split('\t').collect();
        assert_eq!(fields.len(), 6, "malformed golden row {index}");
        assert_eq!(fields[0], spec.id, "id drifted at row {index}");
        assert_eq!(
            fields[1],
            spec.path.join("/"),
            "path drifted at row {index}"
        );
        assert_eq!(fields[2], spec.label, "label drifted at row {index}");
        assert_eq!(fields[3], spec.shortcut, "shortcut drifted at row {index}");
        assert_eq!(
            fields[4] == "1",
            spec.implemented,
            "implemented drifted at row {index}"
        );
        assert_eq!(
            fields[5] == "1",
            spec.checkable,
            "checkable drifted at row {index}"
        );
    }
}

#[test]
fn golden_const_names_match_the_captured_ids() {
    let golden = include_str!("golden/const_names.tsv");
    let expected: Vec<(&str, &str)> = golden
        .lines()
        .filter(|line| !line.is_empty())
        .map(|line| {
            let (name, value) = line.split_once('\t').expect("name<TAB>value");
            (name, value)
        })
        .collect();
    assert_eq!(const_names(), expected.as_slice());
}

#[test]
fn cr_id_drift() {
    let path =
        std::path::Path::new(env!("CARGO_MANIFEST_DIR")).join("../pictura-app/cpp/command_ids.h");
    let header = std::fs::read_to_string(&path).unwrap_or_else(|err| {
        panic!(
            "cannot read {} ({err}); generate command_ids.h from const_names()",
            path.display()
        )
    });
    let mut parsed = Vec::new();
    for line in header.lines() {
        let Some(rest) = line.trim().strip_prefix("inline constexpr char ") else {
            continue;
        };
        let Some((name, rest)) = rest.split_once("[] = \"") else {
            continue;
        };
        let Some((value, _)) = rest.split_once('"') else {
            continue;
        };
        parsed.push((name, value));
    }
    assert_eq!(
        parsed.as_slice(),
        const_names(),
        "the checked-in command_ids.h differs from the Rust catalogue"
    );
}

#[test]
fn every_implemented_command_is_classified() {
    assert!(
        pictura_script::command::coverage_gaps().is_empty(),
        "unclassified implemented commands: {:?}",
        pictura_script::command::coverage_gaps()
    );
}

#[test]
fn every_wired_filter_has_a_definition() {
    let mut wired: Vec<String> = pictura_filters::catalogue::all()
        .filter(|row| row.menu)
        .map(|row| command_id_for_path(row.path))
        .collect();
    wired.push("filter.filter.gallery".to_string());
    assert!(
        wired.len() > 100,
        "collected only {} wired filters",
        wired.len()
    );
    for id in &wired {
        assert!(
            pictura_script::command::definition(id).is_some(),
            "wired filter '{id}' has no command definition"
        );
    }
    assert!(
        pictura_script::command::definition("filter.extract").is_none(),
        "unwired filter 'filter.extract' must stay unimplemented"
    );
}

#[test]
fn default_catalogue_shape_is_stable() {
    let catalogue = command_catalogue();
    let implemented = include_str!("golden/catalogue.tsv")
        .lines()
        .filter(|line| line.split('\t').nth(4) == Some("1"))
        .count();
    let names = include_str!("golden/const_names.tsv")
        .lines()
        .filter(|line| !line.is_empty())
        .count();
    assert_eq!(catalogue.len(), 734);
    assert_eq!(
        catalogue.iter().filter(|spec| spec.implemented).count(),
        implemented
    );
    assert_eq!(const_names().len(), names);
}

#[test]
fn every_command_has_a_shortcut_editor_category() {
    for spec in command_catalogue() {
        if spec.path.is_empty() {
            assert!(
                spec.id.starts_with("panel.")
                    || spec.id.starts_with("actions.")
                    || spec.id.starts_with("character.")
                    || spec.id.starts_with("paragraph."),
                "uncategorized panel command: {}",
                spec.id
            );
            assert!(
                !spec.label.is_empty(),
                "empty panel command label: {}",
                spec.id
            );
            continue;
        }
        assert!(spec.path.len() >= 2, "uncategorized command: {}", spec.id);
        assert!(
            spec.path.iter().all(|part| !part.is_empty()),
            "empty command category or label: {}",
            spec.id
        );
    }
}

// Layer > New Adjustment Layer runs the New Layer dialog, so the control server
// must refuse to dispatch every one of its entries.
#[test]
fn adjustment_layer_commands_are_modal() {
    let entries: Vec<&str> = pictura_script::command_catalogue::command_catalogue()
        .iter()
        .filter(|spec| spec.id.starts_with("layer.new.adjustment.layer."))
        .map(|spec| spec.id)
        .collect();
    assert_eq!(entries.len(), 18);
    assert!(entries.contains(&"layer.new.adjustment.layer.clarity.and.dehaze"));
    for id in entries {
        assert!(
            pictura_script::command_catalogue::modal_ids().contains(&id),
            "{id} is not modal"
        );
    }
}
