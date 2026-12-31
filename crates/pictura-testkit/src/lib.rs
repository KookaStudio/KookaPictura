//! Verification harness for Kooka Pictura.
//!
//! M0 scope: a deterministic golden-image comparison. The comparison model is
//! specified in `docs/11-cross-cutting/testing-strategy.md`: decode both sides
//! into one comparison space (planar, 8-bit is enough for M0) and apply a
//! per-operation-class tolerance.

/// Source checkout at collection time. Run profiles from a freshly built tree.
pub fn cold_revision() -> String {
    let root = std::path::Path::new(env!("CARGO_MANIFEST_DIR")).join("../..");
    if !root.join(".git").exists() {
        return "unknown".into();
    }
    let git = |args: &[&str]| {
        let output = std::process::Command::new("git")
            .current_dir(&root)
            .env_remove("GIT_DIR")
            .env_remove("GIT_WORK_TREE")
            .env_remove("GIT_INDEX_FILE")
            .env("GIT_OPTIONAL_LOCKS", "0")
            .args(args)
            .output()
            .ok()?;
        output
            .status
            .success()
            .then(|| String::from_utf8_lossy(&output.stdout).trim().to_owned())
    };
    let head = git(&["rev-parse", "--verify", "HEAD"]);
    let status = git(&["status", "--porcelain=v1", "--untracked-files=normal"]);
    checkout_revision(head.as_deref(), status.as_deref())
}

fn checkout_revision(head: Option<&str>, status: Option<&str>) -> String {
    let Some(head) = head else {
        return "unknown".into();
    };
    let state = match status {
        Some("") => "clean",
        Some(_) => "dirty",
        None => "unknown",
    };
    format!("{head}-{state}")
}

/// Build configuration shared by the engine and application test binaries.
pub const COLD_BUILD: &str = env!("COLD_BUILD");

/// Anonymous workload identity. Stream large private documents outside timing.
pub fn cold_input_id(kind: &str, mut input: impl std::io::Read) -> String {
    use sha2::{Digest, Sha256};
    let mut hash = Sha256::new();
    std::io::copy(&mut input, &mut hash).expect("read profile input");
    format!("{kind}-{:x}", hash.finalize())
}

/// Result of comparing two same-shaped buffers.
#[derive(Debug, Clone, PartialEq, Eq)]
pub struct Diff {
    /// Total samples compared.
    pub samples: usize,
    /// Samples that differ by more than the tolerance.
    pub differing: usize,
    /// Largest absolute difference observed.
    pub max_delta: u16,
    /// Sum of absolute differences (for a mean metric).
    pub sum_delta: u64,
}

impl Diff {
    pub fn is_empty(&self) -> bool {
        self.differing == 0
    }

    pub fn mean_delta(&self) -> f64 {
        if self.samples == 0 {
            0.0
        } else {
            self.sum_delta as f64 / self.samples as f64
        }
    }
}

/// Compare two byte buffers of equal length with an absolute per-sample
/// tolerance. Returns `Err` if lengths differ.
pub fn compare(a: &[u8], b: &[u8], tolerance: u8) -> Result<Diff, String> {
    if a.len() != b.len() {
        return Err(format!("length mismatch: {} vs {}", a.len(), b.len()));
    }
    let mut differing = 0usize;
    let mut max_delta = 0u16;
    let mut sum_delta = 0u64;
    for (x, y) in a.iter().zip(b.iter()) {
        let d = x.abs_diff(*y);
        if d > tolerance {
            differing += 1;
        }
        max_delta = max_delta.max(d as u16);
        sum_delta += d as u64;
    }
    Ok(Diff {
        samples: a.len(),
        differing,
        max_delta,
        sum_delta,
    })
}

pub mod oracle;
mod peak_alloc;
pub use peak_alloc::PeakAlloc;

/// Stable content hash for determinism checks.
pub fn hash_bytes(bytes: &[u8]) -> u64 {
    // FNV-1a: tiny, dependency-free, good enough for M0 determinism checks.
    let mut h: u64 = 0xcbf29ce484222325;
    for b in bytes {
        h ^= *b as u64;
        h = h.wrapping_mul(0x100000001b3);
    }
    h
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn cold_revision_tracks_checkout_state() {
        let head = Some("abc123");
        assert_eq!(checkout_revision(head, Some("")), "abc123-clean");
        for status in [" M private", "M  private", "?? private"] {
            assert_eq!(checkout_revision(head, Some(status)), "abc123-dirty");
        }
        assert_eq!(checkout_revision(head, None), "abc123-unknown");
        assert_eq!(checkout_revision(None, Some("")), "unknown");
    }

    #[test]
    fn tolerance_boundary_passes_at_and_fails_above() {
        let tolerance = 3;
        let at = compare(&[10, 10], &[13, 7], tolerance).unwrap();
        assert_eq!(at.differing, 0);
        assert_eq!(at.max_delta, 3);

        let over = compare(&[10], &[14], tolerance).unwrap();
        assert_eq!(over.differing, 1);
        assert_eq!(over.max_delta, 4);
    }

    #[test]
    fn length_mismatch_is_an_error() {
        assert!(compare(&[0, 1, 2], &[0, 1], 0).is_err());
    }

    #[test]
    fn hash_is_stable_and_detects_change() {
        assert_eq!(hash_bytes(b"pictura"), hash_bytes(b"pictura"));
        assert_ne!(hash_bytes(b"pictura"), hash_bytes(b"picturb"));
    }

    #[test]
    fn fixed_seed_input_hashes_equal_twice() {
        // ponytail: tiny LCG stands in for the seeded RNG; swap for ChaCha8
        // when a real determinism module lands.
        let sample = || {
            let mut state = 0x1234_5678_9abc_def0u64;
            (0..64)
                .map(|_| {
                    state = state.wrapping_mul(6364136223846793005).wrapping_add(1);
                    (state >> 33) as u8
                })
                .collect::<Vec<u8>>()
        };
        assert_eq!(hash_bytes(&sample()), hash_bytes(&sample()));
    }
}

pub mod metrics;
