use criterion::{black_box, criterion_group, criterion_main, Criterion};
use pictura_core::{
    BitDepth, BlendMode, Channel, ColorMode, Document, LayerParts, LayerStack, LockFlags,
    PixelBuffer, PsdRect,
};

fn image_kernels(c: &mut Criterion) {
    let plane: Vec<f32> = (0..256 * 256).map(|i| (i % 251) as f32 / 250.0).collect();
    let mut image = PixelBuffer::new(256, 256, 4);
    for (i, sample) in image.data.as_mut_slice().iter_mut().enumerate() {
        *sample = (i % 251) as u8;
    }
    let mut doc = Document::new(256, 256, ColorMode::Rgb, BitDepth::Eight);
    let channels = (0..4)
        .map(|id| Channel {
            id: if id == 3 { -1 } else { id },
            data: vec![if id == 3 { 192 } else { 128 }; 256 * 256].into(),
        })
        .collect();
    let layer = pictura_codec::layer_from_parts(LayerParts {
        name: "benchmark".into(),
        rect: PsdRect {
            top: 0,
            left: 0,
            bottom: 256,
            right: 256,
        },
        blend: BlendMode::Normal,
        opacity: 255,
        fill: 255,
        lock: LockFlags::default(),
        visible: true,
        channels,
        ..Default::default()
    });
    doc.layers = LayerStack::from_layers(vec![layer]);
    let src = pictura_color::Profile::srgb();
    let dst = pictura_color::Profile::adobe_rgb();
    let rgb: Vec<u8> = (0..256 * 256 * 3).map(|i| (i % 251) as u8).collect();
    c.bench_function("blur", |b| {
        b.iter(|| {
            black_box(pictura_filters::kernel::gaussian_blur_f32(
                black_box(&plane),
                256,
                256,
                2.0,
            ))
        })
    });
    c.bench_function("resample", |b| {
        b.iter(|| {
            black_box(
                pictura_ops::resize(black_box(&image), 128, 128, pictura_ops::Resample::Bilinear)
                    .unwrap(),
            )
        })
    });
    c.bench_function("composite", |b| {
        b.iter(|| black_box(pictura_render::composite_rgba(black_box(&doc))))
    });
    c.bench_function("icc", |b| {
        b.iter(|| {
            black_box(
                pictura_color::convert(
                    &src,
                    &dst,
                    black_box(&rgb),
                    256,
                    256,
                    3,
                    8,
                    pictura_color::Intent::RelativeColorimetric,
                    false,
                )
                .unwrap(),
            )
        })
    });
}
criterion_group!(benches, image_kernels);
criterion_main!(benches);
