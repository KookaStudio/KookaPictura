use super::*;

#[derive(Clone, Copy)]
enum Previews {
    None,
    All,
    WithoutJpeg,
    MultipleJpegs,
}

fn fixture(order: Order, big: bool, previews: Previews, bad_pointer: bool) -> Vec<u8> {
    let header = if big { 16 } else { 8 };
    let mut tail = Tail {
        base: header,
        big,
        order,
        data: Vec::new(),
    };
    let samples: Vec<_> = (0..64)
        .flat_map(|i| tail.number(6000 + i * 500, 2).unwrap())
        .collect();
    let strip = tail.append(&samples).unwrap();
    let mut root = BTreeMap::new();
    for (tag, value, size) in [
        (IMAGE_WIDTH, 8, 4),
        (IMAGE_LENGTH, 8, 4),
        (BITS_PER_SAMPLE, 16, 2),
        (COMPRESSION, 1, 2),
        (PHOTOMETRIC, 32803, 2),
        (ROWS_PER_STRIP, 8, 4),
        (STRIP_OFFSETS, strip, if big { 8 } else { 4 }),
        (STRIP_BYTE_COUNTS, samples.len() as u64, 4),
        (SAMPLES_PER_PIXEL, 1, 2),
    ] {
        root.insert(tag, tail.scalar(tag, value, size).unwrap());
    }
    let pattern_dim = tail.number(2, 2).unwrap().repeat(2);
    for (tag, kind, count, data) in [
        (33421, 3, 2, pattern_dim.as_slice()),
        (33422, 1, 4, &[0, 1, 1, 2]),
        (DNG_VERSION, 1, 4, &[1, 4, 0, 0]),
        (XMP, 1, 12, b"original xml"),
        (65000, 99, 1, &[13, 20, 33, 42]),
        (65001, 7, 10, b"private-01"),
    ] {
        root.insert(tag, tail.entry(tag, kind, count, data).unwrap());
    }
    let mut subs = Vec::new();
    let mut next = 0;
    if !matches!(previews, Previews::None) {
        let old = DngRgb8 {
            width: 8,
            height: 8,
            rgb: &[20; 8 * 8 * 3],
        };
        let mut thumb = BTreeMap::new();
        preview_entries(&mut tail, &mut thumb, &old, 4, 1, true, true).unwrap();
        thumb.insert(65002, tail.entry(65002, 7, 8, b"keepthis").unwrap());
        subs.push(tail.ifd(thumb, 0).unwrap());
        let mut jpeg = BTreeMap::new();
        preview_entries(&mut tail, &mut jpeg, &old, 8, 1, false, true).unwrap();
        if matches!(previews, Previews::MultipleJpegs) {
            let mut small_jpeg = BTreeMap::new();
            preview_entries(&mut tail, &mut small_jpeg, &old, 5, 1, false, true).unwrap();
            subs.push(tail.ifd(small_jpeg, 0).unwrap());
        }
        let mut auxiliary = BTreeMap::new();
        let (edge, uncompressed) = match previews {
            Previews::WithoutJpeg => (6, true),
            _ => (3, false),
        };
        preview_entries(&mut tail, &mut auxiliary, &old, edge, 1, uncompressed, true).unwrap();
        if !uncompressed {
            auxiliary.insert(
                NEW_SUBFILE_TYPE,
                tail.scalar(NEW_SUBFILE_TYPE, 0x10001, 4).unwrap(),
            );
        }
        auxiliary.insert(65003, tail.entry(65003, 1, 4, b"aux!").unwrap());
        let auxiliary = tail.ifd(auxiliary, 0).unwrap();
        next = if uncompressed {
            auxiliary
        } else {
            tail.ifd(jpeg, auxiliary).unwrap()
        };
    }
    if bad_pointer {
        subs.push(900_000);
    }
    if !subs.is_empty() {
        root.insert(SUB_IFDS, tail.subs(&subs).unwrap());
    }
    let first = tail.ifd(root, next).unwrap();
    let mut bytes = match order {
        Order::Little => b"II".to_vec(),
        Order::Big => b"MM".to_vec(),
    };
    bytes.extend(tail.number(if big { 43 } else { 42 }, 2).unwrap());
    if big {
        bytes.extend(tail.number(8, 2).unwrap());
        bytes.extend([0, 0]);
    }
    bytes.extend(tail.number(first, tail.offset_size()).unwrap());
    bytes.extend(tail.data);
    bytes
}

