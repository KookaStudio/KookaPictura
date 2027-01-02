use pictura_codec::ImageBudget;
use pictura_core::memory::{governor, Governor, Reservation};
use pictura_core::{Document, PixelBuffer, Plane, SmartObject, SmartObjectKind};

const MAX_DECODE_BYTES: usize = 16 * 1024 * 1024;

/// An admitted decode of an embedded source the render cache does not hold.
pub struct ColdSmartSource {
    payload: Plane<u8>,
    payload_id: u64,
    host: Option<u64>,
    part: u64,
}

/// The decoded source in its host document's colours, charged to the governor
/// until dropped.
pub struct PreparedSmartSource<'governor> {
    payload_id: u64,
    host: Option<u64>,
    pixels: PixelBuffer,
    _resident: Reservation<'governor>,
}

impl ColdSmartSource {
    pub(super) fn new(object: &SmartObject, host: &Document, bytes: usize) -> Option<Self> {
        let part = (bytes.min(MAX_DECODE_BYTES) / 8) as u64;
        if object.kind != SmartObjectKind::Embedded
            || object.stack_mode.is_some()
            || object.nesting >= crate::layer_source::MAX_EMBED_NESTING
        {
            return None;
        }
        let payload = object.payload_plane()?;
        if payload.len() < 4 || payload.len() as u64 > part {
            return None;
        }
        let mut signature = [0; 4];
        payload.read_into(0, &mut signature);
        if &signature != b"8BPS" {
            return None;
        }
        let payload_id = payload.ident();
        Some(Self {
            payload: payload.clone(),
            payload_id,
            host: crate::layer_source::key::host_key(host),
            part,
        })
    }

    /// Decode for `host`, the document the job was admitted for. Stops at the
    /// codec's checkpoints when the current job is cancelled.
    pub fn decode(self, host: &Document) -> Option<PreparedSmartSource<'static>> {
        self.decode_with(host, governor())
    }

    fn decode_with<'g>(
        self,
        host: &Document,
        governor: &'g Governor,
    ) -> Option<PreparedSmartSource<'g>> {
        // The codec charges its ordinary and tiled allocations separately.
        // Leave headroom for input copies, normalization and the merged plane.
        let _working = governor.reserve_if_room(self.part * 7)?;
        let budget = ImageBudget {
            max_alloc_bytes: self.part,
            max_document_bytes: self.part,
            max_tiled_bytes: self.part,
            ..ImageBudget::default()
        };
        let merged = {
            let doc = crate::layer_source::read_embedded_psd(&self.payload, Some(host), budget)?;
            let pixels = crate::layer_source::stored_merged_source(&doc)?;
            if pixels.data.len() as u64 > self.part {
                return None;
            }
            crate::layer_source::in_host_mode(host, doc, pixels)
        };
        let bytes = merged.data.len() as u64;
        if bytes > self.part {
            return None;
        }
        let resident = governor.reserve_if_room(bytes)?;
        Some(PreparedSmartSource {
            payload_id: self.payload_id,
            host: self.host,
            pixels: merged,
            _resident: resident,
        })
    }
}

impl PreparedSmartSource<'_> {
    pub(super) fn for_object(
        &self,
        object: &SmartObject,
        host: &Document,
        room: usize,
    ) -> Option<&PixelBuffer> {
        (object.kind == SmartObjectKind::Embedded
            && object.stack_mode.is_none()
            && object.payload_identity()? == self.payload_id
            && crate::layer_source::key::host_key(host) == self.host
            && self.pixels.data.len() <= room)
            .then_some(&self.pixels)
    }
}

#[cfg(test)]
mod tests {
    use pictura_core::memory::{set_host_for_test, HostPaths, HostReading};
    use pictura_core::{BitDepth, ColorMode, StackMode};

    use super::*;
    use crate::FilterProxy;

