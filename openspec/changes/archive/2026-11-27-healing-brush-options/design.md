# Design

## Context

The current options bar carries Type and Aligned only. HealStroke collects coverage on the active layer; heal_layer materializes three byte planes as RGBA, so it cannot safely handle other channel layouts or depths. Clone Source transforms and overlays are being added by #537, while #536 modifies Alt handling.

## Goals / Non-Goals

**Goals:** Implement the documented controls, sampling and native-channel behavior while retaining atomic commits and respecting the existing shared Clone Source implementation.

**Non-Goals:** Reimplement #537's transforms or overlay, replace the approximate solver with Adobe's closed implementation, or add 16/32-bit healing.

## Decisions

- Integrate on top of #537 after its source-ready changes merge; preserve #536's tool-specific Alt precedence. Reusing the shared source state avoids competing sample anchors and transforms.
- Carry separate per-tool options from the bar to the stroke and resolve source surfaces using the existing sampling and pattern facilities. A composite source is read independently from the target so empty-layer retouching can write to the active layer.
- Generalize the solver's color-channel processing and destination writes to the document's native byte channels. Reject unsupported depth before creating a live session; silently using the byte preview would corrupt higher-depth data.
- Apply the selected blend mode and coverage at commit while preserving selection and transparency locks. Feed the selection into solver boundary handling to prevent outside-color bleed. Refuse a pattern unable to supply texture without editing or adding history. Replace needs explicit texture-preserving soft edges rather than an alias for Normal.

The mode list follows the Healing Brush list in [Adobe Photoshop CS Help](https://pdf.dfcfw.com/pdf/H2_AN201711181050202608_01.pdf) (Normal, Multiply, Screen, Darken, Lighten, Color and Luminosity, plus Replace); the project contract says CS6 carries the tools forward unchanged. A [CS6 Spot Healing reference](https://helion.pl/pobierz-fragment/photoshop-cs6-cs6-pl-nieoficjalny-podrecznik-lesa-snider%2Cpcs6np/pdf) lists the same modes.

Whole-surface composite and cross-document sampling is temporarily limited to 4,194,304 source pixels and visibly refused above that ceiling; bounded sampling remains a parity gap.

Normalized native documents and layers with retained native color stores are refused until native editing and working-preview synchronization are supported. Higher-depth sampled sources are refused.

## Risks / Trade-offs

- [Shared files change in #537/#536] → integrate their source first and review the combined press and source paths.
- [Composite sampling and pattern geometry] → exercise offsets, empty targets and adjustment layers with distinct source pixels.
- [Native color compositing] → refuse composite scopes, patterns, cross-document sources and non-Normal modes on CMYK, Lab and multichannel documents until native semantics are defined; #538 remains open for this gap.
- [Cross-document grayscale] → the documented exception lacks a channel mapping; refuse different-mode sources visibly until an oracle resolves it. This is a temporary parity gap.
- [Shared healing helper] → isolate changes to the brush path or cover existing Patch, Content-Aware Move and Red Eye callers when modifying their shared helper.
- [Blend mode inventory] → the identified CS6 modes are implemented; the complete list remains unverified and is tracked as a parity gap.
- [Closed healing algorithm] → assert behavioral properties; do not claim pixel parity with Adobe.
- [Large surface allocation] → restrict source materialization to the necessary bounded windows where the existing compositing APIs permit it.
