//! Kooka Pictura's Qt-free native plug-in model.
//!
//! The crate implements the versioned C ABI from `ARCH-011` and the discovery,
//! metadata, dispatch and manager surfaces from `AUTO-012`. Dynamic libraries
//! are loaded through `libloading`; libraries are pinned for the process
//! lifetime because unloading a Rust `cdylib` with lingering TLS/statics is not
//! safe.

pub mod abi;
pub mod discovery;
pub mod dispatch;
pub mod host_api;
pub mod kind;
pub mod loader;
pub mod manager;
pub mod metadata;
pub mod registry;
pub mod sandbox;

pub use dispatch::{DispatchOutcome, SelectorRoute};
pub use host_api::HostState;
pub use kind::PluginKind;
pub use loader::{CAbiAdapter, LoadError, LoadedPlugin, Plugin};
pub use manager::{DispatchError, PluginManager};
pub use metadata::PluginMetadata;
pub use registry::{
    AboutPlugin, FormatEntry, MenuEntry, MenuModels, PluginErrorRecord, PluginRegistration,
    PluginSnapshot,
};
pub use sandbox::HostCaps;

/// Path of a compiled test fixture library (`filter`, `format`, `import`,
/// `panic`, `longname`, `network`, `oldabi`), when the build produced it.
pub fn fixture_path(name: &str) -> Option<std::path::PathBuf> {
    let directory = option_env!("PICTURA_PLUGIN_FIXTURE_DIR")?;
    let file = format!(
        "{}fixture_{}{}",
        std::env::consts::DLL_PREFIX,
        name,
        std::env::consts::DLL_SUFFIX
    );
    let path = std::path::PathBuf::from(directory).join(file);
    path.is_file().then_some(path)
}
