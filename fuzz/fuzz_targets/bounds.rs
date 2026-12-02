/// Reject oversized PSD headers before parsing; incomplete or unrelated inputs
/// still reach the parser so its error paths remain covered.
pub fn within_dimensions(data: &[u8]) -> bool {
    if !data.starts_with(b"8BPS") || data.len() < 22 {
        return true;
    }
    let height = u32::from_be_bytes([data[14], data[15], data[16], data[17]]);
    let width = u32::from_be_bytes([data[18], data[19], data[20], data[21]]);
    width <= 512 && height <= 512
}
