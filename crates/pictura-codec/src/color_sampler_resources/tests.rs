use super::*;
use crate::image_resources::ImageResource;
use crate::{read_psd, write_psd};
use pictura_core::{BitDepth, ColorMode};

/// A 1073 payload built field by field from the observed layout, independent
/// of the encoder: `(y, x, space, depth)` per record.
fn payload_1073(version: u32, records: &[(f32, f32, i16, u16)]) -> Vec<u8> {
    let mut out = Vec::new();
    out.extend_from_slice(&version.to_be_bytes());
    out.extend_from_slice(&(records.len() as u32).to_be_bytes());
    for &(y, x, space, depth) in records {
        out.extend_from_slice(&[0, 14]);
        out.extend_from_slice(&y.to_be_bytes());
        out.extend_from_slice(&x.to_be_bytes());
        out.extend_from_slice(&space.to_be_bytes());
        out.extend_from_slice(&depth.to_be_bytes());
    }
    out
}

/// A 1038 payload: `(y, x, space)` per record, positions in 1/32 pixel.
fn payload_1038(records: &[(i32, i32, i16)]) -> Vec<u8> {
    let mut out = Vec::new();
    out.extend_from_slice(&1u32.to_be_bytes());
    out.extend_from_slice(&(records.len() as u32).to_be_bytes());
    for &(y, x, space) in records {
        out.extend_from_slice(&y.to_be_bytes());
        out.extend_from_slice(&x.to_be_bytes());
        out.extend_from_slice(&space.to_be_bytes());
    }
    out
}

fn other() -> ImageResource {
    frame_image_resource(1005, "", &[0; 16])
}

fn doc_with(resources: &[ImageResource]) -> Document {
    let mut doc = Document::new(400, 300, ColorMode::Rgb, BitDepth::Eight);
    doc.image_resources = encode_image_resources(resources).into();
    resolve(&mut doc);
    doc
}

fn samplers(doc: &Document) -> Vec<(i32, i32, SamplerSpace, u8)> {
    doc.annotations
        .markers(MarkerKind::ColorSampler)
        .iter()
        .map(|m| (m.x, m.y, m.readout.space, m.readout.depth))
        .collect()
}

fn six_records() -> Vec<(f32, f32, i16, u16)> {
    (0..6)
        .map(|i| (10.25 + i as f32, 20.75 + i as f32, -1, 8))
        .collect()
}

fn stored(section: &[u8], id: u16) -> Option<Vec<u8>> {
    decode_section(section)
        .0
        .into_iter()
        .find(|r| r.id == id)
        .map(|r| r.data)
}

#[test]
fn samplers_read_from_resource_1073() {
    let data = payload_1073(3, &[(40.5, 50.5, -1, 8), (260.5, 350.5, 2, 16)]);
    let doc = doc_with(&[other(), frame_image_resource(SAMPLERS, "", &data)]);
    assert_eq!(
        samplers(&doc),
        [
            (50, 40, SamplerSpace::Actual, 8),
            (350, 260, SamplerSpace::Cmyk, 16)
        ]
    );
}

#[test]
fn samplers_fall_back_to_resource_1038() {
    let data = payload_1038(&[(1296, 1616, 7)]);
    let doc = doc_with(&[frame_image_resource(LEGACY_SAMPLERS, "", &data)]);
    assert_eq!(samplers(&doc), [(50, 40, SamplerSpace::Lab, 8)]);
}

#[test]
fn every_space_code_maps_to_its_readout() {
    let codes = [-1, 0, 1, 2, 7, 8, 12, 3];
    let records: Vec<_> = codes.iter().map(|&c| (1.5, 1.5, c, 32)).collect();
    let decoded = decode_samplers(&payload_1073(3, &records)).expect("decodes");
    let spaces: Vec<_> = decoded.iter().map(|r| to_marker(r).readout.space).collect();
    use SamplerSpace::*;
    assert_eq!(
        spaces,
        [Actual, Rgb, Hsb, Cmyk, Lab, Grayscale, TotalInk, Actual]
    );
    for space in [Actual, Rgb, Hsb, Cmyk, Lab, Grayscale, TotalInk] {
        assert_eq!(space_from_code(space_code(space)), space);
    }
}

