//! Mesh files, mask sources and Pin Edges.

use super::*;
use pictura_core::PixelBuffer;

fn warped(w: u32, h: u32) -> LiquifyMesh {
    let mut mesh = LiquifyMesh::new(w, h);
    mesh.stroke_to(
        &LiquifyBrush::new(LiquifyTool::ForwardWarp, 30.0),
        [30.0, 30.0, 1.0],
        [44.0, 34.0, 1.0],
    )
    .expect("the drag changes the mesh");
    mesh
}

fn saved(mesh: &LiquifyMesh) -> Vec<u8> {
    let mut bytes = Vec::new();
    mesh.write_file(&mut bytes).unwrap();
    bytes
}

fn load(bytes: &[u8]) -> Result<LiquifyMesh, LiquifyMeshFileError> {
    LiquifyMesh::read_file(bytes, bytes.len() as u64)
}

#[test]
fn a_mesh_file_round_trips_the_displacement() {
    let mut mesh = warped(81, 60);
    assert_eq!(load(&saved(&mesh)).unwrap(), mesh);
    // The freeze mask belongs to the dialog, not the file.
    let bytes = saved(&mesh);
    mesh.freeze_all();
    assert_eq!(saved(&mesh), bytes);
}

#[test]
fn a_mesh_file_scales_to_another_layer() {
    let mesh = warped(80, 60);
    let large = load(&saved(&mesh)).unwrap().scaled_to(160, 120);
    let small = mesh.displacement(36.0, 32.0);
    let big = large.displacement(72.0, 64.0);
    assert!(small[0].abs() > 1.0, "{small:?}");
    for axis in 0..2 {
        assert!(
            (big[axis] - 2.0 * small[axis]).abs() < 0.2,
            "{small:?} {big:?}"
        );
    }
}

#[test]
fn a_foreign_or_damaged_mesh_file_is_refused() {
    use LiquifyMeshFileError::{Damaged, NewerVersion, NotAMesh};
    let good = saved(&warped(80, 60));
    assert!(matches!(load(b""), Err(NotAMesh)));
    assert!(matches!(load(b"some other program's mesh"), Err(NotAMesh)));

    let edited = |at: usize, value: [u8; 4]| {
        let mut bytes = good.clone();
        bytes[at..at + 4].copy_from_slice(&value);
        load(&bytes)
    };
    assert!(matches!(edited(8, 2u32.to_le_bytes()), Err(NewerVersion)));
    // A width, cell or column count the length does not back.
    for at in [12, 16, 20, 24, 28] {
        for value in [0, u32::MAX, 299_999] {
            assert!(
                matches!(edited(at, u32::to_le_bytes(value)), Err(Damaged)),
                "{at} {value}"
            );
        }
    }
    for offset in [f32::NAN, f32::INFINITY, 1.0e9] {
        assert!(matches!(edited(32, offset.to_le_bytes()), Err(Damaged)));
    }
    for len in [9, 31, 32, good.len() - 1] {
        assert!(matches!(load(&good[..len]), Err(Damaged)), "{len}");
    }
}

/// `scaled_to` keeps the nodes of a same-sized mesh, so a consistent file with
/// another node spacing would not fit the session's grid.
#[test]
fn a_mesh_file_with_another_node_spacing_is_refused() {
    let (width, height) = (80u32, 60u32);
    for cell in [1u32, 4, 8, 64] {
        let (cols, rows) = (width.div_ceil(cell) + 2, height.div_ceil(cell) + 2);
        let mut bytes = saved(&LiquifyMesh::new(width, height))[..12].to_vec();
        for field in [width, height, cell, cols, rows] {
            bytes.extend(field.to_le_bytes());
        }
        bytes.resize(32 + (cols * rows) as usize * 8, 0);
        assert!(
            matches!(load(&bytes), Err(LiquifyMeshFileError::Damaged)),
            "{cell}"
        );
    }
}

