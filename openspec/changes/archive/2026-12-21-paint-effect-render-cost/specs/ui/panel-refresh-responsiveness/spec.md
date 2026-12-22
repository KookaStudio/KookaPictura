## ADDED Requirements

### Requirement: A large-document histogram refresh never composites the document

When a cached whole-level histogram snapshot is unavailable, the automatic
histogram refresh SHALL start a snapshot job only if some finer pyramid level is
fully current and cached so the job can fold the missing tiles without
compositing the document. If no such finer level exists, the refresh MUST NOT
start a job that falls back to compositing the document, and MUST leave the
previously landed histogram in place. Small documents and explicit uncached
refreshes retain their existing behavior.

#### Scenario: Missing tiles without a cached finer level skip the snapshot job [pr_hist_no_source_build]

- **WHEN** an automatic cached histogram refresh runs on a large document whose
  cached level has missing tiles and no finer level is fully cached
- **THEN** no snapshot job is started, no document-level composite runs for the
  histogram, and the histogram panel keeps its previous data
