# Tasks

## 1. Runtime and contract

- [x] 1.1 Add catalog preparation, transactional publication with rollback, English-as-no-translator, direction metadata, source tracking, single language-change notification, and in-place generic retranslation.
- [x] 1.2 Replace the Preferences restart-required contract with prepare/save/publish live switching, selector restoration, translated error reporting, and rollback on failure.
- [x] 1.3 Update localization specification and test plan for live selection, retranslation, state preservation, failure retention, and direction transitions.

## 2. Surface retranslation

- [x] 2.1 Retranslate commands, menu titles, dynamic label providers, shortcut actions, and toolbox labels/tooltips while preserving IDs and bindings.
- [x] 2.2 Retranslate Preferences, File Info, and Actions model/panel in place while preserving values, selection, marks, and user content.
- [x] 2.3 Retranslate panel tabs/contents, floating panels, Options bar controls, status readouts, and tool hints in place; refresh later-created surfaces from the active translator.
- [x] 2.4 Keep canvas coordinate/scroll orientation and logical panel layout identity across live LTR/RTL transitions, with explicit canvas wrappers and RTL-aware panel side calculations.

## 3. Verification

- [x] 3.1 Add Qt Test coverage for live menus/options/panels/dialogs/models, partial imported catalogs and English fallback, repeated switches, save/catalog failures, state/layout/numeric locale preservation, and live direction round trips.
- [x] 3.2 Run repository formatting and guard checks, validate OpenSpec strictly, and confirm the test plan covers every scenario.
- [x] 3.3 Update roadmap/parity tracking and archive the completed change.

## 4. Review corrections

- [x] 4.1 Add regression coverage for ordered System fallback, worker translation, and colliding user labels.
- [x] 4.2 Keep translation indexing on the GUI thread and continue to the next System preference when a catalog is unavailable.
- [x] 4.3 Preserve user-owned labels and refresh canonical workspace and document chrome.
