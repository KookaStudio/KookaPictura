## Context

#695 keeps a repeatable effect's first instance under its plain class key (`IrSh`, `FrFX`, …) and the rest in a `pictura*Instances` list inside `lfx2`. Every reader and writer goes through `read_style` / `write_style` (authoring) or a decoder's own `lfx2` read (rendering).

## Decisions

- **One block module.** `layer_effects/block.rs` is the only reader and writer of the effects descriptor. It keeps #695's in-memory form, so authoring, instance editing and the compositor are unchanged; only the disk encoding moves.
- **Read.** `lmfx` when present, else `lfx2`. In `lmfx`, each `*Multi` list becomes the plain key (first entry) plus the Pictura list (the rest); `numModifyingFX`, which `lfx2` does not carry, is dropped. An `lfx2` is taken as is, so #695's lists still read.
- **Write.** If any Pictura list is non-empty the style is written as `lmfx`: every repeatable type present becomes its `*Multi` list at the first instance's position, and the Pictura lists disappear. Otherwise `lfx2` without them. The written block replaces both blocks and keeps the position of the one it replaces. ag-psd writes one block or the other, and psd-tools reads `lfx2` first, so writing both would hide the extra instances.
- **Presets.** New Style reads whichever block is present; applying a style whose descriptor has a `*Multi` list writes `lmfx`.
- **Shape stroke.** The shape stroke is the first Stroke instance; replacing it keeps later instances, and removing it promotes the next.

## Risks

- ponytail: `numModifyingFX` is not written; ag-psd and psd-tools do not need it, and whether Photoshop CC requires it is unverified (the PR leaves a reviewer check against Photoshop CC).
- The order within a type is #695's and is unverified against Photoshop.
