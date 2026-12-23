# Test plan

One row per spec scenario. The scenarios describe GitHub-hosted macOS runners
and release uploads, which no local suite or Linux runner can exercise. The
workflow's own steps make each check, and the Release PR dry run (or
`gh workflow run macos.yml --ref ci/1894-intel-macos-runner -f tag=<existing tag>`)
is the verification run.

| Scenario | Steps | Expected result | Coverage |
|---|---|---|---|
| The application compiles on macOS | Read the bundle step log of both matrix legs. | Both legs produce `pictura.app` with no system Little CMS. | manual: needs the macOS runners, and the workflow's build step makes the check |
| The self-test passes on macOS | Read the "Smoke-check the deployed bundle" step of both legs. | Both exit 0 with `SUMMARY passed=<n> failed=0`. | manual: needs the macOS runners, and the workflow's smoke step makes the check |
| The bundle declares its minimum OS | Read the minimum-OS check in the composite action and the mounted check in both legs. | `minos` is `13.0` in both legs. | manual: needs macOS `otool`, and the workflow checks it in both legs |
| The DMG runs on a supported Mac | Open the arm64 DMG on an Apple Silicon Mac running macOS 13 or later and run the self-test. | It exits 0 with `failed=0`. | manual: needs a physical Apple Silicon Mac |
| `intel-dry-run-artifacts` | Open the run summary of a Release PR or dispatched run. | The `macos` and `macos-x86_64` artifacts hold `…-macOS.dmg` and `…-macOS-x86_64.dmg`. | manual: needs GitHub-hosted macOS runners and the Actions artifact store |
| `intel-slice-and-minos` | Read the "Smoke-check the mounted DMG" step of the x86_64 leg. | `lipo -archs` includes `x86_64`, and `minos` is `13.0`. | manual: needs the `macos-26-intel` runner, and the workflow step fails otherwise |
| `intel-mounted-selftest` | Read the same step's self-test output and `otool -L` check. | `SUMMARY passed=<n> failed=0`, and no `$QT_ROOT_DIR` reference. | manual: needs the `macos-26-intel` runner, and the workflow step fails otherwise |
| `intel-not-published` | After the next release, list its assets with `gh release view vX.Y.Z`. | `KookaPictura-X.Y.Z-macOS.dmg` is present and no `-x86_64` DMG is. | manual: needs a real release tag, and the upload job downloads only the `macos` artifact |
