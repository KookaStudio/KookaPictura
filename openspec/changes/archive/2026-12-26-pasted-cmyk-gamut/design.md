## Context

Adobe describes [selection paste](https://helpx.adobe.com/photoshop/desktop/make-selections/refine-modify-selections/copy-and-paste-selections.html) and [Photoshop colour modes](https://helpx.adobe.com/photoshop/desktop/adjust-color/choose-colors/color-modes-in-photoshop.html). The numerical reference here is Pictura's existing undithered CMYK mode conversion. Exact CS6 output remains unverified.

## Decisions

Check the source mode because CMYK documents work in RGB. Share the packed RGBA conversion and plate recording used by Place. Place keeps the embedded source unchanged. Paste writes the decoded RGB back into the temporary masked pixels before building the raster. Keep clip validation and mask refusal ahead of recording to avoid changing the document on rejected input.

## Risks

A second ICC conversion on save can shift colours. Test both the stored composite and a fresh render after reopening with dithering disabled. Partially transparent pixels can blend to new colours, so check their alpha and colour directly on the layer.

## Internal clipboard

The app keeps the full clip while mirroring RGBA to the system clipboard. Preserve the source CMYK profile bytes and the copied colours' known encodings there. For matching profiles, keep the working RGB and transfer retained layer plates within the copied bounds. The PSD writer checks retained plates against working pixels. External images and other profiles still use the destination conversion.
