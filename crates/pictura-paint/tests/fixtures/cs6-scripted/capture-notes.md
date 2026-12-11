# Photoshop scripted-pattern capture notes

- Photoshop: CC 2015 (Windows), per the PNG metadata; a CS6 install was not
  available. The five scripts are assumed unchanged from CS6.
- Working space: sRGB IEC61966-2.1 (per the capture instructions), RGB 8-bit
- Pattern: `Kooka Geometry 7x5` defined from `tile_geometry.png`
- Canvas: transparent background, `Edit > Fill > Pattern`, Mode Normal,
  Opacity 100%, Preserve Transparency off
- Output: PNG with alpha, no resizing; metadata stripped after capture, pixel
  data unchanged. The PNG exports are not committed; the `.rgba` fixtures and
  `manifest.json` are the committed reference.

## Script options used (defaults shown by the Photoshop dialogs)

| script | options |
|---|---|
| Brick Fill | options screenshot missing; defaults left untouched |
| Cross Weave | Preset Custom; Pattern Scale 1; Spacing 0 px; Color randomness 0.05; Brightness randomness 0.1 |
| Random Fill | Preset Custom; Density 2 px; Minimum scale factor 0.5; Maximum scale factor 1; Max distance from path 20 px (disabled); Rotate pattern on; Color randomness 0.05; Brightness randomness 0.1 |
| Spiral | Preset Custom; Pattern Scale 1; Ring spacing 0 px; Pattern spacing 1 px; Keep pattern upright off; Color randomness 0.05; Brightness randomness 0.1 |
| Symmetry Fill | Preset Custom; Symmetry type `33: wallpaperP6M symmetry`; Pattern Scale 1; Pattern translation along width 75% of width; along height 75% of height; Color randomness 0.05; Brightness randomness 0.1 |

## Random Fill runs

`random_256x256_run1.png` and `random_256x256_run2.png` are two independent
fresh-document runs with the same settings.
