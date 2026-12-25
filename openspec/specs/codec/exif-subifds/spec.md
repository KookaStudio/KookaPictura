# codec/exif-subifds Specification

## Purpose

Preserve GPS and Interoperability metadata across ordinary image saves and distinguish them from camera tags.

## Requirements

### Requirement: Preserve EXIF child directories

The codec SHALL retain GPS and Interoperability through JPEG, PSD and TIFF round trips. It SHALL expose Interoperability separately, follow only the specified parent links, bound entry walks and total copied value bytes, and respect explicit metadata filtering.

#### Scenario: JPEG through PSD [jpeg_psd_subifds]
- **WHEN** a JPEG with both directories and no fields requiring sanitization is opened, saved as PSD, reopened and saved as JPEG
- **THEN** both directories decode and the original TIFF payload is unchanged

#### Scenario: TIFF relocation [tiff_subifds]
- **WHEN** metadata with both directories is written and reopened in either TIFF byte order
- **THEN** new parent offsets resolve to the original values including rational arrays and opaque bytes

#### Scenario: Malformed child [bad_subifd]
- **WHEN** a child pointer has the wrong count or points outside the resource
- **THEN** it is ignored and valid sibling values survive TIFF export

#### Scenario: Intentional filtering [filtered_subifds]
- **WHEN** Save for Web excludes camera metadata
- **THEN** neither EXIF child directory is included

#### Scenario: Safe camera metadata [safe_camera_metadata]
- **WHEN** importing camera data from JPEG or TIFF
- **THEN** omit stale thumbnails and image geometry, resolution and color space fields and discard MakerNote when relocating directories

#### Scenario: Oriented open [oriented_open]
- **WHEN** opening a JPEG with EXIF orientation
- **THEN** apply the orientation once and normalize the stored orientation

#### Scenario: Oversized camera metadata [oversized_exif]
- **WHEN** EXIF exceeds the JPEG segment limit
- **THEN** try to preserve camera directories without bulky notes and omit EXIF if still oversized

#### Scenario: Photoshop fallback [photoshop_exif_fallback]
- **WHEN** a TIFF carries only baseline resolution alongside Photoshop EXIF
- **THEN** retain the Photoshop EXIF as the camera source
