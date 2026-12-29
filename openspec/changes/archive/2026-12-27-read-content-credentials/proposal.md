## Why

#1512 tracks the inability to inspect a signed source or anticipate credential loss when writing a derivative.

## What Changes

Check embedded JPEG and PNG manifests during open, persist the source result in File Info, and warn before interactive saves and exports. Signing and remote resolution are deferred.

## Capabilities

### New Capabilities

- `interop/content-credentials` covers local source verification and loss disclosure.

## Impact

The app uses the maintained c2pa SDK for parsing, signature and asset verification, with its OpenSSL backend. Tests use OpenSSL to generate a temporary CA and leaf signer and the SDK to sign generated images.
