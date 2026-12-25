pub use pictura_color::rec601::luma;

#[cfg(test)]
mod tests {
    use super::*;
    use pictura_color::rec601::LUMA;

    #[test]
    fn weights_sum_to_one_and_mix_channels() {
        let sum: f64 = LUMA.iter().sum();
        assert!((sum - 1.0).abs() < 1e-12);
        assert!((luma(255.0, 255.0, 255.0) - 255.0).abs() < 1e-9);
        assert_eq!(luma(0.0, 0.0, 0.0), 0.0);
        assert!((luma(255.0, 0.0, 0.0) - 0.299 * 255.0).abs() < 1e-9);
    }
}
