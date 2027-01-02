# Test plan

| Scenario | Steps | Expected | Coverage |
| --- | --- | --- | --- |
| `home_denied` | Run the sandbox probe after installation against fresh home fixtures | App storage works and neither raw host path is readable | `check-flatpak-portals::check_confinement` |
| `desktop_grants` | Run python3 scripts/check-flatpak-portals.py --desktop, open the printed PNG, save as the printed PSD and quit | Both files exported, PSD dimensions match, sibling remains private | manual: requires interactive consent on a desktop with a file chooser portal |
| `portal_fallback` | Set the Flatpak marker and cancel both offscreen dialogs | Native dialogs allowed, empty selections | `tst_flatpak_portals::fallbackCancellation` |
