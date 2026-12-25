use super::shader::{mode_id, BLEND_ROUTES, GPU_MODES, SHADER};
use pictura_core::BlendMode;

fn dispatch_mismatch(source: &str) -> Option<(&'static str, Vec<u32>, Vec<u32>)> {
    for route in ["sep", "blend"] {
        let (_, function) = source.split_once(&format!("fn {route}(")).unwrap();
        let (body, _) = function.split_once("\n}").unwrap();
        assert!(!body.contains("/*"), "block comments can hide WGSL cases");
        let mut actual = Vec::<u32>::new();
        for line in body.lines() {
            let code = line.split("//").next().unwrap().trim();
            for case in code.split("case").skip(1) {
                let (label, _) = case.split_once(':').unwrap();
                actual.push(label.trim().strip_suffix('u').unwrap().parse().unwrap());
            }
        }
        let mut expected: Vec<_> = BLEND_ROUTES
            .iter()
            .filter(|&&(_, name)| name == route)
            .map(|&(mode, _)| mode_id(mode))
            .collect();
        expected.sort_unstable();
        actual.sort_unstable();
        if expected != actual {
            return Some((route, expected, actual));
        }
    }
    None
}

#[test]
fn blend_shader_matches_rust_dispatch() {
    assert_eq!(dispatch_mismatch(SHADER), None);
}

#[test]
fn blend_scan_rejects_missing_cases() {
    for mode in [BlendMode::Normal, BlendMode::Hue] {
        let id = mode_id(mode);
        let marker = format!("case {id}u:");
        let line = SHADER.lines().find(|line| line.contains(&marker)).unwrap();
        let broken = SHADER.replacen(line, "", 1);
        let (_, expected, actual) = dispatch_mismatch(&broken).unwrap();
        assert!(expected.contains(&id));
        assert!(!actual.contains(&id));
    }
}

#[test]
fn blend_scan_rejects_invalid_cases() {
    let duplicate = SHADER.replacen("case 2u:", "case 1u: { return cs; } case 2u:", 1);
    let unknown = SHADER.replacen("case 2u:", "case 99u: { return cs; } case 2u:", 1);
    let swapped = SHADER
        .replacen("case 2u:", "case swap:", 1)
        .replacen("case 23u:", "case 2u:", 1)
        .replacen("case swap:", "case 23u:", 1);
    for broken in [duplicate, unknown, swapped] {
        assert!(dispatch_mismatch(&broken).is_some());
    }
}

#[test]
fn gpu_blend_inventory_is_canonical() {
    let ids: Vec<_> = GPU_MODES.iter().copied().map(mode_id).collect();
    assert_eq!(ids, (1..=26).collect::<Vec<_>>());
    assert_eq!(GPU_MODES[0], BlendMode::Normal);
    assert!(!GPU_MODES.contains(&BlendMode::PassThrough));
    assert!(!GPU_MODES.contains(&BlendMode::Dissolve));
    assert_eq!(mode_id(BlendMode::PassThrough), mode_id(BlendMode::Normal));
    assert_eq!(mode_id(BlendMode::Dissolve), 0);
}
