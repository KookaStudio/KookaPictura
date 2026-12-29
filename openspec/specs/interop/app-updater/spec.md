# interop/app-updater Specification

## Purpose
Defines how Kooka Pictura discovers a newer release, decides whether the running
build can update itself, verifies the download, protects unsaved work, and
installs or points at the correct update path for each packaging format.

## Requirements

### Requirement: The application checks for updates once per launch

When automatic checks are enabled, the application SHALL request the newest
stable release from the repository's GitHub Releases `releases/latest`
endpoint once per launch. The request MUST be asynchronous and MUST NOT delay
the main window from appearing. Automatic checks SHALL run for every build,
including a development build. The application MUST skip the request in
headless, self-test, theme-dump, MCP-bridge, GPU-probe, and test runs.

#### Scenario: A normal launch checks once [au_launch_check]

- **WHEN** the application starts interactively with automatic checks enabled
- **THEN** it sends exactly one `GET` request to the release endpoint and the
  window is usable while the request is in flight

#### Scenario: Automatic checks are disabled [au_launch_disabled]

- **WHEN** the application starts with automatic checks disabled
- **THEN** it sends no release request at launch

#### Scenario: A headless or test run starts [au_headless_skips]

- **WHEN** the application runs with `--headless`, `--self-test`,
  `--dump-theme`, `--mcp`, `--gpu-probe`, or with update checks disabled by
  the test harness
- **THEN** it sends no release request

#### Scenario: A development build starts [au_dev_auto_check]

- **WHEN** the detected package method is development and automatic checks are
  enabled
- **THEN** the launch request is sent and the dialog offers the release page

### Requirement: Release versions are compared with SemVer ordering

The application SHALL parse the release tag as a SemVer version, accepting an
optional leading `v`, and MUST compare it to the running `PICTURA_VERSION`
using SemVer precedence. Build metadata MUST be ignored. A prerelease MUST sort
before its corresponding release. The application MUST offer an update only
when the release version is strictly newer than the running version.

#### Scenario: A newer release is available [au_newer_release]

- **WHEN** the running version is `0.3.0` and the release tag is `v0.4.0`
- **THEN** the application reports an available update

#### Scenario: The same version is published [au_same_version]

- **WHEN** the running version is `0.3.0` and the release tag is `v0.3.0`
- **THEN** the application reports no update

#### Scenario: The release is older [au_older_release]

- **WHEN** the running version is `0.3.0` and the release tag is `v0.2.9`
- **THEN** the application reports no update

#### Scenario: A prerelease is compared with its release [au_prerelease_order]

- **WHEN** the running version is `0.4.0-beta.1` and the release tag is
  `v0.4.0`
- **THEN** the application reports an update, and the reverse comparison
  reports no update

### Requirement: The application detects how it was installed

The application SHALL classify the running build as one of AppImage, Flatpak,
Snap, deb, rpm, AUR, Windows setup, Windows portable, macOS app, or development.
Detection MUST use the sandbox environment markers, the package's own
`package-method` marker, the executable location, the Windows install marker,
the macOS bundle location, and the distribution package database in that order.
The detected method MUST be available to the dialog, Preferences, About, and
System Info.

#### Scenario: A sandbox or AppImage marker is present [au_detect_env]

- **WHEN** `FLATPAK_ID`, `SNAP`, or `APPIMAGE` is set
- **THEN** the detector returns Flatpak, Snap, or AppImage respectively

#### Scenario: The package's marker identifies it [au_detect_package_marker]

- **WHEN** the package's `package-method` file says `deb`, `rpm`, `appimage`,
  `flatpak`, `snap`, `aur`, `windows-setup`, `windows-portable`, or `macos-dmg`
- **THEN** the detector returns the matching method, even when the executable
  was moved from its usual install path

#### Scenario: A Linux package install is detected [au_detect_path]

- **WHEN** the executable is under `/opt/kooka-pictura` and the deb or rpm
  package database contains `kooka-pictura`
- **THEN** the detector returns deb or rpm

#### Scenario: A Windows install is detected [au_detect_windows]

- **WHEN** the platform is Windows and the `HKLM\Software\KookaPictura`
  `InstallDir` marker contains the executable
- **THEN** the detector returns Windows setup; without the marker it returns
  Windows portable

#### Scenario: An unpackaged build is detected [au_detect_development]

- **WHEN** no sandbox marker, package database entry, Windows marker, or macOS
  bundle applies
- **THEN** the detector returns development

### Requirement: The matching release asset is selected

The application SHALL select the release asset that matches the detected
method and the current CPU architecture. When no matching asset exists, it MUST
report that no downloadable asset is available rather than choosing an
unrelated file.

#### Scenario: An AppImage asset is selected [au_select_appimage]

