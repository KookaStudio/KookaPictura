## Context

The Files panel (#624) owns the native replacement for Bridge/Mini Bridge. It
already exposes `selectedFilePaths()` and `currentFolder()`. Batch options cross
the Rust/C++ boundary as JSON; `BatchSource` is a serde enum with `Folder` and
`OpenedFiles` today.

## Decisions

- **Model:** add `BatchSource::Bridge` (serde `bridge`) and the matching
  `BatchOptions::Source::Bridge` mapping. Validation skips the source-folder
  existence check for Bridge because the Files panel supplies its own folder or
  selection.
- **Selected files win:** when the Files panel has selected files, those files
  are the inputs in the panel's selection order. Otherwise Batch resolves the
  Files panel's current folder as a top-level Folder source using the openable
  extensions; `Include All Subfolders` stays Folder-only.
- **Unavailable provider:** if the main window has no Files panel, `BatchRunner`
  refuses to start and reports `The Files panel is not available.`
- **Dialog:** the Source combo lists `Folder`, `Opened Files`, `Bridge`; the
  source `Choose…` button and `Include All Subfolders` checkbox remain enabled
  only for `Folder`.

## Risks / Trade-offs

- If the Files panel has never been shown, its current folder may still be
  empty; a Bridge batch with no selection then has no inputs. The panel's own
  initial navigation runs when it is shown.
- Selected files are not filtered by openable extension; an unsupported
  selected file becomes a normal per-input open error under the configured
  error policy.

## Rollback

Remove the `Bridge` enum variants and JSON mappings, the dialog entry, the
`BatchRunner` branch and frame accessor, the tests, and the tracker notes. No
persisted document format changes.
