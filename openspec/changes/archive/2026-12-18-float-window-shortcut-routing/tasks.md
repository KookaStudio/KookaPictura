## 1. Test sources

- [x] 1.1 Add `tst_document_float_keys` covering every scenario of the routing requirement.
- [x] 1.2 Drop the offscreen skip from `tst_document_float::menuShortcutInFloat`.

## 2. Implementation

- [x] 2.1 Claim an unclaimed `ShortcutOverride` in a top-level float when the main window owns a matching window shortcut.
- [x] 2.2 Fire the claimed shortcut once on the key press instead of forwarding it.

## 3. Follow-up

- [x] 3.1 Compile and run the affected suites and repository gates.
- [x] 3.2 Review `ROADMAP.md` and `PARITY.md`, then archive this change.
