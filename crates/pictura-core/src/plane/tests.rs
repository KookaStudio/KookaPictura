use super::*;

fn pattern(len: usize) -> Vec<u8> {
    (0..len).map(|i| (i.wrapping_mul(37) % 251) as u8).collect()
}

#[test]
fn a_clone_shares_and_a_write_forks() {
    let mut a: Plane<u8> = vec![1, 2, 3, 4].into();
    let b = a.clone();
    assert!(a.shares(&b), "a clone must only bump the refcount");
    assert_eq!(a, b);

    a[0] = 9;
    assert!(!a.shares(&b), "a write must fork the plane");
    assert_eq!(a, vec![9, 2, 3, 4]);
    assert_eq!(b, vec![1, 2, 3, 4], "the sharer keeps the old bytes");
}

#[test]
fn an_ident_is_shared_by_copies_and_lost_by_any_change() {
    let mut a: Plane<u8> = vec![1, 2, 3].into();
    let id = a.ident();
    assert_ne!(id, 0);
    assert_eq!(a.ident(), id, "an ident is stable until a write");
    let b = a.clone();
    assert_eq!(b.ident(), id, "a clone keeps the ident");
    a.as_mut_slice()[0] = 9;
    assert_ne!(a.ident(), id, "a mutable access retires the ident");
    assert_eq!(b.ident(), id, "the untouched copy keeps it");
}

#[test]
fn a_stamp_is_shared_by_copies_and_lost_by_any_change() {
    let mut a: Plane<u8> = vec![1, 2, 3, 4].into();
    assert_eq!(a.stamp(), 0, "a new plane has no stamp");
    let stamp = fresh_stamp();
    a.set_stamp(stamp);
    let b = a.clone();
    assert_eq!(b.stamp(), stamp, "a clone keeps the stamp");
    assert_eq!(a, b);

    let changes: [fn(&mut Plane<u8>); 6] = [
        |p| p[0] = 9,
        |p| p.as_mut_slice()[1] = 9,
        |p| p.extend_from_slice(&[5]),
        |p| p.extend([5u8]),
        |p| p.truncate(1),
        |p| p.clear(),
    ];
    for change in changes {
        let mut c = b.clone();
        change(&mut c);
        assert_eq!(c.stamp(), 0, "every mutable access clears the stamp");
    }
    assert_ne!(fresh_stamp(), stamp);
}

#[test]
fn a_built_plane_holds_what_its_fill_wrote() {
    let p: Plane<u8> = Plane::build(4, |s| s.copy_from_slice(&[4, 3, 2, 1]));
    assert_eq!(p, vec![4, 3, 2, 1]);
    assert_eq!(p.stamp(), 0);
}

#[test]
fn a_unique_plane_writes_in_place() {
    let mut a: Plane<u8> = vec![1, 2, 3, 4].into();
    a.truncate(2);
    a.fill(7);
    assert_eq!(a, vec![7, 7]);
    assert_eq!(a.as_ref(), &[7u8, 7]);
}

#[test]
fn planes_compare_their_bytes_against_every_operand_the_tests_use() {
    let p: Plane<u8> = vec![1, 2, 3].into();
    assert_eq!(p, vec![1, 2, 3]);
    assert_eq!(p, [1u8, 2, 3][..]);
    assert_eq!(p, &[1u8, 2, 3][..]);
    assert_eq!(&p, &[1u8, 2, 3][..]);
    assert_eq!(p, p.clone());
    assert_ne!(p, vec![1, 2]);
}

#[test]
fn an_empty_plane_is_default_and_deref_coerces() {
    let p: Plane<u8> = Plane::default();
    assert_eq!(p.len(), 0);
    let s: &[u8] = &p;
    assert!(s.is_empty());
    let o: Option<Plane<u8>> = Some(vec![5u8].into());
    let d: Option<&[u8]> = o.as_deref();
    assert_eq!(d, Some(&[5u8][..]));
}

