# document/place-job Specification

## Purpose
Runs each File > Place item (menu or canvas drop) as a cancellable job off the GUI thread and embeds a placed raster without a raster proxy.

## Requirements

### Requirement: Place prepares each file as a cancellable job

Each placement of the File > Place sequence (from the menu or a canvas drop)
SHALL read, decode, colour convert and embed its file on a worker as a document
job, and SHALL change the document only when the job lands, as one "Place"
history state. While the job runs the GUI SHALL keep processing events; after
250 ms the progress window SHALL show with a Cancel button. Cancelling SHALL
leave the document and history unchanged for that file, and when files remain
SHALL show the same continue prompt as Escape during a transform. The
synchronous Place bridge calls used by the API and actions SHALL keep placing
at once.

#### Scenario: A slow placement shows the progress window [pj_progress]

- **WHEN** a placement's job is still running after 250 ms
- **THEN** the progress window is visible, a GUI timer keeps firing, and the layer and its Place state appear only once the job lands

#### Scenario: Cancel skips the file and asks to continue [pj_cancel]

- **WHEN** two files are placed and Cancel is pressed in the progress window while the first is being prepared, then Continue is chosen
- **THEN** nothing is added for the first file, the second is placed with its own transform, and exactly one Place state is recorded

### Requirement: A placed raster embeds without a raster proxy

A placed raster image SHALL be embedded directly from its decoded pixels,
without first adding a pixel layer. The placed layer SHALL carry no pixel
channels and SHALL be identical to the layer the former pipeline produced:
a raster layer converted to a smart object whose proxy is then released.

#### Scenario: The placed layer matches the released-proxy pipeline [pj_no_proxy]

- **WHEN** the same RGBA pixels are placed directly and through append, convert and release
- **THEN** both documents serialize to the same bytes and the placed layer has no channels
