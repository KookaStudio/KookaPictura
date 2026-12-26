# Build and Packaging

- **Spec ID:** `ARCH-014`
- **Status:** `Draft`
- **Parity tier:** `Core` — Linux delivery for both editions.
- **New in CS6:** `No` — this is a project deployment decision.
- **Depends on:** [System architecture](system-architecture.md) (`ARCH-001`), [Rust–Qt interop](rust-qt-interop.md) (`ARCH-004`) and [licensing and provenance](../00-overview/licensing-and-provenance.md).

> The build and release descriptions below follow the checked-in recipes.
> [docs/dev/doc-code-parity-gaps.md](../dev/doc-code-parity-gaps.md) tracks
> implementation gaps. Storage and interactive checks describe expectations.

## CS6 behavior

Kooka Pictura delivers the same editor through AppImage, Debian, RPM, Snap and
Flatpak packages. Linux installation and confinement are project choices.
They introduce no edition-specific document format or Photoshop installer dependency.

## UI surface

The Linux desktop entry launches `pictura`. The [install rules](../../CMakeLists.txt)
place the executable under the binary directory and install artwork, the
[desktop entry](../../packaging/pictura.desktop), the `pictura.png` icon and
[AppStream metadata](../../packaging/pictura.metainfo.xml) under the prefix.
Flatpak exports desktop metadata and an icon under the application ID
`io.github.KookaStudio.KookaPictura` so the host can identify the sandboxed app.

## Parameters & ranges

Use CMake 3.24 or newer, Ninja and C++17. For rustup builds,
[rust-toolchain.toml](../../rust-toolchain.toml) selects Rust 1.98.
Flatpak gets Rust from the `org.freedesktop.Sdk.Extension.rust-stable` SDK
extension. See [DEVELOPING.md](../../DEVELOPING.md) for build instructions.
For Linux single-configuration Ninja builds the key switch is `BUILD_TESTING`.

| Use | CMake settings | Result |
|---|---|---|
| Development | Testing on (default), Debug | Shared `pictura_shell`, Qt Test suites, Rust dev profile |
| Optimized development | Testing on, Release or RelWithDebInfo | Same shared shell, incremental Rust `dev-app` profile |
| Distribution | Release and `-DBUILD_TESTING=OFF` | Static shell linked into `pictura`, Rust release profile, no Qt Test suites |

A Release configuration alone still defaults to the development shell.
Packaging must disable testing before staging the installation. Qt libraries
and platform plugins remain runtime dependencies even with a static shell.

## Algorithms & pipeline

1. CMake locates Qt 6 and qmake (preferring `qmake6`). It looks for CxxQt
   locally and otherwise fetches `cxx-qt-cmake` 0.10.0. Corrosion drives Cargo.
   Keep the bridge and build integration compatible when changing that pin.
2. CMake links the shell and executable. On Linux the C++ linker probe prefers
   mold, then lld, then the compiler default unless explicitly configured.
   [Cargo configuration](../../.cargo/config.toml) selects lld on
   `x86_64-unknown-linux-gnu` independently of that probe.
3. [Release automation](../../.github/workflows/release-please.yml) calls the
   packaging workflows for the release tag. Each workflow tests the packaged
   executable before attaching the artifact to the release.

| Workflow | Architectures | Deployment boundary |
|---|---|---|
| [AppImage](../../.github/workflows/appimage.yml) | x86_64, aarch64 | The [Linux bundle action](../../.github/actions/linux-bundle/action.yml) stages the `/usr` install into an AppDir and deploys Qt and dependencies with linuxdeploy. The workflow packs that tree into one image. |
| [Debian and RPM](../../.github/workflows/linux-packages.yml) | x86_64, aarch64 | The [packaging script](../../packaging/build-packages.sh) relocates the bundle under `/opt/kooka-pictura`, links `/usr/bin/pictura` and installs desktop files under `/usr/share`. Host dependencies exclude bundled libraries. |
| [Snap](../../.github/workflows/snap.yml) | x86_64 | [Snapcraft](../../snap/snapcraft.yaml) builds for core24 with strict confinement. The release asset is an unsigned snap. |
| [Flatpak](../../.github/workflows/flatpak.yml) | x86_64 | The [manifest](../../flatpak/io.github.KookaStudio.KookaPictura.yml) pairs KDE SDK and Platform 6.11. It declares Cargo sources and CMake archives up front so compilation runs offline. |

