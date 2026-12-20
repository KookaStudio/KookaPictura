# Spec Delta

## ADDED Requirements

### Requirement: Slices can be optimized independently

Save for Web SHALL offer selection on a sliced document. Optimization control
edits SHALL apply to the selected slices in the active preview pane. Resolved
pieces of one user slice SHALL share its options. Derived auto slices SHALL
share one optimization record and dither pass. Other user slices and preview
panes SHALL retain their options. Export SHALL use the chosen slice's settings,
or the active pane's settings when there is no slice override.

#### Scenario: Slice options determine each output image [sfw_slice_settings]
- **WHEN** a sliced document uses JPEG for one selected slice and PNG-24 for another
- **THEN** the selected slice settings survive switching between slices, each exported image encodes with the corresponding format and the HTML refers to those actual filenames

### Requirement: Indexed optimization offers Web Snap and ACO palettes

GIF and PNG-8 SHALL offer a Web Snap tolerance from 0 to 100. Increasing it
SHALL move eligible generated palette colours towards their closest web-safe
colour while preserving alpha and the colours in manually locked or custom
tables. The colour table SHALL import and export ordered opaque swatches in ACO
format and continue to support ACT for a table with transparency.

#### Scenario: Web Snap changes the encoded indexed palette [sfw_web_snap]
- **WHEN** a GIF or PNG-8 is optimized with Web Snap off and then with Web Snap increased
- **THEN** eligible opaque output colours move to web-safe values and locked entries and transparency remain intact

#### Scenario: ACO preserves an ordered colour table [sfw_aco]
- **WHEN** an opaque colour table is saved as ACO and loaded again
- **THEN** the colours return in the original order and are used for encoding

### Requirement: Indexed slices can share an optimization pass

Save for Web SHALL offer Link Slices, Unlink Slice, and Unlink All Slices.
Linked GIF or PNG-8 slices SHALL use one optimization record and share
a palette and dither computation at their common canvas positions. Unlinking
SHALL retain editable settings for each affected slice and permit independent
palette reduction.

#### Scenario: An indexed slice link shares the emitted colour table [sfw_slice_linked]
- **WHEN** two selected indexed slices are linked, exported, then unlinked and optimized differently
- **THEN** the linked files use the same palette and dither field and the unlinked files can encode distinct palettes

#### Scenario: Derived auto slices share one pass [sfw_auto_slices]
- **WHEN** optimization is edited on one of two derived auto slices
- **THEN** both auto slices show the edited settings and export with one shared indexed pass