    fn source(doc: &Document, psb: bool) -> SmartObject {
        let payload = if psb {
            pictura_codec::write_psb(doc).unwrap()
        } else {
            pictura_codec::write_psd(doc).unwrap()
        };
        let mut object = SmartObject::default();
        object.kind = SmartObjectKind::Embedded;
        object.set_payload(payload);
        object
    }

    #[test]
    fn cold_preview_decode_is_bounded_and_private() {
        let mut doc = Document::new(16, 16, ColorMode::Rgb, BitDepth::Eight);
        doc.composite.edit_data(|data| data[0] = 217).unwrap();
        for psb in [false, true] {
            let object = source(&doc, psb);
            let budget = MAX_DECODE_BYTES;
            let layer = pictura_codec::layer_from_parts(pictura_core::LayerParts {
                rect: pictura_core::PsdRect {
                    top: 0,
                    left: 0,
                    bottom: 16,
                    right: 16,
                },
                smart_object: Some(object),
                ..Default::default()
            });
            let mut host = Document::new(16, 16, ColorMode::Rgb, BitDepth::Eight);
            host.layers = pictura_core::LayerStack::from_layers(vec![layer]);
            assert!(FilterProxy::cold_smart_source(&host, "0", 10_000).is_none());
            let job = FilterProxy::cold_smart_source(&host, "0", budget).unwrap();
            assert_eq!(job.decode(&host).unwrap().pixels.data[0], 217);
            let object = host.layers[0].smart_object().unwrap();
            assert!(crate::layer_source::embedded_source_if_ready(object, &host).is_none());
        }

        let mut object = source(&doc, false);
        assert!(ColdSmartSource::new(&object, &doc, object.payload().unwrap().len()).is_none());
        object.stack_mode = Some(StackMode::Mean);
        assert!(ColdSmartSource::new(&object, &doc, MAX_DECODE_BYTES).is_none());
        object.stack_mode = None;
        object.set_payload(b"8BPS invalid".to_vec());
        assert!(ColdSmartSource::new(&object, &doc, MAX_DECODE_BYTES)
            .unwrap()
            .decode(&doc)
            .is_none());

        let mut hidden_merge = crate::tests::doc(
            16,
            16,
            vec![crate::tests::solid(
                "stored merge disabled",
                crate::tests::full(16, 16),
                (217, 8, 41),
                255,
                pictura_core::BlendMode::Normal,
                255,
            )],
        );
        hidden_merge.composite.set_merged_output(false);
        let object = source(&hidden_merge, false);
        assert!(ColdSmartSource::new(&object, &doc, MAX_DECODE_BYTES)
            .unwrap()
            .decode(&doc)
            .is_none());

        let compressed = source(
            &Document::new(256, 256, ColorMode::Rgb, BitDepth::Eight),
            false,
        );
        let encoded = compressed.payload().unwrap().len();
        assert!(encoded < 256 * 256 * 3);
        assert!(ColdSmartSource::new(&compressed, &doc, encoded * 8)
            .unwrap()
            .decode(&doc)
            .is_none());

        let mut oversized = SmartObject::default();
        oversized.kind = SmartObjectKind::Embedded;
        *oversized.payload_mut() = Some(Plane::filled(2048, 2048, 1, 0));
        let layer = pictura_codec::layer_from_parts(pictura_core::LayerParts {
            rect: crate::tests::full(16, 16),
            smart_object: Some(oversized),
            ..Default::default()
        });
        let host = crate::tests::doc(16, 16, vec![layer]);
        let payload = host.layers[0]
            .smart_object()
            .unwrap()
            .payload_plane()
            .unwrap();
        assert!(payload.is_tiled());
        assert!(!payload.is_mirrored());
        assert!(!FilterProxy::smart_stage_allowed(
            &host,
            "0",
            MAX_DECODE_BYTES
        ));
        assert!(!FilterProxy::smart_cached_allowed(
            &host,
            "0",
            crate::tests::full(16, 16),
            MAX_DECODE_BYTES,
        ));
        assert!(FilterProxy::cold_smart_source(&host, "0", MAX_DECODE_BYTES).is_none());
        assert!(
            !payload.is_mirrored(),
            "a refused tiled payload was materialized"
        );
    }