#[test]
fn only_the_first_four_records_become_samplers() {
    let records: Vec<_> = (0..10).map(|i| (1.5, i as f32 + 0.5, -1, 8)).collect();
    let data = payload_1073(3, &records);
    let doc = doc_with(&[frame_image_resource(SAMPLERS, "", &data)]);
    let xs: Vec<_> = samplers(&doc).iter().map(|s| s.0).collect();
    assert_eq!(xs, [0, 1, 2, 3]);
}

#[test]
fn malformed_sampler_resource_reads_as_no_samplers() {
    let mut truncated = payload_1073(3, &[(1.5, 1.5, -1, 8), (2.5, 2.5, -1, 8)]);
    truncated.truncate(truncated.len() - 3);
    let wrong_version = payload_1073(2, &[(1.5, 1.5, -1, 8)]);
    for data in [truncated, wrong_version, vec![0, 0, 0]] {
        let mut source = Document::new(8, 8, ColorMode::Rgb, BitDepth::Eight);
        source.image_resources =
            encode_image_resources(&[frame_image_resource(SAMPLERS, "", &data)]).into();
        let back = read_psd(&write_psd(&source).expect("write")).expect("read");
        assert!(samplers(&back).is_empty());
        assert_eq!(stored(&back.image_resources, SAMPLERS), Some(data.clone()));
        assert!(samplers(&doc_with(&[frame_image_resource(SAMPLERS, "", &data)])).is_empty());
    }
}

#[test]
fn unreadable_1073_falls_back_to_1038_and_keeps_its_bytes() {
    let newer = payload_1073(4, &[(1.5, 1.5, -1, 8)]);
    let section = encode_image_resources(&[
        other(),
        frame_image_resource(LEGACY_SAMPLERS, "", &payload_1038(&[(1296, 1616, 7)])),
        frame_image_resource(SAMPLERS, "", &newer),
    ]);
    let mut doc = Document::new(400, 300, ColorMode::Rgb, BitDepth::Eight);
    doc.image_resources = section.clone().into();
    resolve(&mut doc);
    assert_eq!(samplers(&doc), [(50, 40, SamplerSpace::Lab, 8)]);
    assert_eq!(resources_for_output(&doc, section.clone()), section);
}

#[test]
fn placing_a_sampler_replaces_an_unreadable_resource() {
    let section = encode_image_resources(&[
        other(),
        frame_image_resource(SAMPLERS, "", &payload_1073(4, &[(1.5, 1.5, -1, 8)])),
    ]);
    let mut doc = Document::new(400, 300, ColorMode::Rgb, BitDepth::Eight);
    doc.image_resources = section.clone().into();
    resolve(&mut doc);
    assert!(samplers(&doc).is_empty());
    doc.annotations.add(MarkerKind::ColorSampler, 5, 6);
    let out = resources_for_output(&doc, section);
    assert_eq!(
        stored(&out, SAMPLERS).expect("1073"),
        payload_1073(3, &[(6.5, 5.5, -1, 8)])
    );
    assert!(stored(&out, LEGACY_SAMPLERS).is_some());
    assert!(stored(&out, 1005).is_some());
}

#[test]
fn samplers_round_trip_through_a_psd() {
    let mut doc = Document::new(20, 10, ColorMode::Rgb, BitDepth::Eight);
    doc.annotations.add(MarkerKind::ColorSampler, 2, 3);
    doc.annotations.add(MarkerKind::ColorSampler, 7, 1);
    doc.annotations.set_sampler_readout(
        0,
        SamplerReadout {
            space: SamplerSpace::Hsb,
            depth: 32,
        },
    );
    doc.annotations.set_sampler_readout(
        1,
        SamplerReadout {
            space: SamplerSpace::Grayscale,
            depth: 8,
        },
    );
    let back = read_psd(&write_psd(&doc).expect("write")).expect("read");
    assert_eq!(
        samplers(&back),
        [
            (2, 3, SamplerSpace::Hsb, 32),
            (7, 1, SamplerSpace::Grayscale, 8)
        ]
    );
}

