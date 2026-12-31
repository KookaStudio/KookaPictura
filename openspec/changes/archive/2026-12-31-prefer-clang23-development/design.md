## Context

CMake selects the C++ compiler at project initialization. The existing optimized development profile is determined later, after CTest sets its default. CI also needs to exercise PCH and detect regressions in the Qt harness.

## Goals / Non-Goals

Prefer an installed Clang 23 for eligible builds. Keep the existing optimization, linking, packaging and direct Cargo behavior. Leave application code untouched.

## Decisions

- Check eligibility before project initialization, accounting for the default build type and testing option. Query driver versions on PATH because distributions use both versioned and unversioned binaries. A filename alone cannot identify the release.
- Seed only the build's CMake compiler. Corrosion already forwards it through target-specific CXX. A global export would leak into other commands.
- Use independent Linux build caches to avoid reusing incompatible compiler and PCH artifacts.
- Bind the history observer to a local QObject and schedule the three contention-sensitive suites with CTest RUN_SERIAL. This preserves deadlines and assertions.

## Risks / Trade-offs

The early eligibility checks must track changes to the development profile. Cover the decision matrix with script-mode CMake fixtures and exercise real compiler selection in CI. Serial scheduling adds wall time to the Qt run.

## Migration Plan

Existing builds keep their cached compiler. Choose a new build directory for automatic selection or select GCC explicitly there.
