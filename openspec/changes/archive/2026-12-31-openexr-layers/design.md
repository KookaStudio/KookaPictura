# Design

## Context

The reader picked one image from the headers, decoded its channels and built a
document with one layer. The `exr` crate already refuses files whose parts
differ in display window, pixel aspect or chromaticities, so all images share
one canvas and one colour space.

## Goals / Non-Goals

**Goals**

- One named layer per image, at full precision and at its own position.
- No change for files that hold one image.

**Non-Goals**

- Importing single data channels. Depth and ID values run far beyond 0 to 1,
  which an alpha channel cannot show or edit. They stay reported.
- Writing layers as parts. Saving stays flat.
- Placing layers. Place, thumbnails and stacks decode the main image alone.

## Decisions

### What is an image

A part's unprefixed channels are an image when any of `R`, `G`, `B` or `Y` is
there, as before. A named layer needs all of `R`, `G`, `B`, or `Y`. `X` beside `Y`
makes a vector, such as a normal or motion pass, and its `Y` is not luminance. A
file with no image at all still opens an unprefixed `Y`, as it did before. The prefix is everything before the last dot, so `left.diffuse.R`
belongs to `left.diffuse`.

A file with nothing but named vectors used to open the `Y` component as Grayscale. It
is now refused like a depth-only file.

### Order, visibility and names

Render passes are mostly opaque and many are meant to be added, not stacked, so
showing them all would show only the top one. The main image is the bottom
layer, visible and active; the others are hidden above it in file order. The
merged image is the main one, and needs no compositing.

Part names are unique in a file, but prefixes repeat across parts, so a named
layer's prefix is led by its part's name when there are several parts. A prefix
that already starts with it is left alone. Only a sole image becomes a
Background, since that name would replace the file's own.

### Luminance beside colour

A document has one mode. When any image is in colour the document is RGB and a
luminance layer repeats its plane, which is neutral in the linear profile. A
file with only luminance images stays Grayscale.

### Images that cannot be opened

The main image's problems refuse the file, as before. Any other image with an
unsupported subsampling, an impossible window or no room left in the budget is
left out and reported with the reason, so that a file that opened before still
opens. Images are charged to the budget in order, before any chunk is read, both
as a Grayscale and as an RGB document, because the first colour image that is
opened decides which it is.

A damaged block, or a missing one, leaves out the images of its part, unless the
main image is among them. A file that ends early is still refused.

A 1x1 file can name any number of layers, so their number stops at 8000,
Photoshop's own limit, and a part's channels are looked up by index.

### Saving

File > Save already opens Save As, with Photoshop chosen, for a layered document
whose format is flat. A multi-image OpenEXR file now takes that route. The list
of what an overwrite loses counts the other layers, for saves without a user.

## Risks / Trade-offs

- **Memory.** Every image is held at 32 bits plus an 8-bit copy, 20 bytes a pixel
  with alpha. A file with dozens of large passes fills most of the budget, and
  those that do not fit are reported.
- **Save.** A file with several images no longer saves in place with one
  keystroke. The alternative would discard its passes.
- **Mode.** A Grayscale main image beside a colour pass now opens as RGB, and
  saves as `R`, `G`, `B`.
