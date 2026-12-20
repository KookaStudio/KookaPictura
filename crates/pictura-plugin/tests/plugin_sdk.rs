use std::collections::BTreeSet;
use std::ffi::c_void;
use std::fs;
use std::path::{Path, PathBuf};
use std::sync::atomic::{AtomicU64, Ordering};

use pictura_plugin::abi::*;
use pictura_plugin::discovery::ADOBE_UNSUPPORTED_MESSAGE;
use pictura_plugin::dispatch::{dispatch_format_io, FormatIo, SelectorRoute};
use pictura_plugin::loader::{Plugin, ProcessOutcome, ProcessRequest};
use pictura_plugin::metadata::{PluginMetadata, NAME_MAX_BYTES};
use pictura_plugin::{
    DispatchError, HostCaps, PluginKind, PluginManager, PluginRegistration, PluginSnapshot,
};

struct TempDir {
    path: PathBuf,
}

impl TempDir {
    fn new(label: &str) -> Self {
        static NEXT: AtomicU64 = AtomicU64::new(0);
        let path = std::env::temp_dir().join(format!(
            "pictura-plugin-test-{}-{}-{}",
            std::process::id(),
            label,
            NEXT.fetch_add(1, Ordering::Relaxed)
        ));
        fs::create_dir_all(&path).expect("create temp dir");
        Self { path }
    }

    fn path(&self) -> &Path {
        &self.path
    }
}

impl Drop for TempDir {
    fn drop(&mut self) {
        let _ = fs::remove_dir_all(&self.path);
    }
}

fn library_name(name: &str) -> String {
    format!("{}{}", name, std::env::consts::DLL_SUFFIX)
}

fn copy_fixture(fixture: &str, dir: &Path, name: &str) -> PathBuf {
    let source = pictura_plugin::fixture_path(fixture)
        .unwrap_or_else(|| panic!("fixture {fixture} missing"));
    let target = dir.join(library_name(name));
    fs::copy(&source, &target).expect("copy fixture");
    target
}

fn manager_for(dir: &Path, additional: Option<&Path>) -> PluginManager {
    let mut manager = PluginManager::new(HostCaps::default());
    manager.load_directories(Some(dir), additional, &BTreeSet::new());
    manager
}

fn filter_plugin(manager: &mut PluginManager) -> (u64, u64) {
    let doc = manager.host_mut().add_document(8, 8);
    let layer = manager
        .host()
        .first_layer(doc)
        .expect("document has a layer");
    (doc, layer)
}

fn snapshot_plugin<'a>(snapshot: &'a PluginSnapshot, id: &str) -> &'a PluginRegistration {
    snapshot
        .plugins
        .iter()
        .find(|plugin| plugin.id == id)
        .unwrap_or_else(|| panic!("missing plugin {id}"))
}

#[test]
fn discovery_suppresses_tilde_files_and_folders() {
    let dir = TempDir::new("tilde");
    copy_fixture("filter", dir.path(), "normal");
    copy_fixture("filter", dir.path(), "~skip");
    let skipped_folder = dir.path().join("~folder");
    fs::create_dir(&skipped_folder).unwrap();
    copy_fixture("filter", &skipped_folder, "inside");
    let manager = manager_for(dir.path(), None);
    let plugins = manager.plugins();
    assert_eq!(plugins.len(), 1);
    assert_eq!(plugins[0].id, "org.pictura.test.filter");
    assert!(manager.errors().is_empty());
}

#[test]
fn discovery_loads_additional_folder() {
    let base = TempDir::new("base");
    let additional = TempDir::new("additional");
    copy_fixture("filter", additional.path(), "filter");
    let manager = manager_for(base.path(), Some(additional.path()));
    assert_eq!(manager.plugins().len(), 1);
    let mut next_launch = PluginManager::new(HostCaps::default());
    next_launch.load_directories(Some(base.path()), Some(additional.path()), &BTreeSet::new());
    assert_eq!(next_launch.plugins().len(), 1);
    assert_eq!(next_launch.plugins()[0].id, "org.pictura.test.filter");
}

#[test]
fn discovery_reports_adobe_binary() {
    let dir = TempDir::new("adobe");
    let extension = format!("8{}", "bf");
    fs::write(
        dir.path().join(format!("stock.{extension}")),
        b"not a real plug-in",
    )
    .unwrap();
    let manager = manager_for(dir.path(), None);
    assert!(manager.plugins().is_empty());
    assert!(manager
        .errors()
        .iter()
        .any(|error| error.message == ADOBE_UNSUPPORTED_MESSAGE));
}

