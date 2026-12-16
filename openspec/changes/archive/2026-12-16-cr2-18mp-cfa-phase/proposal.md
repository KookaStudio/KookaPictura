# Proposal

## Why

The CR2 reader assumes RGGB at the sensor plane's corner and shifts it by the
active area's offset. On a real EOS 600D file the two positions it reports
green differ by 7 %, so the 600D was left out of the camera-matrix table
(#1465) and stays refused (#1476). Scoring each 2 × 2 phase against the
file's embedded JPEG shows the fault covers Canon's whole 18 MP APS-C sensor
(5344 × 3516 plane, borders left 152 and top 56): the EOS 550D, 600D, 60D,
1200D and their Rebel T2i/T3i/T5 and Kiss names each read RGGB, but the
preview shows GBRG at the active corner. The 550D passed the green-means
check only because both diagonals of its scene had equal means. The 1100D,
650D and 760D were already right.

## What Changes

- A 5344 × 3516 CR2 sensor plane takes GBRG at its corner (RGGB one row
  lower). That plane is the 18 MP sensor's (observed on six bodies), so the 7D
  is covered without a model list. Every other plane keeps RGGB at its corner.
- `Canon_EOS_600D` is added back to the spectral bodies in
  `scripts/gen-camera-matrices.py`. The regenerated table gives the 600D,
  EOS Rebel T3i and Kiss X5 colour matrices.
- The opt-in CR2 corpus test also scores the reported phase against each
  file's embedded JPEG preview, so an R/B swap no longer passes.
- Colour for the other 18 MP bodies (550D, 60D, 7D, 1200D) is follow-up #1865.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `codec/vendor-raw-containers`: the CR2 CFA rule gains the 18 MP plane
  exception, and the corpus scenario adds the preview check.
- `codec/camera-matrices`: the known-Canon lookup scenario adds the 600D names.

## Impact

`crates/pictura-codec/src/dng/cr2.rs` (the phase function),
`scripts/gen-camera-matrices.py` and the generated `camera_matrices.rs`, and
the CR2 and camera-matrix tests. `PARITY.md` P-FMT-46 and the `ROADMAP.md`
item for #1476. No new dependencies: the corpus test decodes the preview with
the crate's existing `image` JPEG decoder.
