# Tasks

## 1. Save schema

- [x] 1.1 Write schemaBounds, save_schema_bounds and jpeg2000_transient_controls and migrate option fixtures to typed submissions.
- [x] 1.2 Define shared fields, Rust defaults and validation, covered by save_schema_bounds.
- [x] 1.3 Route session restoration and typed bridge calls through that schema and clear staged controls explicitly, covered by schemaBounds, rememberedSettings and jpeg2000_transient_controls.

## 2. Catalog

- [x] 2.1 Extend everyDisplayedFormatResolvesItsPathAndKind to check codec count and identity.
- [x] 2.2 Derive rows and patterns from codec queries and retain Qt labels, covered by everyDisplayedFormatResolvesItsPathAndKind.

## 3. Integration

- [x] 3.1 Regenerate the bridge verb manifest in Docker with `PICTURA_WRITE_VERB_MANIFEST=1 bash scripts/with-build-lock.sh -- cargo nextest run -p pictura_app verb_manifest` and check its generated diff.
