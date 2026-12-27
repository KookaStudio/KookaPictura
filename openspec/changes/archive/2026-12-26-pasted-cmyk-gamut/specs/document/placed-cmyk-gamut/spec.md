## ADDED Requirements

### Requirement: Paste into CMYK shows the destination colour immediately

Paste into a CMYK source document SHALL map clipboard RGB through the same undithered CMYK encode and decode as Place, using the document profile or the existing GCR fallback. Paste SHALL retain the encoded plates for saving, preserve coverage-adjusted alpha and selection masks, and leave paste in other modes unchanged.

#### Scenario: An opaque paste survives PSD reopen [paste_cmyk_reopen]

- **WHEN** opaque pure red is pasted into a coated CMYK document and saved as PSD
- **THEN** the first render matches the coated CMYK conversion and both the stored and freshly rendered composites match it on undithered reopen

#### Scenario: Selection paste retains alpha and masks [paste_cmyk_masks]

- **WHEN** partially covered red pixels are pasted into and outside a selection in coated CMYK
- **THEN** the layer contains mapped red, coverage-adjusted alpha and the corresponding selection or inverse mask

#### Scenario: RGB and Lab keep their working colours [paste_cmyk_other]

- **WHEN** red pixels are pasted into RGB and Lab documents
- **THEN** their working RGB remains red and no CMYK encoding is recorded
