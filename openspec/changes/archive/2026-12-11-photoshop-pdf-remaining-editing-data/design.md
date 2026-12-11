# Design

## Context

The references are Photoshop CC 2015 PDFs under `PICTURA_PDF_CORPUS`, never
committed. Their XMP packets (`pdf_from_fotoshop.pdf`, `pdf_test3_fromPS.pdf`)
put these properties in the `http://ns.adobe.com/photoshop/1.0/` namespace:

```xml
<photoshop:ColorMode>3</photoshop:ColorMode>
<photoshop:ICCProfile>sRGB IEC61966-2.1</photoshop:ICCProfile>
<photoshop:TextLayers>
  <rdf:Bag>
    <rdf:li rdf:parseType="Resource">
      <photoshop:LayerName>FROM PS</photoshop:LayerName>
      <photoshop:LayerText>FROM PS</photoshop:LayerText>
    </rdf:li>
    ...
```

Decoding the same files' `Layr` records shows that `TextLayers` lists only the
layers with a `TySh` block, bottom first. `LayerName` is the layer's name and
`LayerText` is the text without the descriptor's trailing NUL. An empty text is
written as `<photoshop:LayerText/>`. In `pdf_test3_fromPS.pdf`, one entry is
named "Layer 2" while its layer record has an empty name. That looks like XMP
left over from an earlier save, and it is not copied.

## Decisions

### D1. Properties follow the Adobe data

The `photoshop:` description is written only when `/AdobePhotoshop` is written,
because it describes Photoshop's editing data:

- `ColorMode` is the PSD mode number from the split data.
- `ICCProfile` is the description of the ICC resource in that data, when there
  is one.
- `TextLayers` lists the type layers of the document the payload is made from,
  depth-first and bottom-first, the order of the layer records. It is empty when
  Layers is off, because the payload then has no layers. The bag is left out
  when there are no type layers, as Photoshop does.

The type layers come from the document model rather than from the `TySh`
bytes. The payload is serialized from that same model, so both list the same
layers.

### D2. PDF/A-1b leaves them out

PDF/A-1 allows only predefined XMP schemas without an extension schema, and
`TextLayers` was not predefined. A PDF/A-1b file therefore carries no
`photoshop:` description.

### D3. References

The owner saved one Photoshop CC 2015 PDF per case, with Preserve Photoshop
Editing Capabilities on: RGB + alpha, RGB + spot, Indexed, Duotone, and Bitmap.
Photoshop offers no Photoshop PDF format for a Multichannel document (only PSD,
PSB, EPS, and Raw), and Pictura already refuses it, so Multichannel has no
editing data in either application.

### D4. Bitmap and Indexed are flat

Photoshop allows no layers in Bitmap and Indexed documents. In both references,
`StandardImageFileData` holds only an `FMsk` block, with no `Layr` or `LMsk`.
The writer does the same: for these modes it copies only the payload's `FMsk`.
Every one of the seven Photoshop references carries `FMsk`, so the writer
appends Photoshop's default (`0000 ffff 0000 0000 0000 0032`, red at 50%)
whenever the payload has none, in every mode.

### D5. Composites per mode

- **Bitmap** is a 1-bit `DeviceGray` image with `/Filter /CCITTFaxDecode` and
  `/DecodeParms << /BlackIs1 false /Columns w /K -1 >>`, which is Group 4. The
  existing T.6 encoder writes it. A new T.6 decoder, its inverse, reads it back,
  and it decodes the reference's Group 4 stream.
- **Indexed** is `[/Indexed base 255 lookup]`. The base is the palette's
  ICC profile, or `DeviceRGB`. The lookup is the PSD's plane-major palette,
  interleaved. `/Private` also carries `/TransparentIndex`: the document's
  Transparency Index resource (1047) when it has one, otherwise 255, the value
  Photoshop wrote for a document without one.
