# Availability audit

The owner approved using the Adobe CS6 reference for conflicts and preserving
existing behaviour for unconfirmed cells. The [CS6 reference PDF](https://help.adobe.com/archive/en/photoshop/cs6/photoshop_reference.pdf), pp. 148, 452 and 551, establishes the 32-bpc support list, Bitmap Paint Bucket restriction, and Filter Gallery limitations.

| Area | Decision and boundary |
|---|---|
| Filter controls | Apply the per-filter rules to the existing unconditional UI requirements and to Gallery; preserve all other behavior. |
| Difference Clouds | The HDR list explicitly includes it at 32 bpc despite its omission from the filter overview. |
| Inferred filter depth cells | Field/Iris/Tilt-Shift, Blur Gallery workspace, Oil Paint and Lighting Effects retain existing behavior pending confirmation; the previously shipped Adaptive Wide Angle gate is preserved. |
| Later filters | Preserve existing availability for Path Blur, Spin Blur and other post-CS6 extensions when no documented rule applies. |
| Paint Bucket | Refuse Bitmap; preserve existing Indexed behavior because the source does not establish a rule. |
| Blur/Sharpen/Smudge | The manual lists them at 32 bpc; do not disable them because of an omitted list. The current native retouch engine refuses 16/32-bit strokes, preserving pixels. Preserve existing Bitmap/Indexed behavior where the rule is unconfirmed. |
| Selection Save/Load | The manual includes these commands at 32 bpc; preserve them, distinguishing command availability from native channel support. |
| Brush/Pencil and Gradient paint modes | At 32 bpc the CS6 subset excludes Behind and Clear; the currently implemented Normal, Dissolve and Multiply remain eligible. The native engine remains the independent precision limit. |
| Color Replacement | Preserve the shipped Pictura 32-bpc subset despite the contradictory HDR overview. |
| Direct adjustments | The 32-bpc list excludes Curves and Shadow/Highlight and differs from the list for adjustment layers, which includes Vibrance. |
| HDR Toning and Vibrance mode details | Preserve existing behavior for unconfirmed cells; do not claim verified parity. |
| Healing | The manual p. 100 permits every toolbox tool except Art History at 16 bpc; its HDR list excludes Healing and Spot Healing at 32. Existing native implementation ceilings remain independent. |
| Native support | Availability never implies that native precision or channel formats are implemented. Keep existing narrower execution ceilings and do not silently convert. |

`filter_document_takes`/`depth_refusal` already gates Adaptive Wide Angle,
Vanishing Point and Lens Correction; normal and asynchronous commits use it.
`filter_kind_supported` recognizes command kinds, not document eligibility.
The blend-mode authoring rules already specified in
`openspec/specs/compositing/blend-modes/spec.md` must be preserved.
