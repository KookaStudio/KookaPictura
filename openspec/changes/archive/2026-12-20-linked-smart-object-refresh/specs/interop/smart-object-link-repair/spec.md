# Spec delta

## MODIFIED Requirements

### Requirement: Imported external links retain their saved preview

Opening an imported PSD/PSB SHALL preserve external Smart Object records and display their stored layer previews when present. The codec SHALL NOT dereference the recorded path on open or decode. The application SHALL require the explicit authorization described in `interop/linked-smart-object-refresh` before checking or reading that path. Relink to File SHALL be offered for supported external records and SHALL permit the user to select a replacement, including when the original is missing. Embedded, alias, unresolved, and unsupported external records SHALL be ineligible.

#### Scenario: Open with the link unavailable [external_link_open]
- **WHEN** a PSD/PSB with a supported external record and stored layer preview is opened without its original asset and link inspection is declined
- **THEN** the document opens with that preview and Relink to File is available