#[test]
fn a_coverage_plane_combines_with_the_freeze_mask() {
    let (w, h) = (40u32, 40u32);
    let plane = |inside: &dyn Fn(usize, usize) -> bool| -> Vec<u8> {
        (0..(w * h) as usize)
            .map(|i| u8::from(inside(i % 40, i / 40)) * 255)
            .collect()
    };
    let left = plane(&|x, _| x < 20);
    let top = plane(&|_, y| y < 20);
    // Freeze after combining the top half into a frozen left half, at the
    // centres of the top-left, top-right, bottom-left, bottom-right quarters.
    let quarters = |how| {
        let mut mesh = LiquifyMesh::new(w, h);
        assert!(mesh.combine_freeze(&left, FreezeCombine::Replace));
        assert!(mesh.combine_freeze(&top, how));
        [[10.5, 10.5], [30.5, 10.5], [10.5, 30.5], [30.5, 30.5]].map(|p| mesh.freeze_at(p[0], p[1]))
    };
    assert_eq!(quarters(FreezeCombine::Replace), [1.0, 1.0, 0.0, 0.0]);
    assert_eq!(quarters(FreezeCombine::Add), [1.0, 1.0, 1.0, 0.0]);
    assert_eq!(quarters(FreezeCombine::Subtract), [0.0, 0.0, 1.0, 0.0]);
    assert_eq!(quarters(FreezeCombine::Intersect), [1.0, 0.0, 0.0, 0.0]);
    assert_eq!(quarters(FreezeCombine::Invert), [0.0, 1.0, 1.0, 0.0]);

    let mut mesh = LiquifyMesh::new(w, h);
    assert!(!mesh.combine_freeze(&left[1..], FreezeCombine::Replace));
    assert_eq!(mesh, LiquifyMesh::new(w, h));
}

#[test]
fn pinned_edges_stay_bit_identical() {
    let (w, h) = (120usize, 90usize);
    let n = w * h;
    let mut before = PixelBuffer::new(w as u32, h as u32, 3);
    for c in 0..3 {
        for i in 0..n {
            before.data[c * n + i] = ((i % w * 7 + i / w * 13 + c * 50) % 256) as u8;
        }
    }
    let clip = PsdRect {
        left: 11,
        top: 7,
        right: 98,
        bottom: 80,
    };
    for (clip, [l, t, r, b]) in [(None, [0, 0, w, h]), (Some(clip), [11, 7, 98, 80])] {
        for tool in [
            LiquifyTool::ForwardWarp,
            LiquifyTool::PushLeft,
            LiquifyTool::Twirl,
            LiquifyTool::Bloat,
            LiquifyTool::Mirror,
            LiquifyTool::Turbulence,
        ] {
            let render = |pin_edges| {
                let mut mesh = LiquifyMesh::new(w as u32, h as u32);
                mesh.set_clip(clip);
                let brush = LiquifyBrush {
                    pin_edges,
                    ..LiquifyBrush::new(tool, 60.0)
                };
                mesh.stroke_to(&brush, [2.0, 45.0, 1.0], [118.0, 40.0, 1.0]);
                mesh.stroke_to(&brush, [60.0, 2.0, 1.0], [55.0, 88.0, 1.0]);
                let mut out = before.clone();
                liquify(&mut out, &mesh).unwrap();
                out.data.to_vec()
            };
            let border = |i: usize| {
                let (x, y) = (i % n % w, i % n / w);
                (l..r).contains(&x)
                    && (t..b).contains(&y)
                    && (x == l || x == r - 1 || y == t || y == b - 1)
            };
            let source = before.data.to_vec();
            let (pinned, free) = (render(true), render(false));
            assert!(
                (0..3 * n)
                    .filter(|&i| border(i))
                    .all(|i| pinned[i] == source[i]),
                "{tool:?} moved a pinned border"
            );
            assert!(
                (0..3 * n)
                    .filter(|&i| border(i))
                    .any(|i| free[i] != source[i]),
                "{tool:?} reaches the border unpinned"
            );
            assert_ne!(pinned, source, "{tool:?} still works inside");
        }
    }
}

#[test]
fn pin_edges_does_not_hold_back_reconstruct() {
    let mut mesh = LiquifyMesh::new(60, 60);
    mesh.stroke_to(
        &LiquifyBrush::new(LiquifyTool::ForwardWarp, 30.0),
        [2.0, 30.0, 1.0],
        [12.0, 30.0, 1.0],
    );
    let moved = mesh.displacement(2.5, 30.5)[0].abs();
    assert!(moved > 0.5);
    let ease = LiquifyBrush {
        pin_edges: true,
        ..LiquifyBrush::new(LiquifyTool::Reconstruct, 40.0)
    };
    for _ in 0..5 {
        mesh.hold(&ease, [2.0, 30.0, 1.0]);
    }
    assert!(mesh.displacement(2.5, 30.5)[0].abs() < moved / 2.0);
}
