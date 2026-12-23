# meta/package-manager-publishing Specification

## Purpose
Defines how a release's winget, scoop, and AUR manifests are published to
winget-pkgs, the scoop bucket, and the AUR.

## Requirements

### Requirement: Each channel is published from the release's manifest bundle

`scripts/publish-manifests.py publish` SHALL publish one channel, `winget`,
`scoop`, or `aur`, from an unpacked manifest bundle. It MUST refuse a version
that is not `X.Y.Z` and a bundle that lacks the channel's files. A failed
publish MUST exit non-zero and MUST NOT print the credential.

#### Scenario: The scoop bucket receives the manifest [pmp_scoop]

- **WHEN** the scoop channel is published to an empty bucket repository, and
  then again for the next version
- **THEN** the bucket's `bucket/kooka-pictura.json` equals the bundle's scoop
  manifest after each run, with one commit per version

#### Scenario: The AUR receives the package [pmp_aur]

- **WHEN** the AUR channel is published to an empty package repository
- **THEN** its `master` branch holds `PKGBUILD` and `.SRCINFO` equal to the
  bundle's, both in the same commit

#### Scenario: winget-pkgs receives a pull request [pmp_winget]

- **WHEN** the winget channel is published and upstream lacks the version
- **THEN** a branch at upstream's `master` is created in the fork, one commit
  adds the three manifests under `manifests/k/KookaStudio/KookaPictura/X.Y.Z/`,
  and one pull request from that branch to `microsoft/winget-pkgs` is opened

#### Scenario: Bad input publishes nothing [pmp_refused]

- **WHEN** the version is a prerelease or the bundle lacks a manifest
- **THEN** publishing fails, names the problem, and changes no repository

### Requirement: Publishing again is harmless

Publishing SHALL be repeatable for the same version. It MUST NOT replace a
newer published version with an older one.

#### Scenario: The same version is published twice [pmp_repeat]

- **WHEN** a scoop or AUR version that is already published is published again
- **THEN** no commit is pushed and the run succeeds

#### Scenario: An older version is refused [pmp_no_downgrade]

- **WHEN** the scoop bucket or the AUR holds `0.10.0` and `0.9.0` is published
- **THEN** publishing fails and the repository still holds `0.10.0`

#### Scenario: The winget version is already submitted [pmp_winget_repeat]

- **WHEN** upstream already has the version, or a pull request from its branch
  is open
- **THEN** no branch, commit, or pull request is created and the run succeeds

#### Scenario: A failed winget run is retried [pmp_winget_retry]

- **WHEN** the fork still has the version's branch and no pull request is open
- **THEN** the branch is recreated at upstream's `master` and the pull request
  is opened

### Requirement: A channel without a credential is skipped

When a channel's credential is not configured, publishing SHALL print a notice
that names the channel and SHALL succeed without contacting any service.

#### Scenario: The credential is missing [pmp_no_secret]

- **WHEN** a channel is published with an empty `PUBLISH_SECRET`
- **THEN** a `::notice` line names the channel and the exit code is 0

### Requirement: Releases publish every channel

`.github/workflows/publish-manifests.yml` SHALL run on `workflow_call` and
`workflow_dispatch` with a tag input, download the tag's manifest bundle, and
publish the three channels in independent jobs that each receive only their own
secret. `release-please.yml` SHALL call it after `package-manifests`.

#### Scenario: The release workflow publishes the manifests [pmp_release_wiring]

- **WHEN** `release-please.yml` cuts a release and the manifests are attached
- **THEN** it calls `publish-manifests.yml` with the tag and the three secrets,
  and one channel's failure does not cancel the others
