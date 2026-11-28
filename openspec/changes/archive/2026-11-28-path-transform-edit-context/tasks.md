## 1. Edit target and menu

- [x] 1.1 Write Qt regressions for real menu dispatch, Ctrl+T across focus changes without opening the menu, target locks, undo, Pen whole-path, component subset and Points contexts.
- [x] 1.2 Resolve path context and route canonical Edit commands without changing layer admission.
- [x] 1.3 Present contextual labels, submenu rows and shortcut availability.
- [x] 1.4 Complete the source review and apply its findings.

## 2. Verification

- [x] 2.1 Run the scoped Qt tests and package an optimized smoke build.

Mac Docker verified source `95fdd8271834bde9cde041a43505096655324d4e` against master
`d87e35b62c9fb8a7fdfbb329d0714bd3da5864fc`. The optimized Arch Linux x86-64
RelWithDebInfo app used the shared Qt Test shell, with eight container CPUs
and a 100% Pictura CPU budget. CTest passed all 21 scoped suites in 10.16 s.
The 21 JUnit reports contain 335 entries with zero failures or skips.
Rust formatting, strict OpenSpec validation (557 items), the archived scenario plan,
and the archive, parity, file-size, and repository guards passed.

The bundled launcher self-test recorded 466 passes, zero failures, and one skip.
The launcher and the XCB, Wayland, and offscreen plugins passed linkage checks,
including sourcing the shared shell from the packaged runtime. The package
SHA-256 was `27a0303d5e8191c2575a7f87b64a3971fa2d76514e3bca30a03f8c8d055b0717`
and matched on the Mac and after transfer. The archived plan has no manual rows.
