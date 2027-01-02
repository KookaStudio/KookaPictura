//! Camera raw opens (#400): File ▸ Open of a DNG, CR2, CR3, NEF, ARW, ORF, RW2 or RAF decodes
//! on a worker, leaves the decoded source on the view for the Pictura Raw dialog,
//! then develops it at full size on a worker into a new 16-bit RGB document.

mod imp;
mod preview_detail;
mod processor;
mod rendered;
mod save_dng;
#[cfg(test)]
mod save_dng_tests;
mod smart_object;
mod store;
#[cfg(test)]
mod store_tests;
#[cfg(test)]
mod tests;
mod update;
mod workflow;
#[cfg(test)]
mod workflow_tests;

pub use rendered::{raw_has_saved_edits, raw_save_rendered_start};
pub use workflow::{raw_preset_from_xmp, raw_preset_to_xmp, raw_set_workflow};

use super::super::qobject::PictureView;
pub(in crate::cxxqt_object) use imp::PendingRaw;
pub use imp::{
    open_raw_develop_start, open_raw_start, raw_as_shot_temperature, raw_as_shot_tint, raw_preview,
    raw_save_settings, raw_seed_settings, raw_sniff_path,
};
pub use preview_detail::{
    raw_preview_cancel, raw_preview_detail_crop, raw_preview_detail_new, raw_preview_dimensions,
    raw_preview_display, raw_preview_display_crop, raw_preview_histogram, raw_preview_image,
    raw_preview_ready, raw_preview_size, raw_preview_submit, raw_preview_tile_size,
    raw_preview_tile_submit, RawPreviewDetail,
};
#[allow(unused_imports)]
pub(in crate::cxxqt_object) use processor::{
    decode_for_processor, load_bounded_processor_raw, BoundedRawSource,
};
pub use processor::{image_processor_raw_preview_start, image_processor_raw_validate};
pub use save_dng::{
    raw_dng_default_path, raw_save_dng_cancel, raw_save_dng_finish, raw_save_dng_progress,
    raw_save_dng_running, raw_save_dng_start,
};
pub use smart_object::{
    open_raw_smart_object_start, raw_smart_object_preview_start, raw_smart_object_suffix,
};
pub use update::{raw_can_export_settings, raw_source_is_dng, raw_start_settings_update};
