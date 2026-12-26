## Context

Adobe's [recording guide](https://helpx.adobe.com/photoshop/desktop/automate-tasks/create-record-actions/record-an-action.html) describes action shortcuts and recording. Its [playback guide](https://helpx.adobe.com/photoshop/desktop/automate-tasks/automation-settings-and-presets/play-actions-in-the-actions-panel.html) describes playback from the panel. These are current workflow references. The existing project contract and bridge determine CS6 behavior, including reserved keys and cursor rules.

## Decisions

One engine owns the library, recorder, optional player, platform, document facts, playback settings and diagnostic. Preserve signed index sentinels, the JSON boundary and ordered row fields. Keep signal emission in the adapter after releasing mutable borrows. Playback distinguishes idle polling and waiting from a terminal transition so observers see the same changes. Use the app's atomic writer for individual sets. Batch and Image Processor continue to read the same live library.

## Risks and verification

Record and replay through the public Rust API to detect changes in pending saves, command ordering, branch references and error handling. Run the existing Actions panel (including its cases source) and command bus suites unchanged for integration coverage.
