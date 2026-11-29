## 1. Encoding

- [x] 1.1 Add `layer_effects/block.rs`: read `lmfx` (else `lfx2`) into the in-memory form and write `lmfx` for a repeated type, `lfx2` otherwise.
- [x] 1.2 Route `read_style` / `write_style`, the effect decoders, the shape stroke and the Styles presets through it.
- [x] 1.3 Make the presence checks, cache key, copy / paste / clear, rasterize and Create Layers aware of `lmfx`; allow repeat authoring on `lmfx`.

## 2. Verification

- [x] 2.1 Rust tests for the `lmfx` write, read, older Pictura lists, style commands, cache and the psd-tools oracle; update the imported-style Qt case.
- [x] 2.2 Update ROADMAP.md and PARITY.md; build once and run the touched suites.
