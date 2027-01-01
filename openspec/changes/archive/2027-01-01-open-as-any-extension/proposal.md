## Why

File > Open As exists for files whose extension is wrong, but each type in its dialog filters by extension. Choosing a type hides the misnamed file, so it cannot be picked (#2074).

## What Changes

- Every Open As type lists files of any extension. The type's usual extensions stay in its name as a hint, as in `OpenEXR (*.EXR *)`.
- The chosen type still selects the decoder, and a file of another format is still refused with a reason.

## Capabilities

### New Capabilities

### Modified Capabilities

- `interop/open-as` adds the requirement that the dialog lists every file.

## Impact

The Open As dialog in `crates/pictura-app/cpp/import_save_import.cpp`. File > Open, Place and the save dialogs keep their filters.
