## 1. Scenario coverage

- [x] 1.1 Add the engine, codec, renderer, app, and Qt tests named in `test-plan.md` for native depth, vector masks, and Smart Objects.
- [x] 1.2 Extend the existing Puppet Warp eligibility, preview, apply, and undo tests to the new target kinds.

## 2. Implementation

- [x] 2.1 Make the mesh rasterizer depth-generic and add a forward source-point map.
- [x] 2.2 Add Puppet Warp Smart Filter options to `pictura-codec` and decode/apply them in `pictura-render`.
- [x] 2.3 Extend the app target binding, source snapshot, preview, and commit for retained native rasters and masks.
- [x] 2.4 Add vector-mask targeting and subpath deformation.
- [x] 2.5 Add embedded Smart Object targeting with a non-destructive Smart Filter commit.
- [x] 2.6 Update `ROADMAP.md` and `PARITY.md` for the shipped targets; record Action replay as deferred.

## 3. Verification

- [x] 3.1 Run focused Rust and Qt checks under the build lock.
- [x] 3.2 Run `openspec validate --all --strict` and the fast verification gate.
- [x] 3.3 Complete the manual desktop gesture smoke on a 16-bit layer and a Smart Object.
