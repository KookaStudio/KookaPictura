## MODIFIED Requirements

### Requirement: Caches are bounded, purgeable, and reported

The renderer SHALL keep cached sources and passes in one process-wide cache with
a default 256 MiB byte budget, evicting least-recently-used entries when the
budget is exceeded, SHALL build an artifact larger than the budget but not store
it, SHALL expose an entry point that purges the cache, and SHALL report cache
hits, misses, resident bytes, and effect decodes through the metrics counters.
The application SHALL set the budget from the Memory Usage preference to one
eighth of the memory ceiling, clamped to 64 MiB–1 GiB (256 MiB when the host
reports no ceiling), and lowering the budget SHALL evict down to it at once.

#### Scenario: The budget evicts

- **WHEN** cached artifacts exceed the configured byte budget
- **THEN** older entries are evicted and later requests rebuild them correctly

#### Scenario: Purge forces rebuilds

- **WHEN** the cache is purged
- **THEN** the next composite misses and produces the same pixels as before

#### Scenario: Counters are visible

- **WHEN** the metrics report is read after composites
- **THEN** it includes source-cache hits, misses, resident bytes, and effect
  decodes

#### Scenario: The budget follows Memory Usage [lsc_budget_memory]

- **WHEN** the memory ceiling is 4 GiB, 64 GiB, 256 MiB, or unknown
- **THEN** the render cache budget is 512 MiB, 1 GiB, 64 MiB, or 256 MiB, and
  lowering the source-cache budget evicts resident entries down to it
