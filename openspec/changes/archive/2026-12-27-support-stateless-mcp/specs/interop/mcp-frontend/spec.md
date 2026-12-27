## ADDED Requirements

### Requirement: Stateless MCP over stdio

The bridge SHALL handle requests with `params._meta.io.modelcontextprotocol/protocolVersion`
set to `2026-07-28` independently of the legacy handshake. It SHALL require an
object under `io.modelcontextprotocol/clientCapabilities` in that metadata.
Modern results SHALL carry `resultType: complete` and server identity in `_meta`.
Discovery and tool listings SHALL include `ttlMs` and `cacheScope`.

#### Scenario: Discovery before initialization [mcp_discover]

- **WHEN** a client sends a versioned `server/discover` probe
- **THEN** the answer advertises all supported revisions newest first, identity, instructions, tools and cache hints

#### Scenario: Inline tools [mcp_inline]

- **WHEN** a client calls a tool without discovery, receives a refusal on another call and lists tools
- **THEN** only arguments reach the backend, both calls have complete results and the listing has cache hints

#### Scenario: Invalid request metadata [mcp_metadata]

- **WHEN** a client omits discovery metadata, supplies malformed metadata, sends only optional modern fields or requests an unsupported version
- **THEN** the bridge returns -32602 or -32022 with the requested version and all supported revisions respectively without calling the backend

#### Scenario: Both protocols on one process [mcp_both]

- **WHEN** modern and legacy initialization, ping and list requests alternate
- **THEN** modern initialization and ping return -32601 while the legacy handshake, ping and tool listing keep their original response shapes
