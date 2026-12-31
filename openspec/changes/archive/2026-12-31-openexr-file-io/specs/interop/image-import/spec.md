## MODIFIED Requirements

### Requirement: The application decodes images to RGBA8888 at the Qt boundary

The application SHALL decode a supported raster file to packed RGBA8888 using
Qt (`QImage`/`QImageReader`/`QImage::fromData` or their cxx-qt binding) and SHALL
NOT pass a Qt type into the engine. The engine SHALL decode WebP, PICT, PCX,
IFF, JPEG 2000, AVIF and OpenEXR natively, so Qt's runtime decoders are the authoritative format
allow-list for the other formats;
consulting `QImageReader::supportedImageFormats()` is optional. The header probe
is a fast-path guard only: it can pre-empt a recognized header that exceeds the
budget, but a container the probe does not recognize SHALL still be attempted
through Qt unless the native JPEG 2000, AVIF or OpenEXR signature is recognized. The decode edge SHALL refuse — returning failure without
constructing engine structures — when the file is missing or unreadable, when
neither the engine nor Qt can decode it, when a *recognized* header probe
refuses it, or when the actual decoded allocation (`decoded width * height * 4`)
exceeds the budget. The decode edge SHALL copy the decoded RGBA rows to the
engine buffer in bulk — a row or the whole frame at a time — and MUST NOT copy
one byte at a time across the bridge. Only frame 0 of a multi-frame file SHALL
be imported. For v1 an undecodable file SHALL be refused, not replaced by a
placeholder.

#### Scenario: A supported file decodes to packed RGBA8888

- **WHEN** the decode edge is given a supported image file
- **THEN** it returns packed RGBA8888 bytes matching the decoded width and height

#### Scenario: A PICT file decodes without Qt [image-import-pict-decode]

- **WHEN** the decode edge is given a PICT file whose probe names `ImageFormat::Pict`
- **THEN** the engine PICT decoder supplies the packed RGBA8888 pixels and Qt is not asked to decode it

#### Scenario: A Qt-decodable container unknown to the probe is imported

- **WHEN** the decode edge is given a valid image whose container the probe and the native JPEG 2000, AVIF and OpenEXR detectors do not recognize but Qt can decode
- **THEN** Qt decodes it, the actual decoded allocation is capped, and the import succeeds

#### Scenario: An undecodable file is refused

- **WHEN** the decode edge is given a file neither the engine nor Qt can read
- **THEN** it returns failure and no document or layer is constructed

#### Scenario: The actual decoded allocation is capped

- **WHEN** a file's declared header is within budget but its decoded allocation exceeds the budget
- **THEN** the decode edge refuses before any engine structure is constructed

#### Scenario: The decoded rows are copied in bulk

- **WHEN** a decoded image is handed to the engine
- **THEN** its rows are copied with bulk copies and the import's cost does not grow with a per-byte copy loop

#### Scenario: Only the first frame is imported

- **WHEN** a multi-frame GIF, APNG, or WebP is decoded
- **THEN** only frame 0 is imported

#### Scenario: A PCX file decodes without Qt [image-import-pcx-decode]

- **WHEN** the decode edge is given a PCX file
- **THEN** the engine PCX decoder supplies the packed RGBA8888 pixels and Qt is not asked to decode it

#### Scenario: An IFF file decodes without Qt [image-import-iff-decode]

- **WHEN** the decode edge is given an IFF file
- **THEN** the engine IFF decoder supplies the packed RGBA8888 pixels and Qt is not asked to decode it

#### Scenario: An AVIF file decodes without Qt [image-import-avif-decode]

- **WHEN** the decode edge is given an AVIF file
- **THEN** the engine AVIF decoder supplies the packed RGBA8888 pixels and Qt is not asked to decode it

#### Scenario: An OpenEXR file decodes without Qt [image-import-exr-decode]

- **WHEN** the decode edge is given an OpenEXR file
- **THEN** the engine OpenEXR decoder supplies packed RGBA8888 pixels encoded as sRGB, clipped at white, and Qt is not asked to decode it
