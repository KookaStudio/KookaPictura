## Why

File > Scripts has no JavaScript execution path. The Actions engine already defines command identity and typed descriptors, but scripts cannot inspect or edit the active document or subscribe to application events.

## What Changes

- Run explicitly selected and installed JS/JSX scripts in an isolated QuickJS helper with bounded execution and a small set of document operations.
- Expose the first documented Application, Document and Layer DOM, Action Manager ID and descriptor helpers, and allowlisted actions that commit atomically.
- Persist explicitly approved Script Events Manager bindings for committed events and run them after the originating operation completes.
- Report unsupported APIs and JSX extensions by name. Keep the remaining compatibility stages visible under #620.
- Keep the console, user-facing limit settings, grant prompts and script progress in #621. The helper supplies the cancellation, diagnostic and capability boundaries they will consume.

## Capabilities

- `interop/quickjs-scripting-host`

## Impact

A new QuickJS binding dependency, a helper entry point, File > Scripts wiring and an adapter to the existing document and action facilities. No PSD changes or Wasm plugin runtime changes.
