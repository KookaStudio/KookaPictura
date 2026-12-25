# Design

## Context

The save path compares converted colors, packed rows or narrowed native samples at different granularities. CMYK composite output even restores matching pixels after a partial edit. The CMYK layer cache tests require zero forward conversions for both a known match and a known edit.

## Goals / Non-Goals

Centralize decisions for Lab, CMYK, Indexed, Bitmap, Duotone/legacy Multichannel and native-depth channels. Keep compression, section framing, channel-owned Multichannel, image resources and conversion mathematics unchanged.

## Decisions

1. Give SourceState and SourceChannels checked accessors for compatible samples. Check dimensions or layer rect, depth, channel id or index and expected length before conversion. Use packed row sizes for Bitmap and channel-specific dimensions for masks. Keep profile and palette conversion in the codec so core stays independent of color libraries.
2. Use a private codec module with composite and layer entry points. Dispatch by mode to existing conversion routines. Return the selected bytes and output mode where needed so header selection and plane emission agree. A generic per-plane equality predicate would lose coupled color channels and document-wide eligibility.
3. For Lab and CMYK compare the complete color set with the working RGB, excluding alpha. Keep approximate Lab inversion, profile-aware CMYK encoding, validated exact color mappings and per-pixel composite reuse. Compare native samples after narrowing and widen only incompatible or edited planes.
4. Evaluate Indexed palette, transparent index, optional merged data and grouped pixel layers together. Keep Bitmap row padding and extra-plane handling. Preserve Duotone mode data and legacy plate-count restrictions. Return the existing working-mode fallback when any required check fails.
5. Keep identity handling behind a validated relation. Bind the read-time match to the retained data, normalized working planes and conversion context. Certify only profile-free 8-bit CMYK by checking RGB against the plates before recording plane identities. A changed RGB digest proves an edit, while an equal digest with new storage requires forward comparison. Profiled layers and composites replay the read intent, black-point compensation and dither only under the matching ICC profile. Lab compares by forward conversion on every save to avoid retaining buffers or trusting unvalidated identities. A changed identity alone cannot prove a pixel edit. If evidence is missing or stale, compare by forward conversion. Keep cache metadata outside document equality and serialized bytes.

## Risks / Trade-offs

- Full snapshots can increase memory use. Share existing immutable storage and avoid duplicating native buffers solely for caching.
- Comparing only reopened RGB can conceal lost precision. Assert original plane bytes and header fields alongside decoded pixels.
- Repeating conversion in eligibility and emission can regress large saves. Reuse the decision and retain the existing conversion-count assertions.