#[test]
fn duplicate_plugin_id_first_wins() {
    let dir = TempDir::new("duplicate");
    copy_fixture("filter", dir.path(), "a_filter");
    copy_fixture("filter", dir.path(), "z_filter");
    let manager = manager_for(dir.path(), None);
    let plugins = manager.plugins();
    assert_eq!(plugins.len(), 1);
    assert!(plugins[0].source_path.ends_with(&library_name("a_filter")));
    assert!(manager
        .errors()
        .iter()
        .any(|error| error.message.contains("duplicate plug-in id")));
}

#[test]
fn non_pictura_binary_is_skipped() {
    let dir = TempDir::new("junk");
    fs::write(dir.path().join(library_name("junk")), b"not a library").unwrap();
    let manager = manager_for(dir.path(), None);
    assert!(manager.plugins().is_empty());
    assert!(manager.errors().is_empty());
}

#[test]
fn loader_refuses_major_version_mismatch() {
    let dir = TempDir::new("oldabi");
    copy_fixture("oldabi", dir.path(), "oldabi");
    let manager = manager_for(dir.path(), None);
    assert!(manager.plugins().is_empty());
    assert!(manager
        .errors()
        .iter()
        .any(|error| error.message.contains("ABI major mismatch")));
}

#[test]
fn capability_negotiation_denies_network() {
    let dir = TempDir::new("network");
    copy_fixture("network", dir.path(), "network");
    let mut manager = manager_for(dir.path(), None);
    let snapshot = manager.snapshot();
    let plugin = snapshot_plugin(&snapshot, "org.pictura.test.network");
    assert_eq!(plugin.wanted_caps & OP_CAP_NETWORK, OP_CAP_NETWORK);
    assert_eq!(plugin.granted_caps & OP_CAP_NETWORK, 0);
    assert_eq!(plugin.granted_caps & OP_CAP_FILTER, OP_CAP_FILTER);
    let (doc, layer) = filter_plugin(&mut manager);
    let error = manager
        .dispatch_filter(
            "org.pictura.test.network",
            doc,
            layer,
            OpRect::new(0, 0, 1, 1),
        )
        .expect_err("network plug-in has no pixel capability");
    assert_eq!(error.status(), OP_ERR_CAPABILITY);
    assert!(matches!(error, DispatchError::CapabilityDenied(_)));
}

#[test]
fn init_enforces_granted_capabilities() {
    let dir = TempDir::new("initcap");
    copy_fixture("initcap", dir.path(), "initcap");
    let manager = manager_for(dir.path(), None);
    assert!(manager.errors().is_empty());
    let plugins = manager.plugins();
    assert_eq!(plugins.len(), 1);
    assert_eq!(plugins[0].id, "org.pictura.test.initcap");
    assert_eq!(plugins[0].granted_caps & OP_CAP_NETWORK, 0);
    assert_eq!(plugins[0].granted_caps & OP_CAP_FILTER, OP_CAP_FILTER);
}

#[test]
fn panic_in_process_disables_plugin() {
    let dir = TempDir::new("panic");
    copy_fixture("panic", dir.path(), "panic");
    let mut manager = manager_for(dir.path(), None);
    let (doc, layer) = filter_plugin(&mut manager);
    let before = manager
        .host()
        .layer_pixels(doc, layer)
        .expect("layer pixels")
        .to_vec();
    let error = manager
        .dispatch_filter(
            "org.pictura.test.panic",
            doc,
            layer,
            OpRect::new(0, 0, 2, 2),
        )
        .expect_err("panic plug-in must fail");
    assert_eq!(error.status(), OP_ERR_PANIC);
    let snapshot = manager.snapshot();
    let plugin = snapshot_plugin(&snapshot, "org.pictura.test.panic");
    assert!(!plugin.enabled);
    assert!(manager
        .errors()
        .iter()
        .any(|error| error.message.contains("panicked")));
    let second = manager
        .dispatch_filter(
            "org.pictura.test.panic",
            doc,
            layer,
            OpRect::new(0, 0, 1, 1),
        )
        .expect_err("disabled plug-in is refused");
    assert!(matches!(second, DispatchError::Disabled(_)));
    assert_eq!(
        manager.host().layer_pixels(doc, layer).unwrap(),
        before.as_slice()
    );
}

