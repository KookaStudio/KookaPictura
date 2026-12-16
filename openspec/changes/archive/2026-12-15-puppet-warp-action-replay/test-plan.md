# Puppet Warp Action replay test plan

| Scenario | Steps | Expected result | Coverage |
|---|---|---|---|
| `puppet-action-record` | Install a recording sink, apply a deformation, then open and cancel a second session. | One `edit.puppet.warp` step with version, options, and relative pins; the cancel records nothing. | `tst_puppet_warp::actionRecord`, `pictura-app::replay_encode_is_relative_to_bounds` |
| `puppet-action-replay` | Record an applied deformation, undo it, replay the step without the modal control. | The image equals the interactive result and history grows by one. | `tst_puppet_warp::actionReplay`, `pictura-app::replay_round_trips_the_spec` |
| `puppet-action-relative` | Decode recorded pins against a target of different size. | Each pin lands at the same fraction of the new bounds. | `pictura-app::replay_decode_scales_to_new_bounds` |
| `puppet-action-modal` | Replay with the modal control on, apply from the workspace; replay again and cancel. | The workspace shows the recorded pins and options; Apply commits and returns params; Cancel fails the step and leaves the document unchanged. | `tst_puppet_warp::actionModalReplay` |
| `puppet-action-refuse` | Replay malformed, newer-version, off-mesh, and identity payloads and replay with no eligible target. | Each replay fails with a named reason; image and history are unchanged. | `tst_puppet_warp::actionReplayRefused`, `pictura-app::replay_decode_rejects_malformed_payloads` |
