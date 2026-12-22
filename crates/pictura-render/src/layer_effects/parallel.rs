//! A layer's effect builds run concurrently only as far as the memory room
//! holds their scratch (#1944). Each builder allocates its own `f32` matte and
//! blur planes over its build region, outside the layer-source cache budget: ten
//! whole-canvas builds of a 13583×5417 layer at once would take several GB.

use pictura_core::memory::{governor, Reservation};
use rayon::prelude::*;

/// Scratch one effect build may hold per pixel of its extent: about four `f32`
/// planes (matte, blur, and the pass alpha) live at its peak.
const SCRATCH_PX_BYTES: u64 = 16;

#[cfg(test)]
thread_local! {
    /// Lanes forced by a test on its own thread, in place of the room's.
    pub(super) static FORCE_LANES: std::cell::Cell<Option<usize>> =
        const { std::cell::Cell::new(None) };
}

/// How many of `tasks` builds, each holding `per_task` bytes, may run at once
/// in `room` (`None` when the host reports no limit).
pub(super) fn lanes(tasks: usize, per_task: u64, room: Option<u64>) -> usize {
    let fit = match room {
        Some(room) if per_task > 0 => usize::try_from(room / per_task).unwrap_or(usize::MAX),
        _ => tasks,
    };
    fit.clamp(1, tasks.max(1))
}

/// The lanes to run `tasks` builds over `area` pixels in, and the reservation
/// that holds the concurrent scratch while they run. One lane takes none: a
/// serial build holds what it did before effects ran concurrently.
fn reserve(tasks: usize, area: u64) -> (usize, Option<Reservation<'static>>) {
    #[cfg(test)]
    if let Some(forced) = FORCE_LANES.get() {
        return (forced.clamp(1, tasks.max(1)), None);
    }
    if tasks <= 1 {
        return (1, None);
    }
    let per_task = area.saturating_mul(SCRATCH_PX_BYTES);
    let gov = governor();
    let wanted = lanes(tasks, per_task, gov.room());
    if wanted <= 1 {
        return (1, None);
    }
    match gov.reserve_if_room(per_task.saturating_mul(wanted as u64)) {
        Some(held) => (wanted, Some(held)),
        None => (1, None),
    }
}

/// Run `build` over every task, at most as many at once as the memory room
/// holds, returning each task with its result in task order.
pub(super) fn build_tasks<T, R>(
    tasks: Vec<T>,
    area: u64,
    build: impl Fn(T) -> R + Sync,
) -> Vec<(T, R)>
where
    T: Copy + Send + Sync,
    R: Send,
{
    let (lanes, _held) = reserve(tasks.len(), area);
    if lanes <= 1 {
        return tasks.into_iter().map(|task| (task, build(task))).collect();
    }
    let mut out = Vec::with_capacity(tasks.len());
    for chunk in tasks.chunks(lanes) {
        out.par_extend(chunk.par_iter().map(|&task| (task, build(task))));
    }
    out
}

#[cfg(test)]
#[path = "parallel_tests.rs"]
mod tests;