fn assert_original_bytes_retained(before: &[u8], after: &[u8], big: bool) {
    let (a, b) = if big { (8, 16) } else { (4, 8) };
    assert_eq!(before[..a], after[..a]);
    assert_eq!(before[b..], after[b..before.len()]);
}

fn strips<'a>(tiff: &Tiff<'a>, ifd: &Ifd) -> &'a [u8] {
    let at = tiff.uint(ifd.get(STRIP_OFFSETS).unwrap()).unwrap() as usize;
    let len = tiff.uint(ifd.get(STRIP_BYTE_COUNTS).unwrap()).unwrap() as usize;
    &tiff.bytes()[at..at + len]
}

fn attached_previews(bytes: &[u8]) -> (Vec<u8>, Vec<u8>) {
    let (tiff, first) = Tiff::parse(bytes).unwrap();
    let graph = read_graph(&tiff, first).unwrap();
    let primary = thumbnail_directory(&graph, first).unwrap();
    let preview = preview_directory(&graph).unwrap();
    (
        strips(&tiff, &graph[&primary].ifd).to_vec(),
        strips(&tiff, &graph[&preview].ifd).to_vec(),
    )
}

#[test]
fn rewrite_packet_preserves_raw_previews_and_unknown_tags() {
    let before = fixture(Order::Little, false, Previews::All, false);
    let packet = b"new XMP data in the TIFF";
    let after = rewrite_dng(before.clone(), Some(packet), None).unwrap();
    assert_original_bytes_retained(&before, &after, false);
    assert_eq!(crate::raw_xmp(&after).as_deref(), Some(packet.as_slice()));
    assert_eq!(attached_previews(&before), attached_previews(&after));
    assert_eq!(
        rewrite_dng(after.clone(), Some(packet), None).unwrap(),
        after
    );
    let budget = crate::ImageBudget::default();
    assert_eq!(
        crate::read_dng(&before, &budget).unwrap().samples,
        crate::read_dng(&after, &budget).unwrap().samples
    );
    let (from, old) = Tiff::parse(&before).unwrap();
    let (to, new) = Tiff::parse(&after).unwrap();
    let raw = |tiff: &Tiff, at| {
        tiff.raw_ifd_entries(at)
            .unwrap()
            .as_chunks::<12>()
            .0
            .iter()
            .find(|bytes| bytes[..2] == 65000u16.to_le_bytes())
            .unwrap()
            .to_vec()
    };
    assert_eq!(raw(&from, old), raw(&to, new));
    let ifd = to.ifd(new).unwrap();
    assert_eq!(to.raw(ifd.get(65001).unwrap()), b"private-01");
}

#[test]
fn rewrite_updates_and_adds_previews() {
    for previews in [false, true] {
        let kind = if previews {
            Previews::All
        } else {
            Previews::None
        };
        let before = fixture(Order::Little, false, kind, false);
        let look = DngRgb8 {
            width: 8,
            height: 8,
            rgb: &[100; 8 * 8 * 3],
        };
        let after = rewrite_dng(before.clone(), None, Some(&look)).unwrap();
        assert_original_bytes_retained(&before, &after, false);
        assert_eq!(crate::raw_xmp(&before), crate::raw_xmp(&after));
        let (thumb, jpeg) = attached_previews(&after);
        assert!(thumb.iter().all(|&sample| sample == 100));
        let decoded = image::load_from_memory(&jpeg).unwrap().to_rgb8();
        assert_eq!(decoded.dimensions(), (8, 8));
        assert!(decoded
            .as_raw()
            .iter()
            .all(|&sample| sample.abs_diff(100) < 3));
        if previews {
            let (tiff, first) = Tiff::parse(&after).unwrap();
            let graph = read_graph(&tiff, first).unwrap();
            let thumb = &graph[&thumbnail_directory(&graph, first).unwrap()].ifd;
            assert_eq!(tiff.raw(thumb.get(65002).unwrap()), b"keepthis");
            assert_ne!(attached_previews(&before).1, jpeg);
            let (old_tiff, old_first) = Tiff::parse(&before).unwrap();
            let old_graph = read_graph(&old_tiff, old_first).unwrap();
            let old_preview = preview_directory(&old_graph).unwrap();
            let auxiliary_at = old_graph[&old_preview].ifd.next;
            let new_preview = preview_directory(&graph).unwrap();
            assert_eq!(graph[&new_preview].ifd.next, auxiliary_at);
            let auxiliary = &graph[&auxiliary_at].ifd;
            assert_eq!(tiff.raw(auxiliary.get(65003).unwrap()), b"aux!");
            assert_eq!(
                strips(&tiff, auxiliary),
                strips(&old_tiff, &old_graph[&auxiliary_at].ifd)
            );
        }
    }
}

