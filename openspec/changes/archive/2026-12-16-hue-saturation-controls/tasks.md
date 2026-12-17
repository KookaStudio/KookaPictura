## 1. Test sources

- [x] 1.1 Add engine tests for absolute Colorize, red at 0 degrees, ignored ranges, and band weighting.
- [x] 1.2 Add codec tests for `hue2` Colorize flag/triple and range-band round-trip, including legacy fallback.
- [x] 1.3 Add renderer tests for Colorize layout, reset, and band edit validation.
- [x] 1.4 Add Qt tests for dialog Colorize, presets, range bar drags and names, eyedroppers, on-image tool, and Properties panel Colorize.

## 2. Implementation

- [x] 2.1 Extend the Hue/Saturation engine model, validation, and kernel for Colorize and band helpers.
- [x] 2.2 Encode and decode Colorize and range bands in the PSD `hue2` codec.
- [x] 2.3 Expose Colorize controls, band helpers, and built-in presets through renderer params and the app bridge.
- [x] 2.4 Build the dialog's ColorRangeBar, eyedroppers, on-image tool, Colorize controls, and dynamic range names.
- [x] 2.5 Wire Properties panel Colorize editing and reset.

## 3. Follow-up

- [x] 3.1 Compile and run the affected tests and repository gates.
- [x] 3.2 Update ROADMAP, PARITY, and the parity-gap register, then archive this change.