- **WHEN** the method is AppImage on x86_64 and the release contains
  `KookaPictura-0.4.0-x86_64.AppImage`
- **THEN** the selector returns that asset

#### Scenario: An aarch64 AppImage asset is selected [au_select_appimage_aarch64]

- **WHEN** the method is AppImage on aarch64 (reported as `arm64` or `aarch64`)
  and the release contains both `KookaPictura-0.4.0-x86_64.AppImage` and
  `KookaPictura-0.4.0-aarch64.AppImage`
- **THEN** the selector returns the aarch64 asset, never the x86_64 one

#### Scenario: arm64 deb and rpm assets are selected [au_select_deb_rpm_arm64]

- **WHEN** the method is deb or rpm on aarch64 (reported as `arm64` or
  `aarch64`) and the release contains both architectures of each package
- **THEN** the selector returns `KookaPictura_0.4.0_arm64.deb` for deb and
  `KookaPictura-0.4.0-1.aarch64.rpm` for rpm, never an x86_64 package

#### Scenario: A Windows setup asset is selected [au_select_windows]

- **WHEN** the method is Windows setup on x64 and the release contains
  `KookaPictura-0.4.0-windows-x64-setup.exe`
- **THEN** the selector returns that asset

#### Scenario: A macOS asset is selected [au_select_macos]

- **WHEN** the method is macOS app on arm64 and the release contains
  `KookaPictura-0.4.0-macOS.dmg` and `KookaPictura-0.4.0-macOS-x86_64.dmg`
- **THEN** the selector returns `KookaPictura-0.4.0-macOS.dmg`

#### Scenario: An Intel macOS asset is selected [au_select_macos_intel]

- **WHEN** the method is macOS app on x86_64 and the release contains both DMGs
- **THEN** the selector returns `KookaPictura-0.4.0-macOS-x86_64.dmg`

#### Scenario: No matching asset exists [au_select_missing]

- **WHEN** the method or architecture has no matching release asset
- **THEN** the selector reports no asset and the UI offers the release page

### Requirement: Downloads are verified before installation

The installer SHALL download only over HTTPS, except a loopback endpoint used
by the test harness, MUST refuse a download larger than 512 MiB, and MUST
verify the downloaded bytes against the SHA-256 digest published for the release
asset. It MUST write through a temporary file in the
destination directory and MUST NOT install when the digest is missing or does
not match. A failed or cancelled download MUST leave the running application
usable and MUST NOT leave a partial file in the install location.

#### Scenario: A matching digest is accepted [au_digest_ok]

- **WHEN** the downloaded file's SHA-256 equals the asset digest
- **THEN** the installer proceeds to the install step

#### Scenario: The digest is missing [au_digest_missing]

- **WHEN** the release asset has no digest
- **THEN** the installer refuses auto-install and the UI offers the release
  page

#### Scenario: The digest does not match [au_digest_mismatch]

- **WHEN** the downloaded file's SHA-256 differs from the asset digest
- **THEN** the installer deletes the temporary file and reports an error

#### Scenario: The download is too large [au_oversize]

- **WHEN** the response declares or streams more than 512 MiB
- **THEN** the installer aborts the download and reports the size limit

#### Scenario: The network fails [au_network_failure]

- **WHEN** the request fails, times out, or is rate-limited
- **THEN** an automatic check is silent, a manual check reports the failure,
  and the application remains usable

### Requirement: Unsaved work is handled before an update

Before downloading or installing an update, the application SHALL run the same
unsaved-document prompt as closing the window. It MUST abort the update when the
person cancels or when a save fails, and MUST NOT discard or close a document
without the person's choice.

#### Scenario: A dirty document is saved [au_save_dirty]

- **WHEN** a document has unsaved changes and the person chooses Save
- **THEN** the document is saved before the update proceeds

#### Scenario: The person cancels the save prompt [au_save_cancel]

- **WHEN** a dirty document is open and the person cancels the prompt
- **THEN** the update is aborted and the document remains open

#### Scenario: Saving fails [au_save_fail]

- **WHEN** the person chooses Save and the save operation fails
- **THEN** the update is aborted and the document remains open

### Requirement: The update is installed according to the package method

The application SHALL install only through the path the detected method
supports. AppImage MUST replace the running image atomically, keep a `.old`
backup, and relaunch the new image. deb and rpm MUST install the verified
package through the system package manager with elevation, then relaunch the
application. Windows setup MUST launch the downloaded installer and quit so the
installer can relaunch the application. macOS MUST open the verified DMG and
offer to quit. Flatpak and Snap MUST NOT self-update. An install failure MUST
leave the old application runnable.

#### Scenario: An AppImage is replaced and relaunched [au_install_appimage]

