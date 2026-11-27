# Design

## Context

The existing imported-link repair updates a recognized external record and every sharing layer after the user selects a compatible source. It preserves stored previews on open and the codec never follows a recorded path. See `interop/smart-object-link-repair` and issue #113.

## Goals / Non-Goals

Support direct local links and explicit refresh on reopen, preserving Relink, saved previews, and unsupported-record fallback. Never follow nested links. Local round-trip evidence is separate from the Photoshop specimen shipment gate.

## Decisions

1. Open with saved previews and show recorded locations as untrusted metadata and status Unknown. Offer explicit inspection for the displayed exact paths. Consent applies only to those paths, this document generation, and this open; reopen, path or document-generation change invalidates it. No stat, open, symlink following, or other access to a recorded path occurs before consent. Resolve only authorized local file URLs, without substituting a relative path or another candidate; do not inspect nested links, even while decoding a selected source. A changed path or document generation before update requires fresh consent. Preserve the explicit user-selected Relink workflow.
2. After consent, report Missing or Unreadable where applicable. Compare saved size and UTC modification time only when both are available and interpretable: a difference means Changed; equality is not proof of unchanged content and remains Unknown. Versions 2/3, absent, invalid, or otherwise insufficient revision data remain Unknown. Permit the user to select Changed or Unknown sources for explicit update; never update automatically. Stage source bytes once, validate format, dimensions, page, crop and projections, prepare every preview, then commit atomically per UUID as one undo step. Failure retains record, pixels and history. Never follow nested source links.
3. First-release conversion is limited to editable documents and embedded PSD/PSB sources with a unique, unambiguous source identity, decodable 8-bit RGB content, and supported page, crop and geometry for every sharing instance. Each instance must have a saved preview or one that the existing projection pipeline can reproduce and validate before export; unsupported warp, transform, filter or other projection, ambiguous identity, opaque or unsafe record, missing payload, or any inability to preserve appearance makes the whole source ineligible. Preserve each instance's descriptors, geometry, masks, effects and filters. Refuse freshly authored embedded objects without an existing unique, supported `liFD` record and placed descriptors. Only the renderer’s Pixels route is eligible: the existing channels remain unchanged through conversion and supply the same pixels before and after it.
4. Stage the entire converted document and previews before filesystem publication. Write the original payload to a private temporary file in the destination directory, then publish it with an atomic no-replace operation that fails if the destination already exists, including symlinks and aliases; never overwrite. A failed or interrupted write must leave any pre-existing destination untouched and never publish an incomplete destination; clean up temporary files on handled failures. Verify the completed export and obtain its size and UTC modification time before publishing the document state; on any subsequent failure remove the newly created file only if it is still the file created by this operation, and leave document and history unchanged. A crash may leave an unreferenced temporary or complete export file. Once committed, Undo restores the embedded state but does not delete the exported file. A destination whose parent or path cannot be handled safely is refused.
5. Optional local psd-tools specimen-pair characterization has unconfirmed provenance. Do not redistribute the pair or use observations from it as shipment evidence.
6. Author a local `liFE` version 4 record with the existing recognized field order: retained UUID, filename, file type and creator, zero cache length, zero open-file flag, linked-file descriptor with a `fullPath` local file URL and, when known, a document-relative `relPath`, followed by the encoded UTC timestamp and file size. Encode the file URL so the exact selected local path survives decoding, including spaces, non-ASCII and reserved characters; reject paths that cannot round-trip losslessly. No source bytes are stored in the record. Place the framed record in a supported linked-layer tag with correct PSD/PSB length and padding; replace only the selected embedded record and retain unrelated bytes. Sources without an existing supported record are refused. Existing `ExternalRecord::read`, descriptor handling, and version-4 fixture layout establish local parser compatibility, not Photoshop interoperability. Generated deterministic fixtures test local round trips; the Photoshop matrix remains a separate shipment gate.

## Risks / Trade-offs

- Metadata equality cannot prove source contents unchanged; Unknown remains explicitly updateable.
- Existing previews may be stale; retain them on failure and refuse conversion unless every instance has a usable preserved or validated preview.
- Unknown linked-record variants remain opaque and read-only. No blanket consent is stored.
- Photoshop compatibility requires the full specimen matrix and actual reopen checks in `document/document-version-policy`.

## Migration Plan

No migration of existing files or stored consent. Existing linked files open with stored previews as before. Disabling this feature restores the existing open and repair behavior.
