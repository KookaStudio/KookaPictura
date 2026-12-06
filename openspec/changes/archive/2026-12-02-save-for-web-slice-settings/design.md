# Design

## Context

Save for Web keeps one settings record per preview pane. It crops resolved
export cells from the resized composite. The render resolver already divides
overlapping slices and identifies the user slice each piece came from. The
document currently stores rectangles and preserves image resource 1050 opaque.

## Decisions

- Keep per-pane optimization as the fallback. In a sliced document, the
  dialog lists the resolved slices and edits their pane-specific overrides.
  Pieces of one user slice share an optimization record. Derived auto slices
  share a separate record and pass as in CS6. Export resolves each
  image's format from that override or the pane fallback. Output selection
  uses the selected resolved pieces and retains their positions in the layout.
  Existing All Slices output with untouched optimization still uses the
  active pane's shared palette and dither.
- Carry slice metadata with its rectangle so moving or removing a slice
  retains the correct metadata association. Use image resource 1050 to read
  the flat version 6 records and descriptor-based version 7/8 records.
  Compare decoded values when saving so unedited resources retain their exact
  bytes. Preserve additional fields on editable records and retain descriptor
  form when writing a descriptor-based resource. New resources use version 6.
  When a resource cannot be edited without losing an unmodelled extension,
  refuse that save and preserve the original bytes.
- Generate names and output locations before writing. Sanitize each filename
  component and make colliding names unique. Encode path components and escape
  HTML attribute values independently. Emit links only for relative URLs and
  recognized web and contact protocols. Keep the existing protected output
  writer and publish no files on dialog cancellation.
- Use one output settings record for HTML formatting, slice layout, page
  background and file naming. Keep traditional defaults and remember the
  accepted record in the application's state. The settings editor saves and
  loads versioned portable JSON and feeds the actual export writer. Use UTF-8.
- Web Snap rounds eligible opaque adaptive palette entries to their nearest
  216-colour web palette values as tolerance increases. It preserves alpha,
  custom tables and locked swatches. Use the existing preset-library ACO
  codec so RGB values and order round-trip. ACO palettes represent opaque
  swatches. ACT remains available for preserving a transparent entry.

- Linked GIF/PNG-8 slices share settings and one palette and dither pass in
  canvas coordinates. Unlinking keeps each member's settings and permits
  independent changes and encoding. Linking changes only the export session.

## References

[Adobe Photoshop CS6 Help, output settings](https://help.adobe.com/archive/en/photoshop/cs6/photoshop_reference.pdf#page=675)
[Adobe Photoshop File Formats, slices resource](https://www.adobe.com/devnet-apps/photoshop/fileformatashtml/#50577409_pgfId-1031027)
