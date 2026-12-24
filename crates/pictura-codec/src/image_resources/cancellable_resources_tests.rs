use super::*;
use pictura_core::job::{self, JobProgress};

#[test]
fn psd_scoped_image_resources_preserve_records_and_tail() {
    let large: Vec<_> = (0..100_001).map(|i| (i % 251) as u8).collect();
    let records = [
        frame_image_resource(0xf888, "opaque", &large),
        frame_image_resource(1057, "version", &[0, 0, 0, 1, 0]),
    ];
    let mut bytes = encode_image_resources(&records);
    let end = bytes.len();
    bytes.extend_from_slice(b"trailing unknown resource");
    let job = JobProgress::new();
    let (actual, consumed) = job::scope(&job, || decode_section(&bytes));
    assert_eq!(actual.as_slice(), records.as_slice());
    assert_eq!(consumed, end);
    assert!(bytes[consumed..].starts_with(b"trailing"));
    job.cancel();
    let (cancelled, used) = job::scope(&job, || decode_section(&bytes));
    assert!(cancelled.is_empty());
    assert_eq!(used, 0);
}
