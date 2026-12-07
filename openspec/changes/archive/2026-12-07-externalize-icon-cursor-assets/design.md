# Design

## Context

The icon map currently records 256 app SVG IDs and links 217 of them to the
791-glyph Sol source catalog. Desktop icon lookup still constructs a Qt
resource filename from the ID. The cursor map already has explicit bindings,
descriptions, and tags for its complete library. Both renderers open SVGs
from Qt resources. The cursor cache is process-local, and the icon engine
reads and rasterizes SVG artwork during rendering.

**Goals**

- Resolve artwork by stable logical ID and render the same pixels at the
  same size, device pixel ratio, theme, and cursor hotspot.
- Make the complete libraries available in the installed app and allow
  individual files to be replaced between launches.
- Reuse rendered artwork across launches with selective invalidation.

## Decisions

### Resolve the complete catalogs through JSON

Keep `assets/icons/app-map.json` as the icon manifest and give it the cursor
map's `bindings` and `glyphs` structure. Give every Sol and supplemental icon
a stable glyph ID, path, description, tags, and provenance. Add explicit
source records for existing app artwork without a Sol equivalent, including
the attributed brand marks and the fixed desktop stylesheet glyphs.

Bindings identify the catalog glyph and the exact render file where a
normalized variant is needed. Keep the existing 24×20 toolbar variants,
24×24 UI drawings, fixed-color details, and shared render files. The app
can reuse a catalog entry with a new binding. Both `icon()` overloads
resolve through this map. The cursor map keeps its existing IDs, geometry,
metadata, and optional per-binding offsets.

### Ship loose files through one asset layout

Preserve the relative relationship between `icons/`, `icon-library/`,
`cursors/`, and stylesheet artwork in a single installed app data root.
Use the CMake install data location for staged packages and the application
bundle's Resources directory on macOS. Resolve the root from the
installation layout so out-of-tree launches, portable archives, and AppImage
mount points work from any current working directory. Stage an equivalent
root for build-tree executables with explicit asset update dependencies.
Check the Linux package paths, Windows portable and NSIS staging, and
macOS bundle assembly against the same manifest.

Load the maps at startup. Resolve paths within the selected data root and
report malformed or missing entries through the existing null icon and
native cursor fallbacks. Use the same asset resolution for the checkbox
and dropdown stylesheet SVGs. Advance the internal Qt SVG URL contract
to file-based resolution while keeping both bitmap resource IDs and the
non-artwork resources. Retain the current logical cursor IDs and 32×32
canvas. An edited SVG is picked up on the next launch.

### Persist variant renders and keep the startup path small

On a cold start, prepare and persist the variants requested by startup
controls. Defer the remaining work until a variant is requested. Read or
fingerprint SVG bytes once on first use in a session. Use a contents-based
key so an edit with the same filename, length, or timestamp still changes
the key. Include any render-affecting binding fields, the renderer and
cache format version, logical size, device pixel ratio, and the effective
palette color, mode, or state where relevant. Include the effective
fixed-paint behavior. An implicit tint can preserve the source colors, while
an explicit tint of the same color can recolor them. Those two outputs need
distinct cache entries. Include offset, hotspot, and angle for cursor bitmaps
whose pixels or click point depend on them.

Store raster images and any cursor metadata needed to reconstruct the
result under `QStandardPaths::CacheLocation`. Publish entries atomically
so readers see only complete entries. Read a matching entry on warm startup
and render from SVG on a miss, invalid payload, or unavailable cache. Use
independent processes to exercise overlapping same-key writes, interruption
before publication, and warm reuse after a successful write. Keep in-process
cursor reuse and apply the same icon cache path to the engine's painting and
pixmap entry points. Editing metadata such as tags keeps compatible pixel cache
entries usable. Measure startup work with cold and warm launches and
compare render counts with a single glyph or binding change.

### Audit the replacement before retiring the archive

Freeze the 104 cursor IDs on the branch base alongside the existing app
icon IDs. Use those inventories to check that no active binding is lost.
Audit all 272 installed cursor glyphs, including the supplemental assets.
Include stylesheet and website artwork, generated reviews, and packaged files.
Replace any artwork derived from the retired packs before deleting its
applicable notices. Preserve the project's MIT artwork
notice and Simple Icons attribution.

Remove the archived SVG payloads, historical maps, upstream pins and stock
generation code. Retain the project artwork generation needed for render
variants, website copies, and provenance. Publish `icon-review.html` as the
current-app review and keep `sol-icon-catalog.html` for descriptions, tags,
provenance, and binding filters. Update their links and use current artwork
for both pages. Keep the local Photoshop and historical cursor comparison
workflows available with project-owned or local reference artwork.

Audit the checked-out tree for pack names, URLs, and paths. Update the
changelog wording, archived OpenSpec paths and text, and other tracked
references that name either pack. Keep issue references and unrelated
requirements intact. Run the provenance guard on the actual source tree
and separately on a staged release root. Check the real website copies and
review pages for current artwork and absence of private fixtures. Use
synthetic fixtures to exercise guard failures. The cleanup targets the
current tree and release packages.

## Risks / Trade-offs

- A packaged app could resolve the wrong or an incomplete data root.
  Exercise each distribution's staged layout from a different working
  directory and check the files against the source map inventory.
- Under-keyed cache entries can show a stale theme, cursor angle, or click
  point. Exercise cold, warm, edited, and degraded cache cases with
  representative render settings and real asset loads.
- Large render inventories can add startup work. Load maps eagerly and
  prepare SVG variants on demand so the unassigned catalog stays cheap.

## Migration Plan

1. Capture the old app ID, geometry, and license inventories for comparison.
2. Stage the external files and introduce complete bindings and loading
   while maintaining runtime and package smoke coverage.
3. Add persistent caching and confirm cold, warm, and edit behavior.
4. Regenerate the review artifacts and remove the legacy archive and
   obsolete notices and tracked references once the inventories reconcile.
