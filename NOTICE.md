# Trademark and Attribution Notice

Kooka Pictura is an independent project. It is not affiliated with,
endorsed, sponsored, or approved by Adobe Inc.

**Adobe**, **Photoshop**, **Camera Raw**, **Adobe Camera Raw**, and
**Lightroom** are trademarks or registered trademarks of Adobe Inc. in the
United States and other countries.

Kooka Pictura uses Adobe marks only nominatively: to identify the Adobe Photoshop
CS6 behavior it reimplements, and to name the documented on-disk PSD/PSB
identifiers required for compatibility with Photoshop. Those identifiers are
reproduced byte-for-byte as required by the file format; examples include the
`Adobe Camera Raw Filter` descriptor class ID and the camera-raw smart-filter id
`2683` that Photoshop writes. Our own camera-raw feature is presented to users
under the descriptive name **Pictura Raw**.

The project ships no Adobe source code, binaries, fonts, ICC profiles, or
creative assets. For the full trademark posture, independent-creation method, and asset
policy, see
[`docs/00-overview/licensing-and-provenance.md`](docs/00-overview/licensing-and-provenance.md).

## Licensing

Kooka Pictura is free software, licensed under the **GNU General Public
License v3.0 or later** (see [`LICENSE`](LICENSE)). It links the Qt 6
framework under **LGPL-3.0-or-later** and a set of permissively licensed
Rust crates. The resolved dependency licenses are listed in
[`THIRD-PARTY-LICENSES`](THIRD-PARTY-LICENSES); the required texts are under
[`LICENSES/`](LICENSES/).

## Icon assets

The project-authored desktop and website SVG icons and the fixed-color Qt
dropdown arrows use the
[MIT License](LICENSES/Kooka-Pictura-Icons-MIT.txt).
[`assets/icons/app-map.json`](assets/icons/app-map.json) ·
[`docs/dev/icon-provenance.md`](docs/dev/icon-provenance.md)

The GitHub and Discord marks used by the app come from Simple Icons v15
under CC0-1.0. Project cursor SVGs use the project artwork MIT license.


## Ported code

Parts of the engine are ported from **PhotoCraft**
(<https://github.com/storytold/photocraft>), Copyright (c) 2026 ArtCraft Team
and the PhotoCraft contributors, licensed under the MIT License or the Apache
License 2.0 at the recipient's option; Kooka Pictura takes it under the
**MIT License**. The ported code is `Filter ▸ Liquify` (the displacement
mesh, brush-dab model and resampling in
`crates/pictura-filters/src/distort/liquify.rs` and its submodules),
`Filter ▸ Artistic ▸ Palette Knife`
(`crates/pictura-filters/src/photorust/artistic/knife_glow_grain.rs`), and
`Edit ▸ Transform ▸ Warp` (the warp styles and Bezier mesh in
`crates/pictura-core/src/warp.rs` and `warp/`, the mesh resampler in
`crates/pictura-render/src/document_ops/layer_ops/warp.rs` and
`warp_raster.rs`, and the Warp-mode session in
`crates/pictura-app/src/cxxqt_object/impl_transform/warp.rs`). The
full license text is in [`LICENSES/photocraft.txt`](LICENSES/photocraft.txt).

The colour reconstruction of luminance/chroma OpenEXR images
(`crates/pictura-codec/src/openexr/luma_chroma.rs`) is ported from **OpenEXR**
(<https://github.com/AcademySoftwareFoundation/openexr>), Copyright (c)
Contributors to the OpenEXR Project, licensed under the **BSD 3-Clause
License**. The full license text is in
[`LICENSES/OpenEXR-BSD-3-Clause.txt`](LICENSES/OpenEXR-BSD-3-Clause.txt) and in
[`THIRD-PARTY-LICENSES`](THIRD-PARTY-LICENSES), which the packages install.