#[test]
fn rewrite_refreshes_every_primary_jpeg() {
    let before = fixture(Order::Little, false, Previews::MultipleJpegs, false);
    let look = DngRgb8 {
        width: 8,
        height: 8,
        rgb: &[95; 8 * 8 * 3],
    };
    let after = rewrite_dng(before.clone(), None, Some(&look)).unwrap();
    let (old_tiff, old_first) = Tiff::parse(&before).unwrap();
    let old_preview = old_tiff.ifd(old_first).unwrap().next;
    let alternate = old_tiff.ifd(old_preview).unwrap().next;
    let (tiff, first) = Tiff::parse(&after).unwrap();
    let graph = read_graph(&tiff, first).unwrap();
    assert_eq!(
        strips(&tiff, &graph[&alternate].ifd),
        strips(&old_tiff, &old_tiff.ifd(alternate).unwrap())
    );
    let mut sizes = Vec::new();
    for dir in graph.values().filter(|dir| dir.jpeg && dir.image.is_some()) {
        let decoded = image::load_from_memory(strips(&tiff, &dir.ifd))
            .unwrap()
            .to_rgb8();
        sizes.push(decoded.width());
        assert!(decoded
            .as_raw()
            .iter()
            .all(|&sample| sample.abs_diff(95) < 3));
    }
    sizes.sort_unstable();
    assert_eq!(sizes, [5, 8]);
}

#[test]
fn rewrite_preserves_tiff_layouts() {
    for (order, big) in [
        (Order::Big, false),
        (Order::Big, true),
        (Order::Little, true),
    ] {
        let before = fixture(order, big, Previews::All, false);
        let look = DngRgb8 {
            width: 8,
            height: 8,
            rgb: &[90; 8 * 8 * 3],
        };
        let after = rewrite_dng(before.clone(), Some(b"new XMP"), Some(&look)).unwrap();
        assert_original_bytes_retained(&before, &after, big);
        let (tiff, first) = Tiff::parse(&after).unwrap();
        assert_eq!(tiff.order, order);
        assert_eq!(tiff.is_big(), big);
        assert_eq!(
            tiff.raw(tiff.ifd(first).unwrap().get(65001).unwrap()),
            b"private-01"
        );
        assert_eq!(
            crate::raw_xmp(&after).as_deref(),
            Some(b"new XMP".as_slice())
        );
        assert!(attached_previews(&after)
            .0
            .iter()
            .all(|&sample| sample == 90));
    }
}

#[test]
fn rewrite_rejects_bad_image_directory() {
    let bytes = fixture(Order::Little, false, Previews::None, true);
    assert!(rewrite_dng(bytes, Some(b"packet"), None).is_err());
}

#[test]
fn a_missing_jpeg_is_added_without_replacing_uncompressed_auxiliary() {
    let before = fixture(Order::Little, false, Previews::WithoutJpeg, false);
    let (old_tiff, old_first) = Tiff::parse(&before).unwrap();
    let old_graph = read_graph(&old_tiff, old_first).unwrap();
    let auxiliary_at = old_graph[&old_first].ifd.next;
    assert!(preview_directory(&old_graph).is_none());

    let look = DngRgb8 {
        width: 8,
        height: 8,
        rgb: &[90; 8 * 8 * 3],
    };
    let after = rewrite_dng(before.clone(), None, Some(&look)).unwrap();
    let (tiff, first) = Tiff::parse(&after).unwrap();
    let graph = read_graph(&tiff, first).unwrap();
    assert_eq!(graph[&first].ifd.next, auxiliary_at);
    assert_eq!(
        strips(&tiff, &graph[&auxiliary_at].ifd),
        strips(&old_tiff, &old_graph[&auxiliary_at].ifd)
    );
    assert!(preview_directory(&graph).is_some());
}
