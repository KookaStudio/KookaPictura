# Design

## Context

`decode_image_resources` yields the preserved image-resource section as an
ordered list. Metadata readers and writers each scanned it with their own
first-match rule, so duplicates or an empty first packet split them.

## Decisions

### The helper

`metadata::precedence::metadata_resource(resources, kind) -> Option<usize>`
returns the index of the block a reader or writer uses for `kind` (`Exif`
matches 1058 and 1059, `Iptc` 1028, `Xmp` 1060):

1. the first block whose data is parseable: `parse_exif` / `parse_iptc` are
   non-empty, or the XMP is valid UTF-8 and `xmp::is_packet` (well formed
   and carrying an `rdf:Description`, the shape the patcher requires);
2. else the first block with non-empty data;
3. else the first block present (its data is empty).

Step 3 keeps single empty blocks behaving as before: readers see an empty
value either way, and setters keep refusing or overwriting the same slot they
did. `raster_metadata` still embeds nothing for empty data.

XMP parseability is packet shape, not "has managed properties", so a valid
packet holding only `photoshop:` or `xmpMM:` data still wins over a later one.
Bare `is_well_formed` was not enough: any plain text tokenises as complete.

### Writers

Setters resolve the target with the helper, replace that block in place, and
push a new block only when no block of the kind exists. Other duplicates are
not touched. `set_xmp_packet("")` still removes every XMP block: clearing the
raw packet must not resurface a stale duplicate.

### Known ceiling

Clearing every IIM field writes an empty IPTC block; a later valid IPTC
duplicate then becomes the parseable pick. Duplicate IIM blocks are rare and
dropping duplicates was declined, so this stays as is.