#[test]
fn long_name_is_truncated_with_warning() {
    let dir = TempDir::new("longname");
    copy_fixture("longname", dir.path(), "longname");
    let manager = manager_for(dir.path(), None);
    let snapshot = manager.snapshot();
    let plugin = snapshot_plugin(&snapshot, "org.pictura.test.longname");
    assert!(plugin.name.len() <= NAME_MAX_BYTES);
    assert!(!plugin.name.is_empty());
    assert!(plugin
        .warnings
        .iter()
        .any(|warning| warning.contains("truncated")));
    assert!(snapshot
        .warnings
        .iter()
        .any(|warning| warning.contains("truncated")));
    let entry = snapshot
        .menus
        .filter
        .iter()
        .find(|entry| entry.plugin_id == "org.pictura.test.longname")
        .expect("filter menu entry");
    assert_eq!(entry.label, plugin.name);
}

#[test]
fn filter_menu_and_dispatch_sequence() {
    let dir = TempDir::new("filter");
    copy_fixture("filter", dir.path(), "filter");
    let mut manager = manager_for(dir.path(), None);
    let snapshot = manager.snapshot();
    let entry = snapshot
        .menus
        .filter
        .iter()
        .find(|entry| entry.plugin_id == "org.pictura.test.filter")
        .expect("filter menu entry");
    assert_eq!(
        entry.path,
        vec![
            "Filter".to_owned(),
            "Fixture".to_owned(),
            "Fixture Filter".to_owned()
        ]
    );
    let (doc, layer) = filter_plugin(&mut manager);
    let outcome = manager
        .dispatch_filter(
            "org.pictura.test.filter",
            doc,
            layer,
            OpRect::new(0, 0, 2, 2),
        )
        .expect("filter dispatch");
    assert_eq!(
        outcome.selectors,
        vec![
            OP_SEL_FILTER_PREPARE,
            OP_SEL_FILTER_START,
            OP_SEL_FILTER_CONTINUE,
            OP_SEL_FILTER_FINISH
        ]
    );
    let logs = manager.take_logs();
    for selector in [
        OP_SEL_FILTER_PREPARE,
        OP_SEL_FILTER_START,
        OP_SEL_FILTER_CONTINUE,
        OP_SEL_FILTER_FINISH,
    ] {
        assert!(logs
            .iter()
            .any(|line| line == &format!("selector:{selector}")));
    }
}

#[test]
fn filter_overflow_routes_to_other() {
    let dir = TempDir::new("overflow");
    copy_fixture("filter", dir.path(), "a_filter");
    copy_fixture("longname", dir.path(), "b_longname");
    let manager = manager_for(dir.path(), None);
    let menus = manager.menu_models_with_limit(1);
    assert_eq!(menus.filter.len(), 2);
    assert_eq!(menus.filter[0].path[1], "Fixture");
    assert_eq!(menus.filter[1].path[0], "Filter");
    assert_eq!(menus.filter[1].path[1], "Other");
}

#[test]
fn format_plugin_menu_and_round_trip() {
    let dir = TempDir::new("format");
    copy_fixture("format", dir.path(), "format");
    let manager = manager_for(dir.path(), None);
    let menus = manager.menu_models();
    let entry = menus
        .formats
        .iter()
        .find(|entry| entry.plugin_id == "org.pictura.test.format")
        .or_else(|| {
            menus
                .formats
                .iter()
                .find(|entry| entry.plugin_id == "org.pictura.test.fixfmt")
        })
        .expect("format menu entry");
    assert_eq!(entry.extension, "fixfmt");
    assert!(entry.label.contains("Fixture Format"));

    let metadata = PluginMetadata::parse(
        "org.pictura.test.fixfmt",
        "Fixture Format",
        "Fixture",
        "1.0.0",
    )
    .unwrap()
    .metadata;
    let mut plugin = MemoryFormatPlugin::new(metadata);
    let mut write = vec![0u8; 16];
    let mut write_io = FormatIo::new(&mut write);
    let written = dispatch_format_io(&mut plugin, SelectorRoute::FormatWrite, 1, 1, &mut write_io);
    assert!(written.is_ok());
    assert_eq!(
        written.selectors,
        vec![
            OP_SEL_FORMAT_WRITE_PREPARE,
            OP_SEL_FORMAT_WRITE_START,
            OP_SEL_FORMAT_WRITE_CONTINUE,
            OP_SEL_FORMAT_WRITE_FINISH
        ]
    );
    assert_eq!(write_io.len, 4);
    let mut read = write[..4].to_vec();
    let mut read_io = FormatIo::new(&mut read);
    read_io.len = 4;
    let read_outcome =
        dispatch_format_io(&mut plugin, SelectorRoute::FormatRead, 1, 1, &mut read_io);
    assert!(read_outcome.is_ok());
    assert_eq!(
        read_outcome.selectors,
        vec![
            OP_SEL_FORMAT_READ_PREPARE,
            OP_SEL_FORMAT_READ_START,
            OP_SEL_FORMAT_READ_CONTINUE,
            OP_SEL_FORMAT_READ_FINISH
        ]
    );
    let decoded = plugin.read_back.clone().expect("read wrote bytes");
    assert_eq!(decoded, write[..4].to_vec());
    assert_eq!(decoded, vec![10, 20, 30, 40]);
}

