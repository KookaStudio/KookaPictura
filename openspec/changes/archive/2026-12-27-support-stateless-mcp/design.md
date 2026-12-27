## Context

The [revision changelog](https://modelcontextprotocol.io/specification/2026-07-28/changelog)
and [versioning rules](https://modelcontextprotocol.io/specification/2026-07-28/basic/versioning)
permit both protocols on one process.

## Decisions

Read [request metadata](https://modelcontextprotocol.io/specification/2026-07-28/basic)
before dispatch. Reject partial modern metadata even when only client identity
or log level identifies the modern request. Legacy progress tokens still work.

Discovery and version errors list all revisions newest first. The client must
use the handshake to select a legacy revision. An unknown handshake version
still negotiates 2025-11-25. No tool needs optional client capabilities.
Only arguments reach the control endpoint.

Use the same identity and instructions for [discovery](https://modelcontextprotocol.io/specification/2026-07-28/server/discover)
and initialization. Add server identity to each modern result. Discovery and
[tool listings](https://modelcontextprotocol.io/specification/2026-07-28/server/tools)
are fixed for this process. Give both five minutes of private freshness to
limit reuse across installations.

## Risks

A session flag could change subsequent answers for older clients. Exercise
mixed requests in one test and check invalid metadata before any side effects.
