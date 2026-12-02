//! Deterministic non-cryptographic content digest used as a cache identity.

/// A 64-bit FNV-1a digest of `bytes`.
///
/// This is a cache identity, not a security hash: equal digests are treated as
/// equal content, so a collision can only stale a cache entry, never corrupt a
/// document.
pub fn content_digest(bytes: &[u8]) -> u64 {
    hash(bytes, || false).expect("unscoped content digest")
}

/// Compute the same identity while allowing an active job to discard the digest.
pub fn content_digest_cancellable(bytes: &[u8]) -> Option<u64> {
    let job = crate::job::current();
    hash(bytes, || job.as_ref().is_some_and(|job| job.cancelled()))
}

fn hash(bytes: &[u8], mut stop: impl FnMut() -> bool) -> Option<u64> {
    let mut h: u64 = 0xcbf2_9ce4_8422_2325;
    for chunk in bytes.chunks(32 * 1024) {
        if stop() {
            return None;
        }
        for &byte in chunk {
            h ^= u64::from(byte);
            h = h.wrapping_mul(0x0000_0100_0000_01b3);
        }
    }
    (!stop()).then_some(h)
}
