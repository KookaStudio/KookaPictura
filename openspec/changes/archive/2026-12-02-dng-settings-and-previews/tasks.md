# Tasks

## 1. TIFF preservation

- [x] 1.1 Cover byte-exact payloads and private tags, preview replacement and insertion, TIFF layouts, and malformed pointers with generated DNG fixtures.
- [x] 1.2 Implement staged DNG packet and preview updates with shared preview encoding. Verify against the generated fixtures.

## 2. Raw stores and preference

- [x] 2.1 Preserve the vendor-storage test cases with a vendor raw fixture and cover the DNG seed preference, stale source, and embedded settings.
- [x] 2.2 Pass the typed DNG preference to raw open and stage the appropriate record. Extend the save worker for atomic DNG edits and database export with byte-preserving XMP merges.

## 3. Dialog and integration

- [x] 3.1 Cover DNG OK and Done, settings-menu export and preview updates, and persistence through Qt Test.
- [x] 3.2 Wire the raw settings menu and progress surface to the existing dialog and coordinator. Verify the dialog retains its state on completed or failed commands.
- [x] 3.3 Refresh ROADMAP and PARITY, then archive the specifications and this plan.