#[test]
fn tiling_keeps_every_byte_and_the_identity() {
    let bytes = pattern(300 * 520);
    let mut p: Plane<u8> = bytes.clone().into();
    p.set_stamp(7);
    let ident = p.ident();
    assert!(p.tile(300, 520));
    assert_eq!(p.geometry(), Some((300, 520, 1)));
    assert_eq!(p.tile_count(), 2 * 3);
    assert_eq!((p.stamp(), p.ident()), (7, ident), "tiling changes no byte");
    assert_eq!(p, bytes);
    assert!(
        p.tile(300, 520),
        "tiling again at the same geometry is a no-op"
    );

    let mut odd: Plane<u8> = pattern(10).into();
    assert!(!odd.tile(3, 3), "a partial channel stays flat");
    assert!(!odd.is_tiled());
    let mut empty: Plane<u8> = Plane::default();
    assert!(!empty.tile(4, 4));
}

#[test]
fn tiled_planes_keep_their_std_traits() {
    let bytes = pattern(260 * 270);
    let mut p: Plane<u8> = bytes.clone().into();
    p.tile(260, 270);
    assert_eq!(p, bytes.clone());
    assert_eq!(p.as_ref(), bytes.as_slice());
    assert!(format!("{p:?}").contains("Plane"));
    let seen: Vec<u8> = (&p).into_iter().copied().collect();
    assert_eq!(seen, bytes);
    let flat = Plane::from(bytes.clone());
    assert_eq!(flat, p);
    assert_eq!(p, flat);
    let mut other = p.clone();
    other.write_rect_from(259..260, 269..270, 260, &[0]);
    assert_ne!(p, other);
}

#[test]
fn materialization_counter_counts_tiled_views_only() {
    let mut flat: Plane<u8> = pattern(300 * 300).into();
    let before = materializations();
    let _ = flat.as_slice();
    assert_eq!(materializations(), before, "a flat plane is free");
    flat.tile(300, 300);
    let _ = flat.as_slice();
    assert!(materializations() > before, "a tiled plane materializes");
    assert!(flat.is_mirrored());
    let mark = materializations();
    let _ = flat.as_slice();
    assert_eq!(materializations(), mark, "the view is cached until a write");
    flat.write_rect_from(0..1, 0..1, 300, &[1]);
    assert!(!flat.is_mirrored(), "a write drops the view");
}

#[test]
fn a_whole_plane_write_flattens_a_tiled_plane() {
    let bytes = pattern(300 * 300);
    let mut p: Plane<u8> = bytes.clone().into();
    p.tile(300, 300);
    let holder = p.clone();
    p.as_mut_slice()[0] = 0x99;
    assert!(!p.is_tiled(), "a whole-plane write leaves a flat plane");
    assert_eq!(p[0], 0x99);
    assert_eq!(
        holder.sample(0),
        Some(bytes[0]),
        "the holder keeps its bytes"
    );
}

#[test]
fn a_swapped_tile_moves_its_allocation_and_generation() {
    let bytes = pattern(300 * 300);
    let mut live: Plane<u8> = bytes.clone().into();
    live.tile(300, 300);
    let mut held = live.shared_tile(0).expect("tile 0");
    let (ptr, len) = held.allocation().expect("a dense tile");
    assert_eq!(len, 256 * 256);
    let gen = live.tile_generation(0);
    live.write_rect_from(0..1, 0..1, 300, &[0x77]);
    assert_ne!(live.allocations()[0].0, ptr, "the write forked the tile");
    let written = live.tile_generation(0);
    assert!(live.swap_tile(0, &mut held));
    assert_eq!(live.allocations()[0].0, ptr, "the old allocation is back");
    assert_eq!(live.tile_generation(0), gen, "with its generation");
    assert_eq!(live.sample(0), Some(bytes[0]));
    assert_ne!(held.allocation().map(|a| a.0), Some(ptr));
    assert!(live.swap_tile(0, &mut held));
    assert_eq!(live.tile_generation(0), written);
    assert_eq!(live.sample(0), Some(0x77));
    let mut flat: Plane<u8> = bytes.into();
    assert!(!flat.swap_tile(0, &mut held), "a flat plane has no tiles");
}

