## MODIFIED Requirements

### Requirement: Pixel-layer page and content/mask tabs

The Properties panel SHALL show a pixel layer with a header row
containing a picture tab, a Masks tab and the layer title "Pixel Layer". The picture
tab SHALL show the layer content page and the Mask tab SHALL show the mask
page; the Mask tab SHALL remain available for creation. A background SHALL open Document. The content page
SHALL show the Transform and Align and distribute sections in place of the
read-only summary. A group SHALL keep the read-only
summary and SHALL NOT show the Transform section.

#### Scenario: A pixel layer shows the content tab and title [ppl_header]

- **WHEN** a pixel layer is active in the Properties panel
- **THEN** the header shows the picture tab and "Pixel Layer", the Mask tab is
  available, and the content page shows the Transform section

#### Scenario: The Mask tab shows the mask page [ppl_mask_tab]

- **WHEN** a pixel layer carries a mask and the header's Mask tab is selected
- **THEN** the mask controls show, and selecting the picture tab returns to the
  content page

#### Scenario: Non-pixel layers keep the summary [ppl_summary]

- **WHEN** a group layer is active in the Properties panel
- **THEN** the read-only summary shows and no Transform section is present
