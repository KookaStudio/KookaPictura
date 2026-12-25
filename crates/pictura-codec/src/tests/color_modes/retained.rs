use super::*;

fn converted(mode: u16) -> Document {
    let source = [37, 91, 177, 80];
    let channels = if mode == 4 { 4 } else { 3 };
    let planes: Vec<_> = source[..channels].chunks(1).collect();
    let layer: Vec<_> = planes
        .iter()
        .enumerate()
        .map(|(i, &p)| (i as i16, p))
        .collect();
    read_psd(&layered_psd(mode, channels as u16, &planes, &layer)).unwrap()
}

#[test]
fn equal_pixels_keep_source_encoding() {
    for mode in [4, 9] {
        let mut doc = converted(mode);
        doc.composite
            .replace_data(doc.composite.data.to_vec().into())
            .unwrap();
        for channel in doc.layers[0].channels_mut() {
            channel.data = channel.data.to_vec().into();
        }
        for bytes in [write_psd(&doc).unwrap(), write_psb(&doc).unwrap()] {
            let back = read_psd(&bytes).unwrap();
            assert_eq!(back.source.planes(), doc.source.planes());
            assert_eq!(
                back.layers[0].source_channels,
                doc.layers[0].source_channels
            );
        }
    }
}

#[test]
fn stale_cmyk_evidence_cannot_select_planes() {
    assert!(
        !std::mem::needs_drop::<CmykMatch>(),
        "cache must not own planes"
    );
    for profile_change in [false, true] {
        let mut doc = converted(4);
        let original = doc.layers[0].source_channels.as_ref().unwrap();
        assert!(original.cmyk_match.is_some());
        let mut forged = original.clone();
        forged.remember_cmyk([&vec![255].into(); 3]);
        assert!(forged.cmyk_match.is_none());
        assert_eq!(&forged, original, "cache metadata is outside equality");
        if profile_change {
            crate::icc::set_icc_resource(&mut doc, Some(pictura_color::Profile::coated_cmyk_icc()));
        } else {
            doc.layers[0].source_channels.as_mut().unwrap().planes[3].1 =
                Samples::U8(vec![0].into());
        }
        let cached = write_psd(&doc).unwrap();
        let store = doc.layers[0].source_channels.as_mut().unwrap();
        let back = read_psd(&cached).unwrap();
        assert_ne!(
            back.layers[0].source_channels.as_ref().unwrap().planes,
            store.planes
        );
        *store = SourceChannels::new(store.depth, store.rect, store.planes.clone());
        assert_eq!(cached, write_psd(&doc).unwrap());
    }
}

#[test]
fn native_reuse_checks_geometry_and_pixels() {
    for (depth, native) in [(16, vec![128, 9]), (32, 0.501f32.to_be_bytes().to_vec())] {
        let planes = [native.as_slice(); 3];
        let layer = [0, 1, 2].map(|id| (id, native.as_slice()));
        let mut doc = read_psd(&layered_psd_depth(depth, 3, 3, &planes, &layer)).unwrap();
        let mut sibling = doc.layers[0].clone();
        sibling.background = false;
        doc.layers.push(sibling).unwrap();
        for moved in [false, true] {
            let mut edited = doc.clone();
            if moved {
                edited.layers[0].rect.left += 1;
                edited.layers[0].rect.right += 1;
            } else {
                edited.layers[0].channels_mut()[0].data = vec![17].into();
            }
            let back = read_psd(&write_psd(&edited).unwrap()).unwrap();
            let changed = back.layers[0].source_channels.as_ref().unwrap();
            assert_eq!(changed.planes.len(), 3);
            for (id, samples) in &changed.planes {
                if moved || *id == 0 {
                    let current = &edited.layers[0].channels()[*id as usize].data;
                    assert_eq!(*samples, Samples::widen_from_u8(current, changed.depth));
                } else {
                    assert_eq!(samples.to_bytes(), native);
                }
            }
            assert_eq!(
                back.layers[1].source_channels,
                doc.layers[1].source_channels
            );
        }
    }
}

#[test]
fn mode_eligibility_tracks_pixel_edits() {
    let palette = indexed::indexed_palette();
    for bytes in [
        grouped_psd_with_data(2, 1, &palette, &[&[2]], &[(0, &[5])]),
        flat_psd(1, 0, 1, 9, 1, &[&[0xaa, 0x80]]),
        flat_psd(8, 8, 1, 1, 1, &[&[17]]),
        flat_psd(8, 7, 1, 1, 1, &[&[35]]),
        flat_psd(8, 7, 3, 1, 1, &[&[7], &[30], &[91]]),
    ] {
        let mut doc = read_psd(&bytes).unwrap();
        let first = write_psd(&doc).unwrap();
        assert_eq!(first[24..26], bytes[24..26]);
        let back = read_psd(&first).unwrap();
        assert_eq!(back.source.planes(), doc.source.planes());
        if doc.layers.is_empty() {
            doc.composite.edit_data_slice(|data| data[0] ^= 1);
        } else {
            let child = &mut doc.layers[0].children_mut().unwrap()[0];
            assert_eq!(
                back.layers[0].children()[0].source_channels,
                child.source_channels
            );
            child.channels_mut()[0].data = vec![111].into();
        }
        let second = write_psd(&doc).unwrap();
        assert_eq!(second[24..26], [0, 3]);
        let back = read_psd(&second).unwrap();
        assert_eq!(back.composite.data, doc.composite.data);
        if !doc.layers.is_empty() {
            assert_eq!(
                back.layers[0].children()[0].channels(),
                doc.layers[0].children()[0].channels()
            );
        }
    }
}
