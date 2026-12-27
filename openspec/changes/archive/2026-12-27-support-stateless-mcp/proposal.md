## Why

Clients dropping handshake fallback need the 2026-07-28 stdio protocol (#1080).
Existing clients still need revision negotiation through 2025-11-25.

## What Changes

Serve discovery and tools independently for each versioned request. Keep
handshake negotiation and unversioned tool responses compatible.

## Capabilities

### Modified Capabilities

- `interop/mcp-frontend` gains stateless discovery, metadata and tool results.

## Impact

Only the Rust stdio JSON-RPC handler changes. Control permissions, sockets,
client registration and the tool catalogue remain unchanged.
