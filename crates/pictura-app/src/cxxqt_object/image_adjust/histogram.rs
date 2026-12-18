//! The Histogram panel's bins and statistics (#515). The free functions are
//! declared in this module's parent bridge beside the Threshold histogram. A refresh runs on a worker over a document
//! clone; the panel polls its ticket until the bins land.

mod compute;
mod imp;
mod plates;
mod source;
mod stats;

pub(in crate::cxxqt_object) use imp::HistogramJob;
pub(super) use imp::{
    histogram_set_delay_for_test, histogram_start, histogram_stats, histogram_take,
};
pub(in crate::cxxqt_object) use source::stack_through;

#[cfg(test)]
mod tests;
