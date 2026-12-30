## Context

[Adobe CS6 layer style options](https://help.adobe.com/archive/en/photoshop/cs6/photoshop_reference.pdf#page=572) document dragging and Snap To Origin. Pattern and Texture describe opposite link conditions. Keep the existing renderer convention matching Texture, with linked patterns relative to the layer and unlinked patterns relative to the document. The general pattern guide mentions Satin and Glow, but the effect-specific tables in docs/05-layers/layer-styles.md give Texture only to Bevel & Emboss. Neither the CS6 descriptions nor [Adobe’s overview](https://helpx.adobe.com/photoshop/desktop/create-manage-layers/apply-layer-effects/layer-style-effects-and-options-overview.html) establish separate Satin or Glow texture controls. Those remain outside this change.

## Decisions

Store pixel offsets with each effect using the existing phase point convention. Reuse the dialog preview transaction and zoom-aware canvas drag. Zero offset restores the original anchor without editing scale, pattern choice or link state. Keep bevel relief an approximation.
