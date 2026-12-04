## Context

The Filter Gallery preview widget applies filters to its own viewport. JPEG 2000 can use PictureView's composite display pyramid, including worker tile delivery, without running a Gallery session.

## Decisions

Choose a pyramid level by effective viewport scale. Paint only the visible intersection in bounded level coordinates and repaint when requested tiles settle. Map pan and wheel anchors in document coordinates and populate exact zoom presets from 3.125% to 1600%. Keep a bounded coarse fallback for very long thin documents or unavailable tiles.

Use the existing encoder dependency for rate and transform, optional square tiling and packet order. Preserve existing settings for legacy callers. JP2 may include or flatten alpha and may write available XMP and Exif metadata. Raw J2K keeps its container restrictions. The size field is a rate target. Provide supported controls for JP2 and J2K. Full JPX/JPF, application-specific Fast Mode, spatial ROI and JPEG 2000 XML authoring remain outside this Part 1 writer.

## Risks

Automatic coding may reuse an unchanged matching native palette and codestream. Explicit wavelet, tile, progression or lossy choices re-encode so the selected controls take effect. The export source must remain the same across the modal dialog.
