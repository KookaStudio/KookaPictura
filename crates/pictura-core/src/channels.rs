//! Document-level channel budget.
//!
//! A document holds at most [`MAX_CHANNELS`] channels in total, counting its
//! colour channels and its saved-selection/alpha channels. The PSD codec uses
//! the same constant when it writes or reads the header channel count.

use crate::{BitDepth, ColorMode, Document, Samples, SourcePlanes};

/// The most channels a document may hold, colour and extra channels together.
pub const MAX_CHANNELS: u16 = 56;

impl Document {
    /// Whether one more document-level extra channel fits the 56-channel budget.
    ///
    /// The colour count comes from the opened mode (`source_mode` when the file
    /// was converted for editing), because that is what a save emits: a CMYK
    /// source writes four colour channels even though the working composite is
    /// RGB. Channel-owned Multichannel counts its document channels alone.
    /// Legacy Multichannel uses the post-normalization composite count.
    /// An RGBA composite's display alpha is dropped by `save_view` once a
    /// document extra exists, so it counts as three colour channels. A converted
    /// Indexed/Bitmap/Duotone document may save back at the working RGB count;
    /// taking the larger of the two is conservative.
    pub fn can_add_channel(&self) -> bool {
        if self.source.multichannel_plates() {
            return self.channels.len() < MAX_CHANNELS as usize;
        }
        let opened = self.source.mode().unwrap_or(self.mode);
        let colour = if opened == ColorMode::Multichannel {
            let channels = self.composite.channels as usize;
            if channels == 0 {
                return false;
            }
            channels
        } else if self.mode == ColorMode::Rgb
            && self.source.mode().is_none()
            && self.composite.channels == 4
        {
            3
        } else {
            (opened.color_channels() as usize).max(self.composite.channels as usize)
        };
        colour + self.channels.len() < MAX_CHANNELS as usize
    }

    /// The sample depth of document extra channels: 16 or 32 when the document
    /// retains a native high-depth store, else 8. `Selection` and the working
    /// `Channel` plane stay 8-bit regardless.
    pub fn channel_native_depth(&self) -> BitDepth {
        match self.document_bit_depth() {
            BitDepth::Sixteen | BitDepth::ThirtyTwo => self.document_bit_depth(),
            _ => BitDepth::Eight,
        }
    }

    /// The number of colour planes that precede the document extra channels in
    /// the retained native plane store. A signed merged alpha is the first
    /// extra header channel and stays in the retained composite store.
    fn channel_colour_planes(&self) -> usize {
        if self.source.multichannel_plates() {
            0
        } else {
            self.source.mode().unwrap_or(self.mode).color_channels() as usize
                + usize::from(self.composite.signed_merged_alpha())
        }
    }

    fn channel_plane_len(&self) -> Option<usize> {
        (self.width as usize).checked_mul(self.height as usize)
    }

    /// Native samples of document extra channel `index` on a 16/32-bit
    /// document, or `None` for an 8-bit channel or when the retained store does
    /// not cover it.
    pub fn extra_channel_samples(&self, index: usize) -> Option<Samples> {
        if index >= self.channels.len() {
            return None;
        }
        let depth = self.channel_native_depth();
        if !matches!(depth, BitDepth::Sixteen | BitDepth::ThirtyTwo) {
            return None;
        }
        let plane = self.channel_plane_len()?;
        let store = self.source.planes().as_ref()?;
        if store.depth != depth || store.width != self.width || store.height != self.height {
            return None;
        }
        let start = (self.channel_colour_planes() + index).checked_mul(plane)?;
        let end = start.checked_add(plane)?;
        let samples = store.samples.slice(start..end)?;
        (samples.len() == plane).then_some(samples)
    }

    /// Make the retained native store hold exactly the colour planes followed
    /// by one plane per document extra channel at `depth`.
    fn ensure_channel_store(&mut self, depth: BitDepth, plane: usize) -> bool {
        let Some(total) = self
            .channel_colour_planes()
            .checked_add(self.channels.len())
            .and_then(|n| n.checked_mul(plane))
        else {
            return false;
        };
        let mut store = match self.source.planes().clone() {
            Some(store) => {
                if store.depth != depth || store.width != self.width || store.height != self.height
                {
                    return false;
                }
                store
            }
            None => SourcePlanes {
                depth,
                width: self.width,
                height: self.height,
                samples: Samples::zeros(depth, total),
            },
        };
        if store.samples.len() < total {
            store.samples.resize(total);
        }
        self.source.replace_planes(Some(store)).is_ok()
    }

