//! Working-profile catalogue and installed ICC discovery for Color Settings.

use pictura_codec::Profile;
use std::collections::HashSet;
use std::fs;
use std::path::{Path, PathBuf};

pub(super) const SPACE_RGB: i32 = 0;
pub(super) const SPACE_CMYK: i32 = 1;
pub(super) const SPACE_GRAY: i32 = 2;
pub(super) const SPACE_SPOT: i32 = 3;

pub(super) const RGB_DEFAULT: &str = "builtin:srgb";
pub(super) const CMYK_DEFAULT: &str = "builtin:coated-cmyk";
pub(super) const GRAY_DEFAULT: &str = "builtin:gray-gamma-2.2";
pub(super) const SPOT_DEFAULT: &str = "builtin:dot-gain-20";

const MAX_ICC_BYTES: u64 = 16 * 1024 * 1024;
const MAX_SCAN_ENTRIES: usize = 4096;

#[derive(Debug, Clone, PartialEq, Eq)]
pub(super) struct ProfileChoice {
    pub id: String,
    pub name: String,
    pub installed: bool,
    pub space: i32,
}

pub(super) fn space_default(space: i32) -> &'static str {
    match space {
        SPACE_RGB => RGB_DEFAULT,
        SPACE_CMYK => CMYK_DEFAULT,
        SPACE_GRAY => GRAY_DEFAULT,
        SPACE_SPOT => SPOT_DEFAULT,
        _ => CMYK_DEFAULT,
    }
}

fn dot_gain_percent(id: &str) -> Option<u32> {
    let value: u32 = id.strip_prefix("builtin:dot-gain-")?.parse().ok()?;
    ((10..=40).contains(&value) && value.is_multiple_of(5)).then_some(value)
}

pub(super) fn builtin_profile(id: &str) -> Option<Profile> {
    if let Some(percent) = dot_gain_percent(id) {
        return Some(Profile::dot_gain(f64::from(percent)));
    }
    Some(match id {
        "builtin:srgb" => Profile::srgb(),
        "builtin:coated-cmyk" => Profile::coated_cmyk(),
        "builtin:gray-gamma-1.8" => Profile::gray_gamma18(),
        "builtin:gray-gamma-2.2" => Profile::gray_gamma22(),
        "builtin:sgray" => Profile::s_gray(),
        _ => return None,
    })
}

pub(super) fn profile_icc(id: &str) -> Option<Vec<u8>> {
    if let Some(profile) = builtin_profile(id) {
        return Some(profile.to_icc());
    }
    let path = Path::new(id.strip_prefix("file:")?);
    let metadata = fs::metadata(path).ok()?;
    if metadata.len() == 0 || metadata.len() > MAX_ICC_BYTES {
        return None;
    }
    let bytes = fs::read(path).ok()?;
    Profile::from_icc(&bytes).ok()?;
    Some(bytes)
}

pub(super) fn profile_name(id: &str) -> Option<String> {
    if id.starts_with("builtin:") {
        return [SPACE_RGB, SPACE_CMYK, SPACE_GRAY, SPACE_SPOT]
            .into_iter()
            .flat_map(builtin_choices)
            .find(|row| row.id == id)
            .map(|row| row.name);
    }
    let path = Path::new(id.strip_prefix("file:")?);
    let metadata = fs::metadata(path).ok()?;
    if metadata.len() == 0 || metadata.len() > MAX_ICC_BYTES {
        return None;
    }
    let bytes = fs::read(path).ok()?;
    let profile = Profile::from_icc(&bytes).ok()?;
    Some(profile.description().unwrap_or_else(|| {
        path.file_stem()
            .and_then(|stem| stem.to_str())
            .unwrap_or("ICC profile")
            .to_owned()
    }))
}

pub(super) fn builtin_choices(space: i32) -> Vec<ProfileChoice> {
    let rows: &[(&str, &str)] = match space {
        SPACE_RGB => &[("builtin:srgb", "sRGB IEC61966-2.1")],
        SPACE_CMYK => &[("builtin:coated-cmyk", "Photocraft Coated CMYK")],
        SPACE_GRAY => &[
            ("builtin:gray-gamma-1.8", "Gray Gamma 1.8"),
            ("builtin:gray-gamma-2.2", "Gray Gamma 2.2"),
            ("builtin:sgray", "sGray"),
        ],
        SPACE_SPOT => &[
            ("builtin:dot-gain-10", "Dot Gain 10%"),
            ("builtin:dot-gain-15", "Dot Gain 15%"),
            ("builtin:dot-gain-20", "Dot Gain 20%"),
            ("builtin:dot-gain-25", "Dot Gain 25%"),
            ("builtin:dot-gain-30", "Dot Gain 30%"),
            ("builtin:dot-gain-35", "Dot Gain 35%"),
            ("builtin:dot-gain-40", "Dot Gain 40%"),
        ],
        _ => &[],
    };
    rows.iter()
        .map(|(id, name)| ProfileChoice {
            id: (*id).to_owned(),
            name: (*name).to_owned(),
            installed: false,
            space,
        })
        .collect()
}

