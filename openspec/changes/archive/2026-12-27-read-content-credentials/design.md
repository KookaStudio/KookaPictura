## Decisions

Inspect exactly the bytes already admitted by the raster open worker. Sniff JPEG and PNG signatures independent of filename. Use a fresh SDK context with an empty network allowlist, remote manifests and OCSP fetching disabled, no HTTP or filesystem features, and no user-supplied trust anchors. Distinguish SDK Valid from Trusted. No claim is made about truth, live revocation or the edited pixels.

Store only the source outcome alongside the open compatibility state, replaced on open and revert. Show it on the read-only Photoshop page of File Info. Require confirmation in interactive Save, Save As, Save a Copy, Export As, Quick Export and Save for Web when credentials are detected, including failed validation and remote references. Other automation and batch writers remain unsigned and do not display dialogs. Keep original XMP available in File Info. For detected credentials, strip a single simple Dublin Core Terms provenance link only on output snapshots, when it targets a .c2pa HTTP(S) path or a self#jumbf=c2pa/ manifest. Generic provenance URLs, duplicate properties and unsafe packets remain untouched. Warn that retained metadata can still contain links. No encoder receives the manifest for reattachment. Byte copies outside the render path are outside this workflow.

## Desktop build prerequisites

The c2pa 0.92.10 openssl feature vendors OpenSSL on non-WASM targets. Linux, macOS and Windows builders need a C compiler, Perl with core modules and Make (NMake for MSVC). Leave OPENSSL_NO_VENDOR unset unless the builder deliberately supplies system OpenSSL.

## References

- https://docs.rs/openssl/latest/openssl/
- https://docs.rs/c2pa/latest/src/c2pa/lib.rs.html

- https://spec.c2pa.org/specifications/specifications/2.3/specs/C2PA_Specification.html#_valid_manifest
- https://docs.rs/c2pa/latest/c2pa/struct.Reader.html
- https://docs.rs/c2pa/latest/c2pa/validation_results/enum.ValidationState.html
- https://docs.rs/crate/c2pa/0.92.10/features

## Save behavior

Track successful document writes separately from the source result. Only the current document's completed write suppresses a repeat Save warning. Opening and reverting replace this state. Save As, copies and exports still disclose loss on separate outputs.

Use the already locked miniz_oxide encoder directly for codec writes. The SDK's zip dependency selects a different flate2 backend when features unify in a workspace build. Keep flate2 for decoding and preserve bounded streaming and the existing golden bytes.
