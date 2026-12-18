# Pictura Raw

Pictura Raw is the built-in photo developer. It edits tone, colour and detail in one window, with a
histogram that updates as you work. It opens in two ways: **File ▸ Open…** on a camera raw file
develops the file in Pictura Raw first, and **Filter ▸ Pictura Raw…** edits an image that is already open.

## Opening a raw file

Choose **File ▸ Open…** and pick a raw file (the **Camera Raw** file type lists DNG, CR2, CR3, NEF, ARW,
ORF, ORI, RW2, RWL, RAW and RAF). Pictura Raw opens with the photo at its as-shot white balance. Click **OK** to
open it as a 16-bit image. **Done** keeps your settings for the file and closes the window without opening
it, and **Save Image…** in the same window writes a DNG copy instead.

A raw file only opens if Pictura has colour for its camera; see **Supported cameras** below.
Any other camera is refused, and the message names it. If your camera is missing, convert the file to
DNG with your camera maker's software or another converter: a DNG carries its own colour, so it opens
whatever camera took it.

![The Basic tab, with exposure raised to 0.60 and contrast to 25](images/raw-basic.jpg)

## The window

The title bar shows the document's file name and the active layer's name, such as
`IMG_6328.DNG - Background`. The window opens at about 90% of the main window's height, centred and
kept inside the screen, and can still be resized or maximised. The photo is at the left, with a
**toolbar** above it and a **histogram** at the top right.

The toolbar carries the Camera Raw tools. **Zoom** (click the photo, or Alt-click to zoom out),
**Hand** (drag a zoomed photo to pan), **White Balance** (click a neutral area to set Temperature
and Tint) and **Color Sampler** (click to place numbered samples, with the last sample's RGB in the
status bar) act directly on the preview. **Targeted Adjustment** drags over the preview to adjust
the active Tone Curve region or HSL/Grayscale colour range. **Crop** drags a crop rectangle (click
without dragging to reset); **Straighten** drags across the image to set the straighten angle;
**Rotate** turns the image in 90° steps. **Adjustment Brush**, **Graduated Filter** and **Radial
Filter** use the local-adjustment controls that appear below the toolbar for exposure, contrast,
highlights, shadows, saturation, temperature, tint and clarity. **Spot Removal** clicks or drags
over a blemish to heal it from nearby pixels, and **Red Eye** drags a box around a red pupil with
Pupil Size and Darken controls.

Click **Fit** or the **−** and **+** buttons to change the zoom, or turn the mouse wheel over the
photo. Hover the photo to read the pixel's **R**, **G** and **B** values under the histogram; the
camera's f-number, shutter speed, ISO and focal length appear beside them when the file carries
them. **Preview** toggles between the current edits and the starting image. **Shadows** and
**Highlights** at the bottom show where the picture is clipped. The status bar below the photo
shows the file name, colour space, bit depth, dimensions, resolution and file size. Drag the
bottom-right corner to resize the window. Click **OK** to apply or **Cancel** to leave the
picture alone. Crop, straighten, rotate and the local tools are stored in the Pictura Raw
settings, so they round-trip through the sidecar, Camera Raw database, DNG XMP and Smart Filter.

Eleven tabs run along the top of the controls, and the panel column scrolls on short windows.

## Basic

White balance (**Temperature** and **Tint**), then **Exposure**, **Contrast**, **Highlights**, **Shadows**, **Whites**,
**Blacks**, **Clarity**, **Vibrance** and **Saturation**. **Auto** sets a starting point, and **Default** resets it.

## Tone Curve

![Tone Curve](images/raw-tab2.jpg)

A curve with **Parametric** and **Point** pages. The parametric page has Highlights, Lights, Darks and
Shadows sliders and three split controls.

## Detail

![Detail](images/raw-tab3.jpg)

**Sharpening** (Amount, Radius, Detail, Masking) and **Noise Reduction** (Luminance and Color, each with detail and
smoothness settings).

## HSL / Grayscale

![HSL](images/raw-tab4.jpg)

Change the **Hue**, **Saturation** or **Luminance** of Reds, Oranges, Yellows, Greens, Aquas, Blues, Purples and
Magentas separately. Tick **Convert to Grayscale** for a mixer for black and white.

## Split Toning

![Split Toning](images/raw-tab5.jpg)

Tints the **Highlights** and **Shadows** with different colours, with a **Balance** slider between them. A
positive Balance favours the highlights and a negative one the shadows, and each Saturation slider shows the
colour it adds.

## Lens Corrections

![Lens Corrections](images/raw-tab6.jpg)

**Distortion**, **Defringe** for purple and green fringes, and **Vignetting**. A note on the page says that Upright
has moved to the Transform tool.

## Transform

Correct vertical and horizontal keystone, rotation, aspect, scale and X and Y offset. **Upright**
offers Off, Auto, Level, Vertical and Full approximations; these controls are behaviourally
approximate rather than lens-profile analysis.

## Effects

![Effects](images/raw-tab7.jpg)

**Dehaze**, film **Grain**, and **Post Crop Vignetting** with its Amount, Midpoint, Roundness and Feather.

## Camera Calibration

![Camera Calibration](images/raw-tab8.jpg)

Choose the **Process** version and camera profile, then adjust the primary colours (Red, Green and Blue Hue and
Saturation) and the **Shadows Tint**.

## Presets

A list of built-in looks (**Default**, **Natural**, **Landscape**, **Portrait**, **Black & White**,
**Punch** and **Dramatic**). Click one to write its settings into the tabs and refresh the preview.
Saved user presets are not available yet.

## Snapshots

