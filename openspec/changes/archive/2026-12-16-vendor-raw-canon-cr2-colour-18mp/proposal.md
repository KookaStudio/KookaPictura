# Proposal: colour for the 18 MP Canon CR2 bodies and the EOS 1100D (#1865)

## Why

#1476 fixed the CFA phase of Canon's 18 MP APS-C sensor (5344 × 3516 plane)
and gave the EOS 600D its spectral matrices back. The other bodies on that
sensor, the EOS 550D, 60D, 7D and 1200D, have no published sensitivities and
still refuse to open with "camera colour … is not supported yet", as does
the 12 MP EOS 1100D, whose phase was already right.

## Owner decisions (2026-12-16)

- **Method.** First: each body takes a matrix fitted from its own embedded
  camera JPEG (the #1583 method), the 600D's spectral matrices as a
  same-sensor fallback. Revised after the GUI walkthrough: the single-scene
  fits do not carry to the other bodies' scenes on the same sensor, while
  the 600D's matrices do, so the 550D, 60D and 1200D take the 600D proxy.
- **7D.** The only 7D samples to hand (owner-supplied) are sRAW1 and sRAW2:
  demosaiced, white-balanced YCbCr with no mosaic to fit. The 7D takes the
  600D proxy.
- **1100D.** Fit it in this change if a sample allows. Its raw.pixls.us
  samples are too grey or fit an ill-conditioned matrix, and the owner's own
  sample (ISO 3200 indoors) fails the fit, so it keeps refusing and goes to
  the follow-up.
- **Scope.** The change closes #1865; bodies still without colour go to a
  follow-up issue.

## What changes

- `scripts/fit-camera-jpeg-matrices.py` reads the preset records of
  colour-data versions 7 and 9 (Daylight at word 83) and of version 10 at
  1273 or 1275 words (Daylight at word 103), and gives regional names to the
  550D (Rebel T2i, Kiss X4), 1200D (Rebel T5, Kiss X70) and 1100D (Rebel T3,
  Kiss X50).
- The script rejects, by SHA-256 and with its reason, a sample that passes
  the limits but was judged unsound on review (`REVIEW_REJECTED`: the Rebel
  T3's, and the 550D's, 60D's and Rebel T5's, which the 600D proxy beats).
- `scripts/gen-camera-matrices.py` lists the EOS 550D, 60D, 1200D and 7D,
  with their regional names, as proxies of the 600D, one row per source.
- No codec change: the CR2 reader already reads the as-shot white balance of
  versions 7, 9 and 10 at word 63.

## Capabilities

- Modified: `codec/camera-matrices`.