#[test]
fn settle_rect_compacts_only_the_requested_tiles() {
    let width = crate::TILE * 2;
    let height = crate::TILE;
    let mut plane = Plane::filled(width, height, 1, 0u8);
    let left = vec![3u8; crate::TILE * crate::TILE];
    let right = vec![7u8; crate::TILE * crate::TILE];
    plane.write_rect_from(0..crate::TILE, 0..height, width, &left);
    plane.write_rect_from(crate::TILE..width, 0..height, width, &right);
    let before = plane.allocated_bytes();
    plane.settle_rect(0..crate::TILE, 0..height);
    assert!(plane.allocated_bytes() < before);
    assert!(plane.allocated_bytes() > 0);
    assert_eq!(plane.sample(0), Some(3));
    assert_eq!(plane.sample(crate::TILE), Some(7));
    plane.settle_rect(crate::TILE..width, 0..height);
    assert_eq!(plane.allocated_bytes(), 0);
}

#[test]
fn cancellable_tile_preserves_stamp_and_discards_partial_conversion() {
    let (width, height) = (crate::TILE * 2 + 3, crate::TILE + 7);
    let values: Vec<u8> = (0..width * height).map(|i| (i % 251) as u8).collect();
    let mut plane: Plane<u8> = values.clone().into();
    plane.set_stamp(crate::fresh_stamp());
    let stamp = plane.stamp();
    let ident = plane.ident();
    let mut checks = 0;
    assert_eq!(
        plane.tile_cancellable(width, height, || {
            checks += 1;
            checks >= 6
        }),
        None
    );
    assert!(!plane.is_tiled());
    assert_eq!(plane.as_slice(), values.as_slice());
    assert_eq!(plane.ident(), ident);
    assert_eq!(plane.stamp(), stamp);
    assert_eq!(plane.tile_cancellable(width, height, || false), Some(true));
    assert_eq!(plane.as_slice(), values.as_slice());
    assert_eq!(plane.ident(), ident);
    assert_eq!(plane.stamp(), stamp);
}

#[test]
fn cancellable_sharing_check_stops_between_tile_groups() {
    let plane = Plane::filled(crate::TILE * 300, 1, 1, 7u8);
    let same = plane.clone();
    assert_eq!(plane.shares_cancellable(&same, || false), Some(true));
    let mut checks = 0;
    assert_eq!(
        plane.shares_cancellable(&same, || {
            checks += 1;
            checks >= 3
        }),
        None
    );
    assert!(checks >= 3);
}

#[test]
fn cancellable_allocation_scan_stops_on_empty_tiles() {
    let plane = Plane::filled(crate::TILE * 300, 1, 1, 7u8);
    assert_eq!(
        plane.allocations_cancellable(|| false),
        Some(plane.allocations())
    );
    let mut checks = 0;
    assert_eq!(
        plane.allocations_cancellable(|| {
            checks += 1;
            checks >= 3
        }),
        None
    );
}

#[test]
fn cancellable_uniform_grid_stops_during_metadata_initialization() {
    let mut checks = 0;
    let result = Plane::<u8>::filled_cancellable(crate::TILE * 3000, 1, 1, 7, || {
        checks += 1;
        checks >= 3
    });
    assert!(result.is_none());
    assert_eq!(checks, 3);
    let completed = Plane::<u8>::filled_cancellable(crate::TILE * 3, 1, 1, 7, || false).unwrap();
    assert_eq!(completed.geometry(), Some((crate::TILE * 3, 1, 1)));
    assert!(completed.as_slice().iter().all(|&value| value == 7));
}

#[test]
fn cancellable_tile_metadata_clone_preserves_identity_and_stops() {
    let mut plane = Plane::filled(crate::TILE * 600, 1, 1, 7u8);
    plane.set_stamp(crate::fresh_stamp());
    let ident = plane.ident();
    let mut checks = 0;
    assert!(plane
        .clone_cancellable(|| {
            checks += 1;
            checks >= 3
        })
        .is_none());
    let clone = plane.clone_cancellable(|| false).unwrap();
    assert_eq!(clone.stamp(), plane.stamp());
    assert_eq!(clone.ident(), ident);
    assert!(clone.shares(&plane));
}