fn home_dir() -> Option<PathBuf> {
    std::env::var_os("HOME")
        .filter(|value| !value.is_empty())
        .map(PathBuf::from)
}

fn xdg_data_home() -> Option<PathBuf> {
    if let Some(value) = std::env::var_os("XDG_DATA_HOME").filter(|value| !value.is_empty()) {
        return Some(PathBuf::from(value));
    }
    home_dir().map(|home| home.join(".local/share"))
}

fn xdg_data_dirs() -> Vec<PathBuf> {
    if let Some(value) = std::env::var_os("XDG_DATA_DIRS").filter(|value| !value.is_empty()) {
        let dirs: Vec<PathBuf> = std::env::split_paths(&value).collect();
        if !dirs.is_empty() {
            return dirs;
        }
    }
    vec![
        PathBuf::from("/usr/local/share"),
        PathBuf::from("/usr/share"),
    ]
}

fn state_cache_dir() -> Option<PathBuf> {
    let base = std::env::var_os("XDG_STATE_HOME")
        .filter(|value| !value.is_empty())
        .map(PathBuf::from)
        .or_else(|| home_dir().map(|home| home.join(".local/state")))?;
    Some(base.join("kooka-pictura/color-profiles"))
}

fn search_dirs() -> Vec<PathBuf> {
    let mut dirs = Vec::new();
    if let Some(data) = xdg_data_home() {
        dirs.push(data.join("color/icc"));
        dirs.push(data.join("icc"));
    }
    if let Some(home) = home_dir() {
        dirs.push(home.join(".color/icc"));
    }
    for base in xdg_data_dirs() {
        dirs.push(base.join("color/icc"));
    }
    dirs.push(PathBuf::from("/var/lib/colord/icc"));
    dirs.sort();
    dirs.dedup();
    dirs
}

fn space_matches(profile: &Profile, space: i32) -> bool {
    match space {
        SPACE_RGB => profile.is_rgb_space(),
        SPACE_CMYK => profile.is_cmyk_space(),
        SPACE_GRAY | SPACE_SPOT => profile.is_gray_space(),
        _ => false,
    }
}

fn fnv1a_with(bytes: &[u8], offset: u64) -> u64 {
    let mut hash = offset;
    for byte in bytes {
        hash ^= u64::from(*byte);
        hash = hash.wrapping_mul(0x0000_0100_0000_01b3);
    }
    hash
}

fn fnv1a(bytes: &[u8]) -> u64 {
    fnv1a_with(bytes, 0xcbf2_9ce4_8422_2325)
}

fn collect_icc_files(dir: &Path, files: &mut Vec<PathBuf>) {
    let mut stack = vec![dir.to_path_buf()];
    let mut seen_dirs = HashSet::new();
    let mut visited = 0usize;
    while let Some(current) = stack.pop() {
        let Ok(canonical) = fs::canonicalize(&current) else {
            continue;
        };
        if !seen_dirs.insert(canonical) {
            continue;
        }
        let Ok(entries) = fs::read_dir(&current) else {
            continue;
        };
        for entry in entries.flatten() {
            visited += 1;
            if visited > MAX_SCAN_ENTRIES {
                eprintln!(
                    "pictura: ICC profile scan stopped after {MAX_SCAN_ENTRIES} entries in {}",
                    dir.display()
                );
                return;
            }
            let path = entry.path();
            let Ok(metadata) = fs::metadata(&path) else {
                continue;
            };
            if metadata.is_dir() {
                stack.push(path);
            } else if metadata.is_file() {
                let is_icc = path
                    .extension()
                    .and_then(|ext| ext.to_str())
                    .is_some_and(|ext| {
                        ext.eq_ignore_ascii_case("icc") || ext.eq_ignore_ascii_case("icm")
                    });
                if is_icc {
                    files.push(path);
                }
            }
        }
    }
}