    #[test]
    fn cold_preview_maps_the_source_into_a_cmyk_host() {
        let red = Document::from_rgba("red", 2, 2, &[255, 0, 0, 255].repeat(4));
        let mut host = Document::from_rgba("host", 2, 2, &[255; 16]);
        let object = source(&red, false);
        let decode = |host: &Document| {
            ColdSmartSource::new(&object, host, MAX_DECODE_BYTES)
                .unwrap()
                .decode(host)
                .unwrap()
        };
        let in_rgb = decode(&host);
        crate::convert_mode_with_profiles(
            &mut host,
            ColorMode::Cmyk,
            Some(&pictura_codec::Profile::coated_cmyk()),
            None,
            pictura_codec::ConversionOptions {
                dither: false,
                ..Default::default()
            },
        )
        .unwrap();
        let in_cmyk = decode(&host);
        let warm = crate::layer_source::embedded_source(&object, &host).unwrap();
        assert_ne!(in_rgb.pixels.data[..12], in_cmyk.pixels.data[..12]);
        assert_eq!(in_cmyk.pixels.data, warm.data);
        assert!(
            in_rgb.for_object(&object, &host, usize::MAX).is_none(),
            "a source mapped for another colour mode was reused"
        );
    }

    // [pcg_native_preview]
    #[test]
    fn cold_preview_preserves_matching_cmyk() {
        let mut red = Document::from_rgba("red", 2, 2, &[255, 0, 0, 255].repeat(4));
        let conversion = pictura_codec::ConversionOptions {
            dither: false,
            ..Default::default()
        };
        crate::convert_mode_with_profiles(
            &mut red,
            ColorMode::Cmyk,
            Some(&pictura_codec::Profile::coated_cmyk()),
            None,
            conversion,
        )
        .unwrap();
        let object = source(&crate::save_view(&red), false);
        let options = pictura_codec::OpenOptions {
            conversion,
            ..Default::default()
        };
        let host =
            pictura_codec::read_psd_with_options(object.payload().unwrap(), &options).unwrap();
        let preview = ColdSmartSource::new(&object, &host, MAX_DECODE_BYTES)
            .unwrap()
            .decode(&host)
            .unwrap();
        let warm = crate::layer_source::embedded_source(&object, &host).unwrap();
        assert_eq!(preview.pixels.data[..12], host.composite.data[..12]);
        assert_eq!(preview.pixels.data, warm.data);
    }

    #[test]
    fn cold_preview_retains_governor_reservation() {
        struct Reset;
        impl Drop for Reset {
            fn drop(&mut self) {
                set_host_for_test(None);
            }
        }

        let allowance = 512 * 1024;
        let working = allowance / 8 * 7;
        let resident = 16 * 16 * 3;
        let doc = Document::new(16, 16, ColorMode::Rgb, BitDepth::Eight);
        let object = source(&doc, false);
        let governor = Governor::new(HostPaths::default());
        let _reset = Reset;
        set_host_for_test(Some(HostReading {
            available: Some((256 * 1024 * 1024 + working + resident) as u64),
            ..Default::default()
        }));
        let decode = || {
            ColdSmartSource::new(&object, &doc, allowance)
                .unwrap()
                .decode_with(&doc, &governor)
        };
        let first = decode().expect("room for one decode and its retained source");
        assert_eq!(governor.reserved(), resident as u64);
        assert!(decode().is_none());
        assert_eq!(governor.reserved(), resident as u64);
        drop(first);
        assert_eq!(governor.reserved(), 0);
        assert!(decode().is_some());
        assert_eq!(governor.reserved(), 0);
    }
}
