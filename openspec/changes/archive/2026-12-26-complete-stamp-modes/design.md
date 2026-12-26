## Context

The same-mode rule follows docs/03-tools/clone-stamp-and-pattern-stamp.md and its [CS6 reference](https://help.adobe.com/archive/en/photoshop/cs6/photoshop_reference.pdf). Adobe documents [sampling other open documents](https://helpx.adobe.com/uk/photoshop/desktop/repair-retouch/heal-clone/set-sample-sources-for-cloning-and-healing.html) and the [Impressionist option](https://helpx.adobe.com/in/photoshop/using/painting-pattern.html).

## Decisions

Resolve each slot through its guarded view and generation at press time. Separate local and external bridge calls avoid aliasing mutable and shared references to a single view. Compare document modes before sampling and preserve the offset on refusal. Reuse the donor layer or composite snapshot and the usual stroke transform.

Apply a small deterministic displacement to groups of pattern pixels relative to the selected origin. This approximates the diffuse texture without a full-canvas allocation. Preserve the flag in preferences and recorded pattern strokes, defaulting to off.

## Risks

Adobe does not publish the jitter distribution. Tests compare repeatability and visible changes, without asserting pixel parity. A recorded external clone cannot resolve a donor in another session, so replay must decline it instead of sampling the target.