- **WHEN** a verified AppImage update is installed in a writable directory
- **THEN** the old image is kept as `.old`, the new image replaces it, and the
  new image is launched

#### Scenario: A deb or rpm is installed [au_install_deb_rpm]

- **WHEN** a verified deb or rpm update is installed
- **THEN** the system package manager installs it with elevation and the
  application relaunches

#### Scenario: A Windows setup is launched [au_install_windows]

- **WHEN** a verified Windows setup update is installed
- **THEN** the installer is launched and the application quits

#### Scenario: A macOS DMG is opened [au_install_macos]

- **WHEN** a verified macOS DMG update is installed
- **THEN** the DMG is opened and the application offers to quit

#### Scenario: Installation fails [au_install_failure]

- **WHEN** the replacement or relaunch fails
- **THEN** the old application remains runnable and the person sees the error

### Requirement: Flatpak and Snap builds never self-update

For Flatpak and Snap builds, the application MUST NOT download or replace the
installed files. It SHALL show the store command that updates the installation
and SHALL offer the release page.

#### Scenario: A Flatpak build checks [au_flatpak_hint]

- **WHEN** the detected method is Flatpak and an update is available
- **THEN** the UI shows `flatpak update io.github.KookaStudio.KookaPictura` and
  does not download the flatpak bundle

#### Scenario: A Snap build checks [au_snap_hint]

- **WHEN** the detected method is Snap and an update is available
- **THEN** the UI shows `snap refresh kooka-pictura` and does not download the
  snap

### Requirement: Automatic checks are private and bounded

The automatic request MUST send no unique installation identifier. It SHALL
send only the standard `User-Agent: KookaPictura/<version>` and the GitHub API
headers. The application MUST make at most one automatic request per launch,
MUST NOT retry automatically, and MUST remain usable while offline.

#### Scenario: The request carries no identifier [au_no_identifier]

- **WHEN** an automatic check is sent
- **THEN** the request headers contain no machine, user, or installation
  identifier

#### Scenario: GitHub rate-limits the request [au_rate_limited]

- **WHEN** the endpoint returns 403 or 429
- **THEN** the automatic check ends silently and no retry is scheduled

#### Scenario: The machine is offline [au_offline]

- **WHEN** the request cannot connect
- **THEN** the automatic check ends silently and the application remains usable

### Requirement: A manual check is always available

`Help > Check for Updates…` SHALL perform an explicit check even when automatic
checks are disabled. A manual check MUST report an available update, an
up-to-date result, or a failure.

#### Scenario: A manual check runs with automatic checks off [au_manual_when_off]

- **WHEN** automatic checks are disabled and the person chooses
  `Help > Check for Updates…`
- **THEN** the application performs the request and reports the result

#### Scenario: A manual check finds no update [au_manual_up_to_date]

- **WHEN** the manual check finds the running version is current
- **THEN** the application reports that the version is up to date

#### Scenario: A manual check fails [au_manual_error]

- **WHEN** the manual check cannot reach the endpoint
- **THEN** the application reports the failure without closing or blocking the
  document

### Requirement: The deb and rpm update command names the host's package

When a deb or rpm build cannot install an update itself, the command it shows
SHALL name the package file for the version and the current CPU architecture.
That name SHALL be the same one the asset selector matches. When the
architecture has no package, the application MUST show no command and SHALL
offer the release page instead.

#### Scenario: An x86_64 package command is shown [au_command_deb_rpm]

- **WHEN** the method is deb or rpm on x86_64 and the release is `v0.4.0`
- **THEN** the command is `sudo apt install ./KookaPictura_0.4.0_amd64.deb` or
  `sudo dnf install ./KookaPictura-0.4.0-1.x86_64.rpm`

#### Scenario: An arm64 package command is shown [au_command_deb_rpm_arm64]

- **WHEN** the method is deb or rpm on aarch64 (reported as `arm64` or
  `aarch64`) and the release is `0.4.0`
- **THEN** the command is `sudo apt install ./KookaPictura_0.4.0_arm64.deb` or
  `sudo dnf install ./KookaPictura-0.4.0-1.aarch64.rpm`

#### Scenario: An architecture without a package shows no command [au_command_missing_arch]

- **WHEN** the method is deb or rpm on an architecture with no package, such
  as `riscv64`
- **THEN** the command is empty

### Requirement: AUR builds never self-update

For an AUR build, the application MUST NOT download or replace the installed
files. It SHALL show the command that updates the AUR package and SHALL offer
the release page.

#### Scenario: An AUR build checks [au_aur_hint]

- **WHEN** the detected method is AUR and an update is available
- **THEN** the UI shows `yay -S kooka-pictura-bin`, offers the release page, and
  selects no release asset
