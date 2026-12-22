//! Memory accounting (#1211, `docs/10-workflow-io/scratch-disks-and-memory.md`,
//! Memory accounting model): the host reader, the process-wide governor, the
//! tile census history's budget is checked against (#1215), and tile eviction
//! to packed RAM and the scratch disk (#1217).

mod census;
pub mod eviction;
mod governor;
pub mod system;

pub use census::{Side, TileCensus};
pub use governor::{
    ceiling_of, clear_refusal, fail_next_plane_for_test, governor, last_refusal, less_headroom,
    limit_of, pressure_of, record_refusal, refused_by_setting, render_cache_budget_of, room_of,
    set_host_for_test, setting_refuses, try_buffer, try_filled_plane, try_plane, used_of, Governor,
    Limit, MemoryError, MemoryStatus, Pressure, Reservation, CANVAS_SCALE_BYTES,
    DEFAULT_USAGE_PERCENT, DISPLAY_CAP, DISPLAY_SHARE, HISTORY_SHARE,
};
pub use system::{available_memory, total_memory, HostPaths, HostReading};

#[cfg(test)]
mod tests;
