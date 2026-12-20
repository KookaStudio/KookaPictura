
# Design

## Representation and admission

Keep one retained 8-bit gray plane and the existing opaque Duotone mode data. Valid flat version 1 mode-8 documents derive a three-plane working RGB preview from their gray samples. The retained gray stays authoritative for file write and plate separation. Unrecognized or unsupported mode data and layered legacy files keep the previous grayscale normalization and raw bytes. Saving a flat unchanged imported document reuses its original block. If an ordinary edit makes the RGB composite diverge from its retained Duotone preview, preserve the current working-mode save fallback. Preserve valid extra-channel samples and names where mode 8 header capacity permits.

Prepare a flat 8-bit plate from eligible Grayscale using the usual white matte and flatten behavior. Keep the existing document transaction and pre-preview snapshot so cancellation preserves document, history and associated path. Never expose a mutable preview in saved history. Refuse an unavailable source, malformed options, unsupported encodings, dimensions that cannot be represented, insufficient admission for a preview, and spot-plate count overflow before publishing. Retain document state unchanged on those refusals. Use row or tiled storage and a 256-entry lookup rather than per-pixel interpolation on every refresh.

## Inks and settings

Use the version 1 Adobe Duotone settings record with four color, name and curve slots and eleven overprint slots. Preserve active color records for supported RGB, HSB, CMYK, Lab and Grayscale spaces. Write selected picker colors using the standard RGB ColorStruct. Use the shared MacRoman decoder and validate the 63-byte Pascal name bound. Enforce .ADO length before parsing and use an atomic settings write. Require only documented endpoint values and -1 interior omissions. Map gray 255 to 0% input and gray 0 to 100%. The fixed input coordinates are 0, 5, 10, 20, 30, 40, 50, 60, 70, 80, 90, 95 and 100%. Linear interpolation between defined points is a Pictura approximation.

Pictura labels and enumerates overprints by increasing participating-ink bit mask, retaining the relative slots of lower ink counts. Adobe publishes the count and record shape but does not state combination order. Preset and PSD tests exercise all in-app combinations and retain imported bytes. Exact Adobe ordering for multi-ink presets remains a compatibility check. Default colors for combined solids use a multiplicative model. The tint preview weights the solid color associated with each subset of inks by its estimated coverage from independent tints. An overprint swatch replaces only the display color for that subset. This approximation never changes the gray plane or separation percentages.

## App behavior

Use Qt's existing document-modal patterns and shared Color Picker. A type selector shows one to four named ink rows. A curve dialog supplies editable fixed-position percentage fields and a graph. An Overprint Colors dialog shows every active combination. Recorded Pictura actions carry bounded .ADO bytes and use the same validated conversion. The options dialog owns the settings until acceptance and uses the existing mode preview lifecycle across Preview toggles, cancellation and commit. Accepting unchanged Options adds no history. Reuse the Multichannel channel-owned representation and its existing channel naming and DisplayInfo for spot plates. The PSD spot-channel polarity uses 0 for full ink and 255 for paper. Convert to Grayscale from the retained gray and to RGB from the visible tint on supported flat Duotone.

## Sources

- [Adobe Duotone controls and ink curves](https://helpx.adobe.com/ph_fil/photoshop/using/duotones.html)
- [Adobe Photoshop file format documentation](https://www.adobe.com/devnet-apps/photoshop/fileformatashtml/)
- [Real World Adobe Photoshop CS3, Duotone Curve fields](https://ptgmedia.pearsoncmg.com/imprint_downloads/peachpit/peachpit/bookreg/web_spotcolors_ch13.pdf#page=14)