**New Snapshot** stores the current settings under a numbered name. Click a snapshot in the list
to restore it; **Delete** removes the selected snapshot. Snapshots last for the dialog session and
are not written to the file.

## Rendering notes

Pictura Raw develops a DNG through its own colour matrix, `AsShotNeutral` white balance,
`BaselineExposure` and any embedded `ProfileToneCurve`. It does not read Adobe camera profiles
(DCP), so default contrast and colour are an approximation of Adobe Camera Raw rather than a
measured match.

## Supported cameras

**DNG** files open from any camera, because a DNG carries its own colour information. That includes
compressed, lossy and floating-point DNGs and DNGs from cameras with four-colour sensors. Other raw files
open from the cameras below. A camera marked * has approximate colour, because no published sensor
measurements exist for it: it is matched to the camera's own JPEGs, or it borrows the colour of a camera
with the same sensor. Names after a slash are the same camera sold under another name.

### Canon (CR2 and CR3)

| Type | Cameras |
|---|---|
| EOS R mirrorless | EOS R, RP, R1\*, R3\*, R5, R5 C, R5 Mark II, R6, R6 Mark II, R6 Mark III\*, R7\*, R8, R8 Mark II\*, R10, R50, R50 V\*, R100\* |
| EOS DSLR | EOS-1Ds Mark II, 1Ds Mark III, 1D X Mark II, 1D X Mark III\*, 5D, 5D Mark II, 5D Mark III, 5D Mark IV, 5DS, 5DS R, 6D Mark II, 7D\*, 60D\*, 90D\*, 100D / Rebel SL1 / Kiss X7, 200D / Rebel SL2 / Kiss X9, 250D / 200D II / Rebel SL3 / Kiss X10, 400D / Rebel XTi / Kiss X, 550D\* / Rebel T2i / Kiss X4, 600D / Rebel T3i / Kiss X5, 850D\* / Rebel T8i / Kiss X10i, 1200D\* / Rebel T5 / Kiss X70 |
| EOS M | EOS M, M50\* / Kiss M, M50 Mark II\* / Kiss M2, M6 Mark II\*, M200\* |
| PowerShot | G1 X Mark III\*, G5 X Mark II\*, G7 X Mark III\*, S90, SX70 HS\*, V1\* |

CR3 files open in both the full-quality and the compressed C-RAW setting. The small and medium CR2
raws (sRAW and mRAW) are not supported yet, and the EOS 1100D / Rebel T3 / Kiss X50 has no colour yet.

### Nikon (NEF)

D70, D100\*, D200, D700, D800, D800E, D810, D850, D3300, D5100, D5300, D7000, D7100\*, Z 6II, Z f,
Coolpix P7100\*.

### Sony (ARW)

α7 III, α7 IV, α7C II, α7R II, α7R III, α7R IIIA, α7R IV, α7R IVA, α7R V, α7S II, α7S III, α9, α6300\*,
α6400, RX100 IV. Small and medium raws and the oldest ARW 1.0 files are not supported.

### Panasonic Lumix (RW2, RWL and RAW)

DC-GX9, DC-GH5S\*, DC-GH6\*, DC-S1\*, DC-S5\*, DMC-G1\*, DMC-GM1\* / GM1S, DMC-FZ18\*, DMC-FZ28\*,
DMC-ZS100\* / TZ100 / TZ101 / TZ110.

### Fujifilm (RAF)

Every Fujifilm camera has approximate colour, matched to the camera's standard (Provia) JPEGs. Some
cameras share the colour of another camera with the same sensor. Uncompressed and compressed RAF files
open, from X-Trans, ordinary Bayer, SuperCCD and EXR sensors; SuperCCD SR cameras merge their second
sensor frame for extra highlight detail.

| Type | Cameras |
|---|---|
| X mirrorless | X-A1\*, X-A2\*, X-A3\*, X-A5\*, X-A7\*, X-A10\*, X-E1\*, X-E2\*, X-E2S\*, X-E3\*, X-E4\*, X-H1\*, X-H2\*, X-H2S\*, X-M1\*, X-Pro1\*, X-Pro2\*, X-Pro3\*, X-S10\*, X-S20\*, X-T1\*, X-T2\*, X-T3\*, X-T4\*, X-T5\*, X-T10\*, X-T20\*, X-T30\*, X-T30 II\*, X-T100\*, X-T200\* |
| GFX and medium format | GFX 50S\*, GFX 50R\*, GFX50S II\*, GFX 100\*, GFX100S\*, GFX100 II\*, DBP for GX680\* |
| Compact | X100\*, X100S\*, X100T\*, X100F\*, X100V\*, X100VI\*, X70\*, XF10\*, X10\*, X20\*, X30\*, XQ1\*, XQ2\*, XF1\*, X-S1\* |
| FinePix | E550\*, E900\*, F550EXR\*, F600EXR\*, F700\*, F770EXR\*, F900EXR\*, HS10\* / HS11, HS20EXR\*, HS33EXR\* / HS30EXR, HS50EXR\*, S1\*, S2 Pro\*, S3 Pro\*, S5 Pro\*, S200EXR\*, S5000\*, S5500\*, S5600\* / S5200, S6500fd\* / S6000fd, S7000\*, S9500\*, S9600\*, SL1000\* |

### Olympus and OM System (ORF and ORI)

ORF files from any camera, compressed (the usual setting) or uncompressed, 12-bit or 14-bit, using the
colour the camera records in the file.

## Tips

- Start in Basic, then fine-tune in the other tabs.
- Watch the histogram. Spikes at either end mean lost detail.
- Pictura Raw is a Pictura feature. It plays the role of Adobe's Camera Raw but is not the same program.
