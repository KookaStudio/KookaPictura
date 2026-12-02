//! CPU tile batches for staged render operations.

use pictura_core::job::{Cancelled, JobProgress};
use rayon::prelude::*;

pub(crate) fn check_cancelled(job: Option<&JobProgress>) -> Result<(), Cancelled> {
    if job.is_some_and(JobProgress::cancelled) {
        return Err(Cancelled);
    }
    Ok(())
}

/// Run one caller-bounded batch and report its weight after all tasks join.
/// The job owner chooses the weight and decides when to finish the operation.
pub(crate) fn run_batch<I, F>(
    job: Option<&JobProgress>,
    weight: u64,
    tasks: I,
    work: F,
) -> Result<(), Cancelled>
where
    I: ParallelIterator,
    F: Fn(I::Item) -> Result<(), Cancelled> + Sync + Send,
{
    check_cancelled(job)?;
    tasks.try_for_each(|task| {
        check_cancelled(job)?;
        work(task)
    })?;
    check_cancelled(job)?;

    if let Some(job) = job {
        job.advance(weight);
    }
    Ok(())
}

#[cfg(test)]
mod tests;
