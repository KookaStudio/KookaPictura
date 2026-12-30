## Decisions

Choose the topmost eligible translucent root before considering opaque roots. Never probe by editing. Read the production picture inside the edit interval because a layered RGB8 edit can invalidate tiles without producing a stored frame. Include the production region read after each timed refresh since the full read leaves display tiles invalid. Verify visibility after the measurements through undo, avoiding a pre-edit render that would warm the caches. Keep saved samples in tests on synthetic documents only.

Fingerprint input bytes outside the timers with SHA-256. Testkit uses the already locked sha2 0.10 crate to stream large inputs without allocating a second copy. Read Git porcelain status and HEAD from the source checkout during profile collection, outside timing. Compare each child observation with the parent snapshot. Run from a freshly built checkout since this describes the checkout at collection time. Missing repository metadata yields unknown. Watch only build.rs for static build settings to avoid recompiling downstream tests on unrelated edits. Cargo PROFILE collapses custom profiles, so capture the output directory profile component, optimization and debug settings. The testkit carries provenance for both test binaries.

## Sources

- [Cargo build variables](https://doc.rust-lang.org/cargo/reference/environment-variables.html#environment-variables-cargo-sets-for-build-scripts)
- [Cargo output layout](https://doc.rust-lang.org/cargo/reference/build-cache.html)
- [Git porcelain status](https://git-scm.com/docs/git-status#_porcelain_format_version_1)

## Risks

A content fingerprint links repeated observations. Publish only anonymous reports. Keep reference bytes and input files private. A missing Git checkout yields unknown provenance. Preserve all samples and draw no speed conclusion.

## Verification evidence

The Docker run generated independent CPU references from revision `54d96f68b` in a disposable checkout, with `dev-app` and 16 Rayon workers. The candidate matched both references byte for byte in all 12 fresh application processes. Each workload had three metrics-off and three metrics-on runs. The reports recorded CPU as requested and executed, the candidate revision and build profile, distinct workload identities and edit directions, and matching output across metrics modes. First-edit composite phase data appeared only with metrics enabled.

The local-file cohort used a synthetic opaque PSD. The engine cohort, output and undo checks, and comparison exit-code tests passed. The speed assessment remains tracked in #1177.