    /// Write native samples for document extra channel `index` at the
    /// document's high depth and synchronise its working 8-bit plane to the
    /// narrowed samples. Returns false for an 8-bit document, a bad index, a
    /// wrong sample shape, or a retained store that no longer matches the
    /// document geometry/depth.
    pub fn set_extra_channel_samples(&mut self, index: usize, samples: Samples) -> bool {
        if index >= self.channels.len() {
            return false;
        }
        let depth = self.channel_native_depth();
        if !matches!(depth, BitDepth::Sixteen | BitDepth::ThirtyTwo) {
            return false;
        }
        let Some(plane) = self.channel_plane_len() else {
            return false;
        };
        if samples.depth() != depth || samples.len() != plane {
            return false;
        }
        if !self.ensure_channel_store(depth, plane) {
            return false;
        }
        let Some(start) = (self.channel_colour_planes() + index).checked_mul(plane) else {
            return false;
        };
        let Some(mut store) = self.source.planes().clone() else {
            return false;
        };
        if !store.samples.replace_range(start..start + plane, &samples) {
            return false;
        }
        if self.source.replace_planes(Some(store)).is_err() {
            return false;
        }
        self.channels[index].data = samples.narrow_to_u8().into();
        true
    }

    /// Remove document extra channel `index`'s plane from the retained native
    /// store before the channel itself is removed, keeping later channels
    /// aligned. A document with no matching retained store is left untouched.
    pub fn remove_extra_channel_samples(&mut self, index: usize) -> bool {
        if index >= self.channels.len() {
            return false;
        }
        let depth = self.channel_native_depth();
        let Some(plane) = self.channel_plane_len() else {
            return true;
        };
        let Some(mut store) = self.source.planes().clone() else {
            return true;
        };
        if store.depth != depth || store.width != self.width || store.height != self.height {
            return true;
        }
        let offset = self.channel_colour_planes();
        let Some(total) = offset
            .checked_add(self.channels.len())
            .and_then(|n| n.checked_mul(plane))
        else {
            return false;
        };
        let Some(start) = (offset + index).checked_mul(plane) else {
            return false;
        };
        let Some(end) = start.checked_add(plane) else {
            return false;
        };
        if store.samples.len() < total {
            store.samples.resize(total);
        }
        if end > store.samples.len() || !store.samples.remove_range(start..end) {
            return false;
        }
        self.source.replace_planes(Some(store)).is_ok()
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::{BitDepth, Channel};

    fn document(mode: ColorMode) -> Document {
        Document::new(2, 2, mode, BitDepth::Eight)
    }

    fn add(doc: &mut Document, count: usize) {
        for i in 0..count {
            doc.channels.push(Channel {
                id: i as i16,
                data: vec![0u8; 4].into(),
            });
        }
    }

    #[test]
    fn channel_budget_counts_colour_and_extra_channels() {
        let mut doc = document(ColorMode::Rgb);
        add(&mut doc, 52);
        assert!(doc.can_add_channel(), "3 colour + 52 extras = 55");
        add(&mut doc, 1);
        assert!(!doc.can_add_channel(), "3 colour + 53 extras = 56");
    }

    #[test]
    fn channel_budget_refuses_at_56() {
        let mut doc = document(ColorMode::Rgb);
        add(&mut doc, 53);
        assert_eq!(doc.composite.channels as usize + doc.channels.len(), 56);
        assert!(!doc.can_add_channel());
        let before = doc.channels.len();
        assert_eq!(before, 53);
    }

    #[test]
    fn channel_budget_multichannel_uses_composite() {
        let mut doc = document(ColorMode::Multichannel);
        doc.composite
            .replace(crate::PixelBuffer::new(doc.width, doc.height, 3))
            .expect("three color planes");
        add(&mut doc, 52);
        assert!(doc.can_add_channel(), "3 header channels + 52 extras = 55");
        add(&mut doc, 1);
        assert!(!doc.can_add_channel(), "3 header channels + 53 extras = 56");
    }

    #[test]
    fn channel_budget_counts_the_trimmed_rgba_alpha() {
        let mut doc = Document::from_rgba("rgba", 2, 2, &[0u8; 16]);
        add(&mut doc, 52);
        assert!(
            doc.can_add_channel(),
            "3 colour + 52 extras = 55 after save_view trims the display alpha"
        );
        add(&mut doc, 1);
        assert!(!doc.can_add_channel(), "3 colour + 53 extras = 56");
    }

    #[test]
    fn channel_budget_rejects_a_constructed_multichannel() {
        let doc = document(ColorMode::Multichannel);
        assert_eq!(doc.composite.channels, 0);
        assert!(!doc.can_add_channel());
    }

    #[test]
    fn channel_budget_uses_the_source_mode() {
        let mut doc = document(ColorMode::Rgb);
        doc.source
            .set_encoding(Some(ColorMode::Cmyk), None)
            .expect("valid source encoding");
        add(&mut doc, 51);
        assert!(
            doc.can_add_channel(),
            "4 CMYK source channels + 51 extras = 55"
        );
        add(&mut doc, 1);
        assert!(
            !doc.can_add_channel(),
            "4 CMYK source channels + 52 extras = 56; three working RGB planes must not allow 53"
        );
    }

    fn high_depth_doc(depth: BitDepth, samples: Samples) -> Document {
        let mut doc = document(ColorMode::Rgb);
        doc.source
            .set_native(
                Some(depth),
                Some(SourcePlanes {
                    depth,
                    width: 2,
                    height: 2,
                    samples,
                }),
            )
            .expect("valid source planes");
        doc
    }

    #[test]
    fn eight_bit_channel_has_no_native_store() {
        let mut doc = document(ColorMode::Rgb);
        doc.channels.push(Channel {
            id: 0,
            data: vec![17, 34, 51, 68].into(),
        });
        assert_eq!(doc.channel_native_depth(), BitDepth::Eight);
        assert!(doc.extra_channel_samples(0).is_none());
        assert!(!doc.set_extra_channel_samples(0, Samples::zeros(BitDepth::Sixteen, 4)));
    }

    #[test]
    fn signed_merged_alpha_stays_before_extra_channels() {
        let mut doc = Document::new(2, 1, ColorMode::Rgb, BitDepth::Eight);
        doc.composite
            .replace(crate::PixelBuffer {
                width: 2,
                height: 1,
                channels: 4,
                data: vec![0u8; 8].into(),
            })
            .expect("valid RGBA composite");
        doc.composite.set_signed_merged_alpha(true);
        let mut planes = vec![0u16; 8];
        planes[6] = 0x1111;
        planes[7] = 0x2222;
        planes.push(0xaaaa);
        planes.push(0xbbbb);
        doc.source
            .set_native(
                Some(BitDepth::Sixteen),
                Some(SourcePlanes {
                    depth: BitDepth::Sixteen,
                    width: 2,
                    height: 1,
                    samples: Samples::U16(planes.into()),
                }),
            )
            .expect("valid source planes");
        doc.channels.push(Channel {
            id: 0,
            data: vec![0; 2].into(),
        });
        assert_eq!(
            doc.extra_channel_samples(0),
            Some(Samples::U16(vec![0xaaaa, 0xbbbb].into()))
        );
        assert!(doc.remove_extra_channel_samples(0));
        doc.channels.remove(0);
        let store = doc.source.planes().as_ref().expect("store");
        assert_eq!(store.samples.len(), 8, "the merged-alpha plane stays");
    }

    #[test]
    fn high_depth_channel_store_round_trips() {
        for depth in [BitDepth::Sixteen, BitDepth::ThirtyTwo] {
            let color = match depth {
                BitDepth::Sixteen => {
                    Samples::U16(vec![1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12].into())
                }
                _ => Samples::F32((0..12).map(|i| i as f32 / 16.0).collect()),
            };
            let mut doc = high_depth_doc(depth, color);
            doc.channels.push(Channel {
                id: 0,
                data: vec![0; 4].into(),
            });
            let native = match depth {
                BitDepth::Sixteen => Samples::U16(vec![0x8001, 0x7fff, 0x1234, 0xabcd].into()),
                _ => Samples::F32(vec![0.1, 0.5, 0.9, 0.25].into()),
            };
            assert!(doc.set_extra_channel_samples(0, native.clone()));
            assert_eq!(doc.extra_channel_samples(0), Some(native.clone()));
            assert_eq!(doc.channels[0].data.to_vec(), native.narrow_to_u8());
            assert_eq!(doc.channel_native_depth(), depth);

            // Appending a second channel keeps the first plane and pads the new one.
            doc.channels.push(Channel {
                id: 1,
                data: vec![0; 4].into(),
            });
            let second = match depth {
                BitDepth::Sixteen => Samples::U16(vec![9, 8, 7, 6].into()),
                _ => Samples::F32(vec![0.05, 0.15, 0.25, 0.35].into()),
            };
            assert!(doc.set_extra_channel_samples(1, second.clone()));
            assert_eq!(doc.extra_channel_samples(0), Some(native.clone()));
            assert_eq!(doc.extra_channel_samples(1), Some(second.clone()));

            // Removing the first channel keeps the second channel's plane aligned.
            assert!(doc.remove_extra_channel_samples(0));
            doc.channels.remove(0);
            assert_eq!(doc.extra_channel_samples(0), Some(second));
            assert_eq!(
                doc.channels[0].data.to_vec(),
                doc.extra_channel_samples(0)
                    .expect("second channel native")
                    .narrow_to_u8()
            );
        }
    }
}