struct MemoryFormatPlugin {
    metadata: PluginMetadata,
    read_back: Option<Vec<u8>>,
}

impl MemoryFormatPlugin {
    fn new(metadata: PluginMetadata) -> Self {
        Self {
            metadata,
            read_back: None,
        }
    }
}

impl Plugin for MemoryFormatPlugin {
    fn metadata(&self) -> &PluginMetadata {
        &self.metadata
    }

    fn kind(&self) -> PluginKind {
        PluginKind::Format
    }

    fn granted_caps(&self) -> u64 {
        OP_CAP_FORMAT_READ | OP_CAP_FORMAT_WRITE
    }

    fn process(&mut self, request: &ProcessRequest) -> ProcessOutcome {
        if request.params.is_null() {
            return ProcessOutcome::error(OP_ERR_INVALID_ARG, "missing format buffer");
        }
        let io = unsafe { &mut *(request.params as *mut FormatIo) };
        match request.selector {
            OP_SEL_FORMAT_WRITE_START => {
                if io.capacity < 4 || io.data.is_null() {
                    return ProcessOutcome::error(OP_ERR_INVALID_ARG, "buffer too small");
                }
                unsafe {
                    std::ptr::copy_nonoverlapping([10u8, 20, 30, 40].as_ptr(), io.data, 4);
                }
                io.len = 4;
                ProcessOutcome::ok(OP_RESULT_NEEDS_ANOTHER_PASS)
            }
            OP_SEL_FORMAT_WRITE_CONTINUE => ProcessOutcome::ok(0),
            OP_SEL_FORMAT_READ_START => {
                if io.len > io.capacity || io.data.is_null() {
                    return ProcessOutcome::error(OP_ERR_INVALID_ARG, "invalid input");
                }
                let input = unsafe { std::slice::from_raw_parts(io.data, io.len) }.to_vec();
                self.read_back = Some(input);
                ProcessOutcome::ok(OP_RESULT_NEEDS_ANOTHER_PASS)
            }
            OP_SEL_FORMAT_READ_CONTINUE => ProcessOutcome::ok(0),
            _ => ProcessOutcome::ok(0),
        }
    }

    fn shutdown(&mut self) {}
}

#[test]
fn import_plugin_menu_route() {
    let dir = TempDir::new("import");
    copy_fixture("import", dir.path(), "import");
    let mut manager = manager_for(dir.path(), None);
    let menus = manager.menu_models();
    let entry = menus
        .import
        .iter()
        .find(|entry| entry.plugin_id == "org.pictura.test.import")
        .expect("import menu entry");
    assert_eq!(
        entry.path,
        vec![
            "File".to_owned(),
            "Import".to_owned(),
            "Fixture Import".to_owned()
        ]
    );
    let (doc, layer) = filter_plugin(&mut manager);
    let outcome = manager
        .dispatch(
            "org.pictura.test.import",
            SelectorRoute::Import,
            doc,
            layer,
            OpRect::new(0, 0, 1, 1),
        )
        .expect("import dispatch");
    assert_eq!(outcome.selectors, vec![OP_SEL_IMPORT]);
}

#[test]
fn empty_and_one_pixel_roi() {
    let dir = TempDir::new("roi");
    copy_fixture("filter", dir.path(), "filter");
    let mut manager = manager_for(dir.path(), None);
    let (doc, layer) = filter_plugin(&mut manager);
    manager.take_logs();
    let empty = manager
        .dispatch_filter(
            "org.pictura.test.filter",
            doc,
            layer,
            OpRect::new(0, 0, 0, 4),
        )
        .expect_err("zero-width ROI is rejected");
    assert_eq!(empty.status(), OP_ERR_INVALID_ARG);
    assert_eq!(empty.outcome().unwrap().selectors.len(), 0);
    assert!(manager.take_logs().is_empty());
    let one = manager
        .dispatch_filter(
            "org.pictura.test.filter",
            doc,
            layer,
            OpRect::new(0, 0, 1, 1),
        )
        .expect("one pixel ROI succeeds");
    assert_eq!(
        one.selectors,
        vec![
            OP_SEL_FILTER_PREPARE,
            OP_SEL_FILTER_START,
            OP_SEL_FILTER_CONTINUE,
            OP_SEL_FILTER_FINISH
        ]
    );
}

