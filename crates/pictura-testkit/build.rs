//! Capture the static Cargo configuration shared by the profile binaries.
use std::env;
use std::path::Path;

fn main() {
    println!("cargo:rerun-if-changed=build.rs");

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