#[test]
fn written_payloads_match_the_observed_layout() {
    let mut doc = Document::new(400, 300, ColorMode::Rgb, BitDepth::Eight);
    doc.annotations.add(MarkerKind::ColorSampler, 50, 40);
    doc.annotations.add(MarkerKind::ColorSampler, 350, 260);
    doc.annotations.set_sampler_readout(
        1,
        SamplerReadout {
            space: SamplerSpace::Cmyk,
            depth: 8,
        },
    );
    let section = resources_for_output(&doc, Vec::new());
    assert_eq!(
        stored(&section, SAMPLERS).expect("1073"),
        payload_1073(3, &[(40.5, 50.5, -1, 8), (260.5, 350.5, 2, 8)])
    );
    assert_eq!(
        stored(&section, LEGACY_SAMPLERS).expect("1038"),
        payload_1038(&[(1296, 1616, -1), (8336, 11216, 2)])
    );
}

#[test]
fn unchanged_samplers_keep_their_bytes() {
    let section = encode_image_resources(&[
        other(),
        frame_image_resource(LEGACY_SAMPLERS, "", &payload_1038(&[(1300, 1620, -1)])),
        frame_image_resource(SAMPLERS, "", &payload_1073(3, &[(40.625, 50.625, -1, 8)])),
    ]);
    let mut doc = Document::new(400, 300, ColorMode::Rgb, BitDepth::Eight);
    doc.image_resources = section.clone().into();
    resolve(&mut doc);
    assert_eq!(samplers(&doc), [(50, 40, SamplerSpace::Actual, 8)]);
    assert_eq!(resources_for_output(&doc, section.clone()), section);

    let legacy_only = encode_image_resources(&[frame_image_resource(
        LEGACY_SAMPLERS,
        "",
        &payload_1038(&[(1300, 1620, 7)]),
    )]);
    doc.image_resources = legacy_only.clone().into();
    resolve(&mut doc);
    assert_eq!(resources_for_output(&doc, legacy_only.clone()), legacy_only);
}

#[test]
fn records_past_the_fourth_follow_an_edit() {
    let section = encode_image_resources(&[
        other(),
        frame_image_resource(SAMPLERS, "", &payload_1073(3, &six_records())),
    ]);
    let mut doc = Document::new(400, 300, ColorMode::Rgb, BitDepth::Eight);
    doc.image_resources = section.clone().into();
    resolve(&mut doc);
    assert!(doc
        .annotations
        .move_marker(MarkerKind::ColorSampler, 0, 100, 200));
    let out = resources_for_output(&doc, section);

    let mut expected = six_records();
    expected[0] = (200.5, 100.5, -1, 8);
    for record in &mut expected[1..4] {
        record.0 = record.0.floor() + 0.5;
        record.1 = record.1.floor() + 0.5;
    }
    assert_eq!(
        stored(&out, SAMPLERS).expect("1073"),
        payload_1073(3, &expected)
    );
    let legacy: Vec<_> = expected
        .iter()
        .map(|&(y, x, space, _)| ((y * 32.0) as i32, (x * 32.0) as i32, space))
        .collect();
    assert_eq!(
        stored(&out, LEGACY_SAMPLERS).expect("1038"),
        payload_1038(&legacy)
    );
    assert!(stored(&out, 1005).is_some());
}

#[test]
fn cleared_samplers_remove_both_resources() {
    let section = encode_image_resources(&[
        other(),
        frame_image_resource(LEGACY_SAMPLERS, "", &payload_1038(&[(16, 16, -1)])),
        frame_image_resource(SAMPLERS, "", &payload_1073(3, &six_records())),
    ]);
    let mut doc = Document::new(400, 300, ColorMode::Rgb, BitDepth::Eight);
    doc.image_resources = section.clone().into();
    resolve(&mut doc);
    assert!(doc.annotations.clear(MarkerKind::ColorSampler));
    assert_eq!(
        resources_for_output(&doc, section),
        encode_image_resources(&[other()])
    );
    let empty = Document::new(8, 8, ColorMode::Rgb, BitDepth::Eight);
    assert!(resources_for_output(&empty, Vec::new()).is_empty());
}
