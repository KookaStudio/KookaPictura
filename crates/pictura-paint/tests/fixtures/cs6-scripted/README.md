# Photoshop scripted-pattern capture set (#1806)

The five scripted layouts are closed Adobe algorithms. Exact geometry can only
be fitted against lawful black-box captures from a real Photoshop install; the
available set was exported from Photoshop CC 2015, and a CS6 install was not
available. The five scripts are assumed unchanged from CS6. The shipped Deco
`.js` scripts are Adobe source and must not be consulted (`CONTRIBUTING.md`).

This directory holds the fixed source tile and the normalized capture fixtures.
The Rust oracle test reads the `.rgba` files (raw interleaved RGBA8, top-down),
and `manifest.json` records the source export names and hashes. The original
Photoshop `.png` exports are not committed (the repository's asset guard rejects
their metadata); the committed `.rgba` files are the normalized pixel data.

## Source tile

`tile_geometry.png` is 7x5, fully opaque, and asymmetric. Every interior pixel
encodes its own `(x, y)` (red = `24 + 30x`, green = `24 + 44y`), so a capture
reveals placement, rotation, and mirroring. The corners are markers:

| corner | colour |
|---|---|
| top-left (0,0) | red `(255,0,0)` |
| top-right (6,0) | green `(0,255,0)` |
| bottom-left (0,4) | blue `(0,0,255)` |
| bottom-right (6,4) | white `(255,255,255)` |

`tile_geometry_16x.png` is a 16x nearest-neighbour preview for humans; do **not**
define the pattern from it.

## Capture procedure (Photoshop; CS6 or the available CC 2015 build)

Use one sRGB, 8-bit RGB workflow for every capture so colour management does not
shift the tile:

1. Set `Edit > Color Settings > Working Spaces > RGB` to `sRGB IEC61966-2.1`.
   Open `tile_geometry.png`; `Image > Mode > RGB Color`, `8 Bits/Channel`, then
   `Edit > Assign Profile > sRGB IEC61966-2.1`.
2. `Select > All` (7x5), then `Edit > Define Pattern`; name it
   `Kooka Geometry 7x5`.
3. `File > New`: the canvas size from the table below, 72 ppi, RGB 8-bit,
   `Background Contents: Transparent`.
4. `Edit > Fill` (`Shift+F5`):
   - Contents: `Pattern`
   - Custom Pattern: `Kooka Geometry 7x5`
   - Mode: `Normal`, Opacity: `100%`
   - `Preserve Transparency`: **off**
   - `Scripted Patterns`: tick for the script rows, leave unticked for `plain`
   - Script: the row's script; leave any script-specific options at their
     defaults and record them in `capture-notes.md`.
5. `File > Save As`, choose `PNG`, keep transparency, `Interlaced: None`, no
   resizing and no colour conversion. Name it exactly as in the table (CS6 has
   no `Export As`; do not use `Save for Web`).
6. For `random`, make two independent 256x256 runs from fresh documents
   (`_run1`, `_run2`) and note whether they differ.

Do not crop, resize, or re-save through a lossy step. The canvas must stay the
document size.

## Required files

| file | canvas | notes |
|---|---|---|
| `plain_256x256.png` | 256x256 | ordinary pattern fill, no script; tiling anchor baseline |
| `plain_257x193.png` | 257x193 | odd/non-square anchor baseline |
| `brick_256x256.png` | 256x256 | Brick Fill |
| `brick_257x193.png` | 257x193 | Brick Fill |
| `crossweave_256x256.png` | 256x256 | Cross Weave |
| `crossweave_257x193.png` | 257x193 | Cross Weave |
| `random_256x256_run1.png` | 256x256 | Random Fill, first run |
| `random_256x256_run2.png` | 256x256 | Random Fill, second fresh run |
| `random_257x193.png` | 257x193 | Random Fill |
| `spiral_256x256.png` | 256x256 | Spiral |
| `spiral_257x193.png` | 257x193 | Spiral |
| `symmetry_256x256.png` | 256x256 | Symmetry Fill |
| `symmetry_257x193.png` | 257x193 | Symmetry Fill |

Also write `capture-notes.md` recording the CS6 version, OS, colour settings,
any script-specific options, and whether the two random runs differ.

## Normalize

From the repository root:

```bash
python3 scripts/cs6_scripted_capture.py crates/pictura-paint/tests/fixtures/cs6-scripted
```

The script validates dimensions and the source tile, writes one `.rgba` beside
each source `.png`, and regenerates `manifest.json` with sizes and SHA-256
hashes. It needs the original exports (not committed) to regenerate the
fixtures. Run `cargo test -p pictura-paint --test scripted_oracle` afterwards.
