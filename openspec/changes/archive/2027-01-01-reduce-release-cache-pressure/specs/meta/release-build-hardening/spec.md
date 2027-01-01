## ADDED Requirements

### Requirement: Avoid duplicate release PR caches

AppImage, Linux package, macOS and Windows dry runs SHALL set read-only compiler cache access and avoid saving Qt SDK and Rust registry caches. Publication SHALL preserve normal cache access.

#### Scenario: Packaging cache scope [packaging]

- **WHEN** a release PR exercises the bundle actions
- **THEN** the dry runs keep all packaging checks and avoid new compiler, SDK and registry cache entries

## MODIFIED Requirements

### Requirement: Windows artifacts are exercised as shipped

The Windows workflow SHALL run the self-test from the extracted portable archive
and from a silent installation of `setup.exe`, then uninstall and assert the
install directory is gone. It SHALL clear inherited Qt plugin variables before
each run. The release PR SHALL reject an idle or broken sccache backend. Cache outages SHALL remain warnings for publication.

#### Scenario: The portable archive self-tests [rb_win_zip]

- **WHEN** the portable `.zip` is extracted and `pictura.exe --headless
  --self-test` is run from the extracted folder
- **THEN** it exits 0 and prints `SUMMARY passed=<n> failed=0`

#### Scenario: The installer installs, self-tests, and uninstalls [rb_win_installer]

- **WHEN** `setup.exe /S /D=<temporary directory>` is run, followed by the
  installed self-test and `uninstall.exe /S`
- **THEN** the installed binary passes the self-test and the temporary install
  directory no longer exists

#### Scenario: sccache writes to the backend [rb_win_sccache]

- **WHEN** a publication build finishes and reads sccache statistics
- **THEN** the backend reports writes or hits with no errors and a cache outage produces a warning

#### Scenario: Cold read-only Windows backend [rb_win_cold]

- **WHEN** the Windows build finishes and `sccache --show-stats` is read
- **THEN** a read-only dry run accepts successful hits or cold misses with positive requests, and rejects cache errors or inactivity
