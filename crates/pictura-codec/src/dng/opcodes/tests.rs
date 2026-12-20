use super::*;

/// An opcode list: `(id, flags, parameters)` per opcode.
fn list(ops: &[(u32, u32, Vec<u8>)]) -> Vec<u8> {
    let mut out = (ops.len() as u32).to_be_bytes().to_vec();
    for (id, flags, params) in ops {
        for v in [*id, 0x0104_0000, *flags, params.len() as u32] {
            out.extend(v.to_be_bytes());
        }
        out.extend(params);
    }
    out
}

fn words(values: &[u32]) -> Vec<u8> {
    values.iter().flat_map(|v| v.to_be_bytes()).collect()
}

fn doubles(values: &[f64]) -> Vec<u8> {
    values.iter().flat_map(|v| v.to_be_bytes()).collect()
}

fn header(area: [u32; 4], plane: u32, planes: u32, pitch: [u32; 2]) -> Vec<u8> {
    let mut v = area.to_vec();
    v.extend([plane, planes, pitch[0], pitch[1]]);
    words(&v)
}

fn polynomial(area: [u32; 4], plane: u32, pitch: [u32; 2], c: &[f64]) -> Vec<u8> {
    let mut p = header(area, plane, 1, pitch);
    p.extend((c.len() as u32 - 1).to_be_bytes());
    p.extend(doubles(c));
    p
}

fn run(ops: &[(u32, u32, Vec<u8>)], samples: &mut Vec<u16>, size: (usize, usize), spp: usize) {
    let image = Image {
        width: size.0,
        height: size.1,
        spp,
    };
    parse(&list(ops))
        .unwrap()
        .apply(samples, image, Rect::full(size.0, size.1), u64::MAX)
        .unwrap();
}

#[test]
fn polynomial_maps_its_plane_and_clips() {
    // A 2 × 2 RGB plane; x² on green only, then 2x on blue, clipped at 1.
    let ops = [
        (
            MAP_POLYNOMIAL,
            0,
            polynomial([0, 0, 2, 2], 1, [1, 1], &[0.0, 0.0, 1.0]),
        ),
        (
            MAP_POLYNOMIAL,
            0,
            polynomial([0, 0, 2, 2], 2, [1, 1], &[0.0, 2.0]),
        ),
        (99, OPTIONAL, vec![1, 2, 3]),
    ];
    assert_eq!(
        parse(&list(&ops)).unwrap().ops.len(),
        2,
        "unknown opcodes are skipped"
    );
    let half = 32768u16;
    let mut samples = vec![half; 12];
    run(&ops, &mut samples, (2, 2), 3);
    let squared = ((32768.0f64 / 65535.0).powi(2) * 65535.0).round() as u16;
    for px in samples.as_chunks::<3>().0 {
        assert_eq!(*px, [half, squared, 65535]);
    }
}

#[test]
fn area_and_pitch_limit_the_samples() {
    let ops = [(
        MAP_POLYNOMIAL,
        0,
        polynomial([1, 1, 9, 9], 0, [2, 3], &[0.0, 0.5]),
    )];
    let mut samples = vec![1000u16; 16];
    run(&ops, &mut samples, (4, 4), 1);
    let mapped: Vec<usize> = (0..16).filter(|&i| samples[i] == 500).collect();
    // Rows 1 and 3, columns 1 (and 4, past the plane).
    assert_eq!(mapped, vec![5, 13]);
}

#[test]
fn bounds_keep_the_pitch_phase() {
    // Columns 0, 3, 6 of the area; a trim to columns 2.. leaves 3 and 6.
    let ops = [
        (TRIM_BOUNDS, 0, words(&[0, 2, 1, 8])),
        (
            MAP_POLYNOMIAL,
            0,
            polynomial([0, 0, 1, 8], 0, [1, 3], &[0.0, 0.5]),
        ),
    ];
    let mut samples = vec![1000u16; 8];
    run(&ops, &mut samples, (8, 1), 1);
    let mapped: Vec<usize> = (0..8).filter(|&i| samples[i] == 500).collect();
    assert_eq!(mapped, vec![3, 6]);
}

