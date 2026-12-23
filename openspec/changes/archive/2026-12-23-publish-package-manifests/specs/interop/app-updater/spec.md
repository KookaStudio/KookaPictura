## ADDED Requirements

### Requirement: AUR builds never self-update

For an AUR build, the application MUST NOT download or replace the installed
files. It SHALL show the command that updates the AUR package and SHALL offer
the release page.

#### Scenario: An AUR build checks [au_aur_hint]

- **WHEN** the detected method is AUR and an update is available
- **THEN** the UI shows `yay -S kooka-pictura-bin`, offers the release page, and
  selects no release asset

## MODIFIED Requirements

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