#[test]
fn host_api_pixel_and_undo_contract() {
    let mut state = pictura_plugin::HostState::new(HostCaps::default());
    let doc = state.add_document(2, 2);
    let layer = state.first_layer(doc).unwrap();
    let api = state.host_api();
    let mut out: *mut c_void = std::ptr::null_mut();
    let mut len = 0usize;
    let mut row_bytes = 0usize;
    let mut format = 0u32;
    let status = unsafe {
        (api.doc_get_pixels.unwrap())(
            api.host_ctx,
            doc,
            layer,
            OpRect::new(0, 0, 1, 1),
            &mut out,
            &mut len,
            &mut row_bytes,
            &mut format,
        )
    };
    assert_eq!(status, OP_OK);
    assert_eq!((len, row_bytes, format), (4, 4, OP_FORMAT_RGBA8));
    let initial = unsafe { std::slice::from_raw_parts(out as *const u8, len) }.to_vec();
    assert_eq!(initial, vec![255, 255, 255, 255]);
    let replacement = [1u8, 2, 3, 4];
    let status = unsafe {
        (api.doc_commit_pixels.unwrap())(
            api.host_ctx,
            doc,
            layer,
            OpRect::new(0, 0, 1, 1),
            replacement.as_ptr() as *const c_void,
            replacement.len(),
            4,
            OP_FORMAT_RGBA8,
        )
    };
    assert_eq!(status, OP_OK);
    assert_eq!(&state.layer_pixels(doc, layer).unwrap()[..4], &replacement);
    assert_eq!(
        unsafe { (api.undo_begin.unwrap())(api.host_ctx, OpStr::from_str("plug-in op")) },
        OP_OK
    );
    let changed = [9u8, 9, 9, 9];
    assert_eq!(
        unsafe {
            (api.doc_commit_pixels.unwrap())(
                api.host_ctx,
                doc,
                layer,
                OpRect::new(0, 0, 1, 1),
                changed.as_ptr() as *const c_void,
                changed.len(),
                4,
                OP_FORMAT_RGBA8,
            )
        },
        OP_OK
    );
    assert_eq!(unsafe { (api.undo_abort.unwrap())(api.host_ctx) }, OP_OK);
    assert_eq!(&state.layer_pixels(doc, layer).unwrap()[..4], &replacement);
    let allocated = unsafe { (api.alloc_buffer.unwrap())(api.host_ctx, 16) };
    assert!(!allocated.is_null());
    unsafe { (api.free_buffer.unwrap())(api.host_ctx, allocated) };
    unsafe { (api.free_buffer.unwrap())(api.host_ctx, out) };
    assert_eq!(state.buffer_count(), 0);
}

#[test]
fn disabled_plugin_is_hidden_and_blocked() {
    let dir = TempDir::new("disabled");
    copy_fixture("filter", dir.path(), "filter");
    let mut disabled = BTreeSet::new();
    disabled.insert("org.pictura.test.filter".to_owned());
    let mut manager = PluginManager::new(HostCaps::default());
    manager.load_directories(Some(dir.path()), None, &disabled);
    let snapshot = manager.snapshot();
    let plugin = snapshot_plugin(&snapshot, "org.pictura.test.filter");
    assert!(!plugin.enabled);
    assert!(snapshot.menus.filter.is_empty());
    let (doc, layer) = filter_plugin(&mut manager);
    let error = manager
        .dispatch_filter(
            "org.pictura.test.filter",
            doc,
            layer,
            OpRect::new(0, 0, 1, 1),
        )
        .expect_err("disabled plug-in is blocked");
    assert!(matches!(error, DispatchError::Disabled(_)));
    assert!(manager.set_enabled("org.pictura.test.filter", true));
    assert!(!manager.menu_models().filter.is_empty());
}

#[test]
fn about_data_reports_capabilities() {
    let dir = TempDir::new("about");
    copy_fixture("filter", dir.path(), "filter");
    let manager = manager_for(dir.path(), None);
    let about = manager
        .about("org.pictura.test.filter")
        .expect("about data");
    assert_eq!(about.name, "Fixture Filter");
    assert_eq!(about.version, "1.0.0");
    assert_eq!(about.category, "Fixture");
    assert!(about.capabilities.iter().any(|name| name == "Filter"));
    assert!(about.capabilities.iter().any(|name| name == "Pixel Read"));
    assert!(about.capabilities.iter().any(|name| name == "Pixel Write"));
}
