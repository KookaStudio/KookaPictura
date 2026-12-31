## Context

The preferences test reuses a document across cases. A callback attached to its view can still run after the counter it captures has expired. Parallel CTest runs also put recovery, RTL layout and UI localization under time pressure.

## Goals / Non-Goals

Keep existing assertions, deadlines and application behavior intact.

## Decisions

- Bind the history observer to a local QObject declared after the counter. Destruction disconnects it before the counter expires.
- Apply CTest RUN_SERIAL to the three affected suites and check the registered properties in the headless Qt job.

## Risks / Trade-offs

Serial execution adds wall time to the Qt run. All other suites retain their existing parallel scheduling.