#[test]
fn table_clamps_past_its_end() {
    let mut params = header([0, 0, 1, 3], 0, 1, [1, 1]);
    params.extend(3u32.to_be_bytes());
    [10u16, 20, 30]
        .iter()
        .for_each(|v| params.extend(v.to_be_bytes()));
    let mut samples = vec![0u16, 1, 60000];
    run(&[(MAP_TABLE, 0, params)], &mut samples, (3, 1), 1);
    assert_eq!(samples, vec![10, 20, 30]);
}

#[test]
fn float_samples_keep_their_range() {
    // List 1 on float stored values: a scale is not clipped at 1.
    let mut params = header([0, 0, 1, 2], 0, 1, [1, 1]);
    params.extend(1u32.to_be_bytes());
    params.extend(4f32.to_be_bytes());
    let image = Image {
        width: 2,
        height: 1,
        spp: 1,
    };
    let mut samples = vec![0.5f32, 2.0];
    parse(&list(&[(SCALE_PER_ROW, 0, params)]))
        .unwrap()
        .apply(&mut samples, image, Rect::full(2, 1), u64::MAX)
        .unwrap();
    assert_eq!(samples, vec![2.0, 8.0]);
}

/// One opcode of each DNG 1.4 id, each well formed.
fn every_opcode() -> Vec<(u32, u32, Vec<u8>)> {
    let area = header([0, 0, 4, 4], 0, 1, [1, 1]);
    let with = |extra: Vec<u8>| [area.clone(), extra].concat();
    let mut gain = words(&[2, 2]);
    gain.extend(doubles(&[1.0, 1.0, 0.0, 0.0]));
    gain.extend(words(&[1]));
    gain.extend([1f32, 2.0, 3.0, 4.0].iter().flat_map(|v| v.to_be_bytes()));
    let mut line = words(&[4]);
    line.extend([1f32; 4].iter().flat_map(|v| v.to_be_bytes()));
    vec![
        (
            WARP_RECTILINEAR,
            0,
            [
                words(&[1]),
                doubles(&[1.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.5, 0.5]),
            ]
            .concat(),
        ),
        (
            WARP_FISHEYE,
            0,
            [words(&[1]), doubles(&[1.0, 0.0, 0.0, 0.0, 0.5, 0.5])].concat(),
        ),
        (
            FIX_VIGNETTE_RADIAL,
            0,
            doubles(&[0.1, 0.0, 0.0, 0.0, 0.0, 0.5, 0.5]),
        ),
        (FIX_BAD_PIXELS_CONSTANT, 0, words(&[0, 0])),
        (FIX_BAD_PIXELS_LIST, 0, words(&[0, 1, 1, 1, 1, 0, 0, 2, 2])),
        (TRIM_BOUNDS, 0, words(&[0, 0, 4, 4])),
        (MAP_TABLE, 0, with([words(&[1]), vec![0, 1]].concat())),
        (
            MAP_POLYNOMIAL,
            0,
            with([words(&[0]), doubles(&[0.5])].concat()),
        ),
        (GAIN_MAP, 0, with(gain)),
        (DELTA_PER_ROW, 0, with(line.clone())),
        (DELTA_PER_COLUMN, 0, with(line.clone())),
        (SCALE_PER_ROW, 0, with(line.clone())),
        (SCALE_PER_COLUMN, 0, with(line)),
    ]
}

