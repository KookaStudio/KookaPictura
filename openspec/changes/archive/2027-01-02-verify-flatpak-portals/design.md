# Design

## Context

The launcher already sets the xdgdesktopportal theme before QApplication and shared dialog helpers allow native dialogs under Flatpak. The release container lacks a desktop portal.

## Goals / Non-Goals

Exercise both the permission boundary and actual desktop grants. Keep the existing manifest and Qt routing. Network policy and non-Flatpak packages are outside #647.

## Decisions

Run a shell under the installed app id with its normal permissions. Require a positive app storage control and denial of a fresh file under home. On a desktop, launch the real app without file arguments and inspect the app's document exports after the operator uses the choosers. Generate a small asymmetric image so an unrelated blank document fails the PSD size check. An offscreen Qt test covers cancellation independently.

References include [Flatpak's Qt portal guidance](https://docs.flatpak.org/en/latest/portals.html) and the [flatpak documents command](https://docs.flatpak.org/en/latest/flatpak-command-reference.html#flatpak-documents).

## Risks / Trade-offs

A Flatpak override exposing home should fail the probe. A private D-Bus session in CI cannot certify desktop interaction. The desktop operator must use an active session with a chooser backend and the installed bundle.