struct ScannedProfile {
    path: PathBuf,
    name: String,
    profile: Profile,
}

fn scan_installed(dirs: &[PathBuf]) -> Vec<ScannedProfile> {
    let mut files = Vec::new();
    for dir in dirs {
        collect_icc_files(dir, &mut files);
    }
    let mut seen_paths = HashSet::new();
    let mut seen_hashes = HashSet::new();
    let mut scanned = Vec::new();
    for path in files {
        let canonical = fs::canonicalize(&path).unwrap_or_else(|_| path.clone());
        if !seen_paths.insert(canonical) {
            continue;
        }
        let Ok(metadata) = fs::metadata(&path) else {
            continue;
        };
        if metadata.len() == 0 || metadata.len() > MAX_ICC_BYTES {
            continue;
        }
        let Ok(bytes) = fs::read(&path) else {
            continue;
        };
        let Ok(profile) = Profile::from_icc(&bytes) else {
            continue;
        };
        if !profile.is_bidirectional() || !seen_hashes.insert(fnv1a(&bytes)) {
            continue;
        }
        let name = profile.description().unwrap_or_else(|| {
            path.file_stem()
                .and_then(|stem| stem.to_str())
                .unwrap_or("ICC profile")
                .to_owned()
        });
        scanned.push(ScannedProfile {
            path,
            name,
            profile,
        });
    }
    scanned
}

fn sort_choices(choices: &mut [ProfileChoice]) {
    choices.sort_by(|a, b| {
        a.name
            .to_lowercase()
            .cmp(&b.name.to_lowercase())
            .then_with(|| a.id.cmp(&b.id))
    });
}

pub(super) fn installed_choices_in(space: i32, dirs: &[PathBuf]) -> Vec<ProfileChoice> {
    let mut choices: Vec<ProfileChoice> = scan_installed(dirs)
        .into_iter()
        .filter(|scanned| space_matches(&scanned.profile, space))
        .map(|scanned| ProfileChoice {
            id: format!("file:{}", scanned.path.to_string_lossy()),
            name: scanned.name,
            installed: true,
            space,
        })
        .collect();
    sort_choices(&mut choices);
    choices
}

fn installed_choices_all_in(dirs: &[PathBuf]) -> Vec<ProfileChoice> {
    let mut choices = Vec::new();
    for scanned in scan_installed(dirs) {
        for space in [SPACE_RGB, SPACE_CMYK, SPACE_GRAY, SPACE_SPOT] {
            if space_matches(&scanned.profile, space) {
                choices.push(ProfileChoice {
                    id: format!("file:{}", scanned.path.to_string_lossy()),
                    name: scanned.name.clone(),
                    installed: true,
                    space,
                });
            }
        }
    }
    choices.sort_by(|a, b| {
        a.space.cmp(&b.space).then_with(|| {
            a.name
                .to_lowercase()
                .cmp(&b.name.to_lowercase())
                .then_with(|| a.id.cmp(&b.id))
        })
    });
    choices
}

pub(super) fn installed_choices(space: i32) -> Vec<ProfileChoice> {
    installed_choices_in(space, &search_dirs())
}

pub(super) fn choices(space: i32, include_installed: bool) -> Vec<ProfileChoice> {
    if space < 0 {
        let mut out = Vec::new();
        for space in [SPACE_RGB, SPACE_CMYK, SPACE_GRAY, SPACE_SPOT] {
            out.extend(builtin_choices(space));
        }
        if include_installed {
            out.extend(installed_choices_all_in(&search_dirs()));
        }
        return out;
    }
    let mut out = builtin_choices(space);
    if include_installed {
        out.extend(installed_choices(space));
    }
    out
}

fn cache_profile(bytes: &[u8]) -> Option<String> {
    Profile::from_icc(bytes).ok()?;
    let dir = state_cache_dir()?;
    fs::create_dir_all(&dir).ok()?;
    let base = format!(
        "{:016x}{:016x}",
        fnv1a(bytes),
        fnv1a_with(bytes, 0x8422_2325_cbf2_9ce4)
    );
    let mut path = dir.join(format!("{base}.icc"));
    let mut suffix = 0u32;
    while path.exists() {
        if fs::read(&path).ok().as_deref() == Some(bytes) {
            return Some(format!("file:{}", path.to_string_lossy()));
        }
        suffix += 1;
        path = dir.join(format!("{base}-{suffix}.icc"));
    }
    fs::write(&path, bytes).ok()?;
    Some(format!("file:{}", path.to_string_lossy()))
}

