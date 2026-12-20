use std::env;
use std::fs;
use std::path::PathBuf;
use std::process::Command;

struct Fixture {
    name: &'static str,
    id: &'static str,
    display_name: &'static str,
    category: &'static str,
    version: &'static str,
    major: u32,
    wanted: u64,
    behaviour: &'static str,
}

const FIXTURES: &[Fixture] = &[
    Fixture {
        name: "filter",
        id: "org.pictura.test.filter",
        display_name: "Fixture Filter",
        category: "Fixture",
        version: "1.0.0",
        major: 1,
        wanted: 1 | 64 | 128,
        behaviour: "filter",
    },
    Fixture {
        name: "format",
        id: "org.pictura.test.fixfmt",
        display_name: "Fixture Format",
        category: "Fixture",
        version: "1.0.0",
        major: 1,
        wanted: 8 | 16,
        behaviour: "format",
    },
    Fixture {
        name: "import",
        id: "org.pictura.test.import",
        display_name: "Fixture Import",
        category: "Fixture",
        version: "1.0.0",
        major: 1,
        wanted: 2,
        behaviour: "import",
    },
    Fixture {
        name: "panic",
        id: "org.pictura.test.panic",
        display_name: "Fixture Panic",
        category: "Fixture",
        version: "1.0.0",
        major: 1,
        wanted: 1 | 64 | 128,
        behaviour: "panic",
    },
    Fixture {
        name: "longname",
        id: "org.pictura.test.longname",
        display_name:
            "Fixture Filter With A Name That Is Deliberately Longer Than Forty Seven Bytes",
        category: "Fixture",
        version: "1.0.0",
        major: 1,
        wanted: 1 | 64 | 128,
        behaviour: "filter",
    },
    Fixture {
        name: "network",
        id: "org.pictura.test.network",
        display_name: "Fixture Network",
        category: "Fixture",
        version: "1.0.0",
        major: 1,
        wanted: 1 | 1024,
        behaviour: "network",
    },
    Fixture {
        name: "initcap",
        id: "org.pictura.test.initcap",
        display_name: "Fixture Init Cap",
        category: "Fixture",
        version: "1.0.0",
        major: 1,
        wanted: 1 | 1024,
        behaviour: "initcap",
    },
    Fixture {
        name: "oldabi",
        id: "org.pictura.test.oldabi",
        display_name: "Fixture Old ABI",
        category: "Fixture",
        version: "2.0.0",
        major: 2,
        wanted: 1 | 64 | 128,
        behaviour: "filter",
    },
];

fn main() {
    println!("cargo:rerun-if-changed=tests/fixtures/plugin_body.rs");
    let out_dir = PathBuf::from(env::var("OUT_DIR").expect("OUT_DIR"));
    let fixture_dir = out_dir.join("fixtures");
    fs::create_dir_all(&fixture_dir).expect("create fixture directory");
    let rustc = env::var("RUSTC").unwrap_or_else(|_| "rustc".to_string());
    let body = fs::read_to_string("tests/fixtures/plugin_body.rs").expect("read fixture source");
    for fixture in FIXTURES {
        let source = format!(
            "const FIXTURE_ID: &str = {:?};\n\
             const FIXTURE_NAME: &str = {:?};\n\
             const FIXTURE_CATEGORY: &str = {:?};\n\
             const FIXTURE_VERSION: &str = {:?};\n\
             const FIXTURE_ABI_MAJOR: u32 = {};\n\
             const FIXTURE_WANTED_CAPS: u64 = {};\n\
             const FIXTURE_BEHAVIOUR: &str = {:?};\n{}",
            fixture.id,
            fixture.display_name,
            fixture.category,
            fixture.version,
            fixture.major,
            fixture.wanted,
            fixture.behaviour,
            body
        );
        let source_path = out_dir.join(format!("fixture_{}.rs", fixture.name));
        fs::write(&source_path, source).expect("write fixture source");
        let library = fixture_dir.join(format!(
            "{}fixture_{}{}",
            env::consts::DLL_PREFIX,
            fixture.name,
            env::consts::DLL_SUFFIX
        ));
        let output = Command::new(&rustc)
            .arg("--edition=2021")
            .arg("--crate-type=cdylib")
            .arg("--crate-name")
            .arg(format!("fixture_{}", fixture.name))
            .arg("-C")
            .arg("opt-level=0")
            .arg("-C")
            .arg("debuginfo=0")
            .arg("-o")
            .arg(&library)
            .arg(&source_path)
            .output()
            .expect("run rustc for fixture");
        if !output.status.success() {
            panic!(
                "fixture {} failed to compile:\n{}",
                fixture.name,
                String::from_utf8_lossy(&output.stderr)
            );
        }
    }
    println!(
        "cargo:rustc-env=PICTURA_PLUGIN_FIXTURE_DIR={}",
        fixture_dir.display()
    );
}