- **Duotone** is `[/Indexed [/DeviceN [inks… /None /None /None] alternate tint
  << /Colorants … >>] 255 lookup]`, and the Duotone Options travel as image
  resource 1018, because the PDF layout has no colour-mode-data section. The
  reader rebuilds the PSD's colour-mode data from that resource. In the
  reference, each lookup entry is the ink amounts followed by an RGB preview in
  the three `None` slots, and the tint transform `{5 3 roll pop pop}` keeps only
  the preview.

### D6. The Duotone lookup is approximate

Adobe's duotone rendering is unpublished. The writer takes each ink's amount
from its 13-point transfer curve, interpolated linearly, where gray 0 is full
ink. It computes the preview by multiplying the inks as filters over paper,
using each ink's colour as the channel preview shows it. Colour-book inks have
no colour the writer can resolve, so they preview as black. The alternate space
is `DeviceRGB`, and each colorant is a `Separation` with a Type 2 function from
white to its preview colour. Photoshop wrote `CalRGB` and Type 4 functions;
both describe the same appearance. Pictura keeps a real Duotone only while the
document is flat and unedited. An edited duotone is written as RGB, which the
existing subset already covers.

### D7. Alpha and spot channels

The RGB + alpha, RGB + spot, and two-alphas-plus-spot references were saved
both as a PDF and, for the last, as a PSD of the same document. Comparing the
two fixes every field:

- Photoshop's editing data carries no 1006, 1045, 1053, or 1077 resource. An
  `Alph` block after `FMsk` replaces them. It holds the total channel count
  (colours + extras), the extra count, and one record per extra channel in the
  PSD's channel order.
- A record is its length, its index (colours + position), a word that is 0
  only for a Masked Areas alpha (-1 for Selected Areas and spot), and tagged
  items, each starting on a 4-byte boundary:
  - `name`: the 1045 name without its NUL;
  - `kind`: `prot`, `sele`, or `spot`, from the 1077 mode;
  - `opac`: the 1077 percentage as a byte, 50% → 0x80, 30% → 0x4D;
  - `colr`: the 1077 colour struct, including colour-book space 3060;
  - `id  `: the 1053 identifier;
  - `data`, for alphas only: a rect, compression 3, and the rect's rows zipped
    with prediction. The rows hold the PSD's own values. Outside the rect,
    Photoshop's alphas are 0 for Masked Areas and 255 for Selected Areas.
    The writer always uses the whole canvas as the rect, so it never relies
    on a background value. The reader honours the rect.
- The block is padded to 4 bytes inside its length.
- Spot pixels live in `/Private /SpotChannels << /N n /XObject << … >> >>`.
  Each image is 8-bit, Flate with predictor 2, `/Indexed` over
  `[/Separation name alternate tint]` with a 255→0 lookup, so the samples are
  the PSD's stored values. The writer uses `DeviceRGB` with a Type 2 tint from
  the channel's preview colour (colour-book inks preview as black) and names
  the images `Im0`, `Im1`, …. Photoshop wrote `Im2` for its single spot, and a
  reader resolves the images by order.

Only 8-bit Gray, RGB, CMYK, Lab, and Duotone payloads get the block: every
reference is 8-bit, and Photoshop has no channels in Bitmap or Indexed. A
16-bit payload's channels stay in `/Pictura`. The PDF writer passes the
payload's own channel count to the split, because Pictura's PSD stores an RGBA
composite as a fourth plane with no marker. That plane is transparency, not a
channel. Pictura's own PSD reader has long reopened it as an extra channel;
that is the `/Pictura` payload's behaviour and outside this change.

## Risks / ceiling

- ponytail: `LayerText` is the full text. The references are short, so they do
  not show whether Photoshop truncates long text.
- ponytail: the Bitmap encoder holds one flag per pixel.
- The second record word is inferred from five records (0 only for Masked
  Areas); a Photoshop check confirms it.
- No CI test can open the file in Photoshop. The owner checks it by hand, and
  P-FMT-10 moves only after that.
