#![no_main]
use libfuzzer_sys::fuzz_target;
use pictura_codec::{read_psd_within, ImageBudget, Policy};
mod bounds;

fuzz_target!(|data: &[u8]| {
    if data.len() <= 1_048_576 {
        let budget = ImageBudget {
            max_dimension: 512,
            max_alloc_bytes: 1_048_576,
            max_document_bytes: 4_194_304,
            max_tiled_bytes: 4_194_304,
        };
        if bounds::within_dimensions(data) {
            let _ = read_psd_within(data, Policy::Preserve, budget);
        }
    }
});
