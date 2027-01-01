## Context

Cargo builds an integration test against the owning package. The scripted pattern integration suite uses only pictura-paint. Earlier workspace timings showed an additional normal app library alongside the app test binary.

## Goals / Non-Goals

Remove that unnecessary dependency, measure the app test build and preserve every test. Leave Qt code generation and cache policy unchanged.

## Decisions

- Transfer the test file byte for byte. Check its nextest suite and case names in workspace JUnit to catch lost coverage.
- Trial app test optimization level 1 separately from the move so CI can compare it with level 2.
- Read existing timings and filesystem evidence after nextest. Report bounds where overlapping work prevents precise attribution.
- Keep generated bridge reuse disabled until inputs, output completeness, invalidation and a net benefit are demonstrated.

## Risks / Trade-offs

Lower optimization may increase execution time. Compare total elapsed time and test outcomes alongside compilation costs. A cache hit or incomplete evidence can obscure individual phases.
