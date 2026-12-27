//! Capture provenance for the test binaries, even if they later run elsewhere.
use std::env;
use std::path::Path;
use std::process::Command;

fn git(args: &[&str]) -> Option<String> {
    let output = Command::new("git")
        .args(args)
        .env("GIT_OPTIONAL_LOCKS", "0")
        .output()
        .ok()?;
    output
        .status
        .success()
        .then(|| String::from_utf8_lossy(&output.stdout).trim().to_owned())
}

fn revision() -> Option<String> {
    let root = Path::new("../..").canonicalize().ok()?;
    if !root.join(".git").exists() {
        return None;
    }
    let head = git(&["rev-parse", "--verify", "HEAD"])?;
    let branch = git(&["symbolic-ref", "-q", "HEAD"]);
    for name in ["HEAD", "index", "packed-refs"]
        .into_iter()
        .chain(branch.as_deref())
    {
        let path = git(&["rev-parse", "--git-path", name])?;
        if Path::new(&path).exists() {
            println!("cargo:rerun-if-changed={path}");
        }
    }
    let state = match git(&["status", "--porcelain=v1", "--untracked-files=normal"]) {
        Some(status) if status.is_empty() => "clean",
        Some(_) => "dirty",
        None => "unknown",
    };
    Some(format!("{head}-{state}"))
}

fn main() {
    for source in ["../../crates", "../../Cargo.toml", "../../Cargo.lock"] {
        println!("cargo:rerun-if-changed={source}");
    }
    let revision = revision().unwrap_or_else(|| "unknown".into());
    println!("cargo:rustc-env=COLD_REVISION={revision}");

    // OUT_DIR ends in <profile>/build/<package-hash>/out. PROFILE alone
    // describes the inherited profile and loses names such as dev-app.
    let out = env::var_os("OUT_DIR").unwrap();
    let profile = Path::new(&out)
        .ancestors()
        .nth(3)
        .and_then(Path::file_name)
        .and_then(|name| name.to_str())
        .unwrap_or("unknown");
    let target = env::var("TARGET").unwrap();
    let opt = env::var("OPT_LEVEL").unwrap();
    let debug = env::var("DEBUG").unwrap();
    println!("cargo:rustc-env=COLD_BUILD={profile}-{target}-testkit-opt{opt}-debug{debug}");
}