## Rust module mapping

The [Cargo workspace](../../Cargo.toml) supplies the engine crates and the
`pictura_app` static library. The app owns the CXX-Qt bridge. Packaging consumes
the CMake install tree so that generated C++ bindings, the shell and the
corresponding Rust implementation come from the same build.

## Qt6 component mapping

CMake requires Core, Gui, Widgets, Svg, Network, PrintSupport, GuiPrivate and
LinguistTools. GuiPrivate supplies the RHI headers. Test is required when
testing is enabled. Deploy the platform plugins with a compatible Qt runtime
as described in [Qt's Linux deployment guide](https://doc.qt.io/qt-6/linux-deployment.html).
For bundled builds a developer machine's Qt installation can mask missing files.

## Data-model impact

Keep installed assets read-only and resolve writable roots from the running
environment. The following table maps the [XDG defaults](https://specifications.freedesktop.org/basedir/latest/)
to [Flatpak's per-app directories](https://docs.flatpak.org/en/latest/conventions.html).
The last column is relative to `~/.var/app/io.github.KookaStudio.KookaPictura/`.

| Purpose | Root | Host default | Flatpak |
|---|---|---|---|
| Preferences | `XDG_CONFIG_HOME` | `~/.config` | `config/` |
| User presets and swatches | `XDG_DATA_HOME` | `~/.local/share` | `data/` |
| Persistent session and recovery state | `XDG_STATE_HOME` | `~/.local/state` | `.local/state/` on Flatpak 1.13+ |
| Regenerable caches | `XDG_CACHE_HOME` | `~/.cache` | `cache/` |

An AppImage may run from a read-only mount. Presets and recovery data must
survive replacement of the image. Keep recovery data separate from disposable
scratch files. Check that the selected scratch directory is writable in the
current sandbox before relying on it.

## Edge cases

- The Flatpak manifest grants IPC, network, Wayland, fallback X11, DRI and
  CUPS. It grants no blanket home or host filesystem access. Network sharing
  also exposes host abstract Unix sockets. The conditional network grant in
  the [security proposal](../11-cross-cutting/security-and-sandboxing.md)
  is stricter than the current unconditional grant.
- A [file chooser portal](https://docs.flatpak.org/en/latest/sandbox-permissions.html)
  can authorize a selected image. A sibling file or an external scratch volume
  may still be inaccessible. Report access failures without discarding edits.
- If an offline Flatpak build lacks a crate after a lockfile change, refresh
  `flatpak/cargo-sources.json` following [DEVELOPING.md](../../DEVELOPING.md).

## Parity acceptance criteria

- Run `--headless --self-test` against each AppImage and installed Debian
  package in clean Ubuntu 24.04 containers and each RPM in Fedora, on each
  target architecture. A missing runtime library must fail the package check.
- Run the installed Snap under strict confinement and the installed Flatpak
  inside its sandbox. The packaged self-test remains available with Qt Test
  disabled. See [testing conventions](../dev/testing-conventions.md).
- On a desktop, launch from the menu, open and save a chosen image, then
  restart and check that user presets persist. These interactive checks require
  a desktop session with the relevant portals. Headless checks cover startup
  and self-test behavior only.

## Sources

The linked repository files define release inputs and checks. The upstream
Qt, XDG and Flatpak references above define deployment and directory conventions.
[Contributing](../../CONTRIBUTING.md) covers dependency review, third-party
notices and asset provenance for material included in packages.

## Open questions

- Which desktop and portal combinations have verified open, save and recovery
  behavior across sandbox restarts? See the Flatpak workflow's note on #647.
- Which Vulkan driver versions support zero-copy interop on each architecture?
  See [GPU rendering](gpu-rendering-pipeline.md). Offscreen package checks
  cannot establish that driver matrix.
