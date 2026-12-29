# Proposal: import-modern-abr-versions

## Why

Importing a Photoshop brush file fails with "unsupported ABR version at byte 0".
The decoder accepts only version 10.1, while Photoshop exports also use versions
6, 7 and 9 and subversion 2. A real 6.2 export shows two further faults: a
sample's bounds sit 264 bytes after its identifier in subversion 2, and the
identifier a brush refers to ends with a NUL, so it never matches its sample.

## What Changes

- `.abr` import accepts versions 6, 7, 9 and 10 with subversion 1 or 2.
- Sampled tips resolve when their identifier ends with a NUL.
- An empty section no longer raises the partial import question.
- A rejected version is named in the error.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `codec/preset-libraries`: the supported `.abr` versions.

## Impact

`pictura-codec` only. Versions 1 and 2, which use another layout, stay
unsupported. The Photoshop file that exposed the faults is not in the repository;
the test generates the same layout.