pub(super) fn profile_id_for(space: i32, bytes: &[u8]) -> String {
    for choice in builtin_choices(space) {
        if builtin_profile(&choice.id).is_some_and(|profile| profile.to_icc() == bytes) {
            return choice.id;
        }
    }
    cache_profile(bytes).unwrap_or_else(|| space_default(space).to_owned())
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::time::{SystemTime, UNIX_EPOCH};

    fn temp_dir(name: &str) -> PathBuf {
        let stamp = SystemTime::now()
            .duration_since(UNIX_EPOCH)
            .unwrap()
            .as_nanos();
        let dir = std::env::temp_dir().join(format!(
            "pictura-profile-catalog-{}-{stamp}-{name}",
            std::process::id()
        ));
        fs::create_dir_all(&dir).unwrap();
        dir
    }

    fn without_b_to_a(mut icc: Vec<u8>) -> Vec<u8> {
        let count = u32::from_be_bytes(icc[128..132].try_into().unwrap()) as usize;
        let entry = (0..count)
            .map(|i| 132 + 12 * i)
            .find(|at| &icc[*at..*at + 4] == b"B2A0")
            .expect("bundled profile carries B2A0");
        icc[entry..entry + 4].copy_from_slice(b"zzzz");
        icc
    }

    #[test]
    fn installed_profiles_filter_space_and_bidirectionality() {
        let dir = temp_dir("filter");
        fs::write(dir.join("valid-cmyk.icc"), Profile::coated_cmyk().to_icc()).unwrap();
        fs::write(dir.join("wrong-space.icc"), Profile::srgb().to_icc()).unwrap();
        fs::write(
            dir.join("not-bidirectional.icc"),
            without_b_to_a(Profile::coated_cmyk().to_icc()),
        )
        .unwrap();
        fs::write(dir.join("not-an-icc.icc"), b"not a profile").unwrap();
        let rows = installed_choices_in(SPACE_CMYK, std::slice::from_ref(&dir));
        assert_eq!(rows.len(), 1, "{rows:?}");
        assert!(rows[0].installed);
        assert_eq!(rows[0].space, SPACE_CMYK);
        assert!(rows[0].id.starts_with("file:"));
        assert!(rows[0].id.ends_with("valid-cmyk.icc"));
        assert_eq!(
            rows[0].name,
            "Photocraft Coated CMYK (synthetic, 300% TAC, medium GCR)"
        );
        assert!(installed_choices_in(SPACE_GRAY, std::slice::from_ref(&dir)).is_empty());
        let all = installed_choices_all_in(std::slice::from_ref(&dir));
        assert_eq!(all.iter().filter(|row| row.space == SPACE_CMYK).count(), 1);
        fs::remove_dir_all(dir).unwrap();

        #[cfg(unix)]
        {
            use std::os::unix::fs::symlink;
            let target = temp_dir("link-target");
            fs::write(
                target.join("linked-gray.icc"),
                Profile::gray_gamma22().to_icc(),
            )
            .unwrap();
            let links = temp_dir("links");
            symlink(&target, links.join("profiles")).unwrap();
            let gray = installed_choices_in(SPACE_GRAY, std::slice::from_ref(&links));
            assert_eq!(gray.len(), 1, "{gray:?}");
            assert_eq!(gray[0].space, SPACE_GRAY);
            fs::remove_dir_all(target).unwrap();
            fs::remove_dir_all(links).unwrap();
        }
    }

    #[test]
    fn builtin_choices_cover_every_space() {
        assert_eq!(builtin_choices(SPACE_RGB).len(), 1);
        assert_eq!(builtin_choices(SPACE_CMYK)[0].id, CMYK_DEFAULT);
        assert!(builtin_choices(SPACE_GRAY)
            .iter()
            .any(|row| row.id == GRAY_DEFAULT));
        assert!(builtin_choices(SPACE_SPOT)
            .iter()
            .any(|row| row.id == SPOT_DEFAULT));
        for id in [
            RGB_DEFAULT,
            CMYK_DEFAULT,
            GRAY_DEFAULT,
            SPOT_DEFAULT,
            "builtin:gray-gamma-1.8",
            "builtin:sgray",
            "builtin:dot-gain-30",
        ] {
            assert!(profile_icc(id).is_some(), "{id}");
            assert!(profile_name(id).is_some(), "{id}");
        }
        assert!(profile_icc("builtin:dot-gain-12").is_none());
    }
}
