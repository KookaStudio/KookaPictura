//! Histogram statistics on the 0–255 scale (#515).
//!
//! Mean, Std Dev, Median, and Pixels describe the whole channel; Count and
//! Percentile describe a display level or an inclusive range of them. A
//! 65,536-level histogram keeps its precision: its levels are divided by 257
//! only when reported.

#[derive(Debug, Clone, Copy, Default, PartialEq)]
pub(in crate::cxxqt_object) struct Stats {
    pub(in crate::cxxqt_object) mean: f64,
    pub(in crate::cxxqt_object) std_dev: f64,
    pub(in crate::cxxqt_object) median: f64,
    pub(in crate::cxxqt_object) pixels: f64,
    pub(in crate::cxxqt_object) count: f64,
    pub(in crate::cxxqt_object) percentile: f64,
}

/// What the pointer selects, in display levels 0–255.
#[derive(Debug, Clone, Copy, PartialEq)]
pub(in crate::cxxqt_object) enum Pointer {
    None,
    Level(usize),
    Range(usize, usize),
}

impl Pointer {
    /// `first < 0` is no pointer, equal ends a level, otherwise a range in
    /// either order.
    pub(in crate::cxxqt_object) fn from_ends(first: i32, last: i32) -> Self {
        if first < 0 || last < 0 {
            return Self::None;
        }
        let (a, b) = (
            first.min(last).min(255) as usize,
            first.max(last).min(255) as usize,
        );
        if a == b {
            Self::Level(a)
        } else {
            Self::Range(a, b)
        }
    }
}

/// `bins` is one channel (256 or 65,536 levels). Counts are divided by
/// `scale`, so the RGB composite (three channels summed) reports pixels.
pub(in crate::cxxqt_object) fn stats(bins: &[u64], scale: f64, pointer: Pointer) -> Stats {
    let total: u64 = bins.iter().sum();
    if total == 0 || bins.len() < 256 {
        return Stats::default();
    }
    let n = total as f64;
    let unit = (bins.len() - 1) as f64 / 255.0;
    let mean = bins
        .iter()
        .enumerate()
        .map(|(i, &c)| i as f64 * c as f64)
        .sum::<f64>()
        / n;
    let variance = bins
        .iter()
        .enumerate()
        .map(|(i, &c)| c as f64 * (i as f64 - mean).powi(2))
        .sum::<f64>()
        / n;
    let mut cumulative = 0;
    let median = bins
        .iter()
        .position(|&c| {
            cumulative += c;
            cumulative * 2 >= total
        })
        .unwrap_or(0);
    let per = bins.len() / 256;
    let span = |a: usize, b: usize| -> u64 { bins[a * per..(b + 1) * per].iter().sum() };
    let (count, percentile) = match pointer {
        Pointer::None => (0, 0.0),
        Pointer::Level(level) => (span(level, level), span(0, level) as f64 / n * 100.0),
        Pointer::Range(a, b) => {
            let inside = span(a, b);
            (inside, inside as f64 / n * 100.0)
        }
    };
    let scale = if scale > 0.0 { scale } else { 1.0 };
    Stats {
        mean: mean / unit,
        std_dev: variance.sqrt() / unit,
        median: median as f64 / unit,
        pixels: n / scale,
        count: count as f64 / scale,
        percentile,
    }
}