// dng_opcode_hostile
#[test]
fn hostile_opcode_lists_fail_cleanly() {
    let whole = list(&every_opcode());
    let parsed = parse(&whole).unwrap();
    assert_eq!(parsed.ops.len(), 13);
    let mut samples = vec![100u16; 16];
    parsed
        .apply(
            &mut samples,
            Image {
                width: 4,
                height: 4,
                spp: 1,
            },
            Rect::full(4, 4),
            u64::MAX,
        )
        .unwrap();
    for cut in 0..whole.len() {
        let mut prefix = whole[..cut].to_vec();
        // Keep the count honest so the cut lands inside an opcode.
        if cut >= 4 {
            prefix[..4].copy_from_slice(&13u32.to_be_bytes());
        }
        assert!(parse(&prefix).is_err(), "prefix of {cut} bytes");
    }
    // Each opcode with one parameter byte too many.
    for (id, flags, params) in every_opcode() {
        let long = [params, vec![0]].concat();
        assert!(
            parse(&list(&[(id, flags, long)])).is_err(),
            "id {id} padded"
        );
    }

    // dng_opcode_optional_malformed
    let short_trim = words(&[0, 0, 1]);
    let skipped = parse(&list(&[(TRIM_BOUNDS, OPTIONAL, short_trim.clone())])).unwrap();
    assert!(
        skipped.ops.is_empty() && skipped.skipped.is_empty(),
        "optional is skipped"
    );
    assert!(parse(&list(&[(TRIM_BOUNDS, 0, short_trim)])).is_err());

    let too_many = vec![(TRIM_BOUNDS, 0, words(&[0, 0, 1, 1])); MAX_OPS + 1];
    assert!(parse(&list(&too_many)).is_err(), "too many opcodes");
    let one = polynomial([0, 0, 1, 1], 0, [1, 1], &[0.0, 1.0]);
    let maps = vec![(MAP_POLYNOMIAL, 0, one.clone()); MAX_MAPS + 1];
    assert!(parse(&list(&maps)).is_err(), "too many maps");
    let zero = polynomial([0, 0, 1, 1], 0, [0, 1], &[0.0, 1.0]);
    assert!(
        parse(&list(&[(MAP_POLYNOMIAL, 0, zero)])).is_err(),
        "zero pitch"
    );
    let mut deep = header([0, 0, 1, 1], 0, 1, [1, 1]);
    deep.extend(9u32.to_be_bytes());
    deep.extend(vec![0u8; 80]);
    assert!(
        parse(&list(&[(MAP_POLYNOMIAL, 0, deep)])).is_err(),
        "degree 9"
    );
    let points = words(&[0, 1_000_001, 0]);
    assert!(
        parse(&list(&[(FIX_BAD_PIXELS_LIST, 0, points)])).is_err(),
        "points"
    );
    let rects = words(&[0, 0, 10_001]);
    assert!(
        parse(&list(&[(FIX_BAD_PIXELS_LIST, 0, rects)])).is_err(),
        "rects"
    );
    let mut grid = header([0, 0, 1, 1], 0, 1, [1, 1]);
    grid.extend(words(&[1001, 1000]));
    grid.extend(doubles(&[1.0, 1.0, 0.0, 0.0]));
    grid.extend(words(&[1]));
    assert!(parse(&list(&[(GAIN_MAP, 0, grid)])).is_err(), "gain points");
    let mut covering = words(&[0, 0, 5]);
    covering.extend(words(&[0, 0, 4, 4]).repeat(5));
    let covering = parse(&list(&[(FIX_BAD_PIXELS_LIST, 0, covering)])).unwrap();
    let image = Image {
        width: 4,
        height: 4,
        spp: 1,
    };
    assert!(
        covering
            .apply(&mut vec![0u16; 16], image, Rect::full(4, 4), u64::MAX)
            .is_err(),
        "rectangles covering the image five times"
    );
    let phase = words(&[0, 4]);
    assert!(
        parse(&list(&[(FIX_BAD_PIXELS_CONSTANT, 0, phase)])).is_err(),
        "phase"
    );
    let planes = [words(&[5]), doubles(&[0.0; 32])].concat();
    assert!(
        parse(&list(&[(WARP_RECTILINEAR, 0, planes)])).is_err(),
        "warp planes"
    );
}

#[test]
fn bad_pixels_fall_back_to_farther_neighbours() {
    // A 16 × 1 RGB row with pixels 0–3 bad: each takes the nearest reach
    // (1, 2, 4) at which a good same-plane neighbour exists.
    let mut samples: Vec<u16> = (0..16).flat_map(|x| [x * 100, 7, 7]).collect();
    let params = words(&[0, 0, 1, 0, 0, 1, 4]);
    run(
        &[(FIX_BAD_PIXELS_LIST, 0, params)],
        &mut samples,
        (16, 1),
        3,
    );
    let plane0: Vec<u16> = (0..4).map(|x| samples[x * 3]).collect();
    // 0: pixel 4 at reach 4; 1: pixel 5 at reach 4; 2: pixel 4 at reach 2;
    // 3: pixel 4 at reach 1.
    assert_eq!(plane0, vec![400, 500, 400, 400]);
    assert_eq!(samples[1], 7, "other planes keep their value");
}
