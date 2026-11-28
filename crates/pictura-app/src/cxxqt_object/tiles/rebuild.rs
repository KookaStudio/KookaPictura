use super::{display_region, into_rgba_frame, mask_region_plane};
use pictura_core::{Document, LayerMask, PixelBuffer, PsdRect};
use pictura_render::{CompositeSolid, DocumentComposite, TileKey, TilePyramid, TileSource};
use std::collections::HashSet;
use std::sync::Arc;

/// Build `keys` into `local`, finer levels first, folding coarser tiles from
/// the finer ones at hand; returns every tile built, the levels folded
/// through included.
pub(super) fn build_keys(
    doc: &Document,
    mask: Option<&LayerMask>,
    painting: bool,
    preview: Option<&pictura_codec::MergedPreview>,
    hdr: Option<pictura_codec::hdr_preview::PreviewOptions>,
    hdr_merged: bool,
    local: &mut TilePyramid,
    keys: &[TileKey],
) -> Vec<(TileKey, Arc<[u8]>)> {
    let mut built = Vec::new();
    let sources: HashSet<_> = keys.iter().map(|key| key.source).collect();
    for source in sources {
        let keys: Vec<TileKey> = keys
            .iter()
            .copied()
            .filter(|k| k.source == source)
            .collect();
        if let TileSource::Hdr(offset) = source {
            if let Some(options) = hdr {
                let level0 = |rect| {
                    super::super::hdr_preview::hdr_display_region(
                        doc,
                        rect,
                        options,
                        offset,
                        hdr_merged && !painting,
                    )
                };
                built.extend(pictura_render::build_keys(local, &keys, &level0));
            }
            continue;
        }
        built.extend(match (source, mask, preview) {
            (TileSource::Mask, Some(mask), _) => {
                let level0 = |r: PsdRect| mask_region_plane(mask, r);
                pictura_render::build_keys(local, &keys, &level0)
            }
            (_, _, Some(preview)) if !painting => {
                let level0 = |r: PsdRect| {
                    into_rgba_frame(
                        pictura_codec::buffer_to_srgb(doc, &preview.region(r)).into_owned(),
                    )
                };
                pictura_render::build_keys(local, &keys, &level0)
            }
            _ => {
                let level0 = |r: PsdRect| display_region(doc, r, painting);
                let probe = DisplaySolid::new(doc, painting);
                let solid = |r: PsdRect| probe.as_ref().and_then(|p| p.solid(doc, r));
                let solid = probe
                    .is_some()
                    .then_some(&solid as pictura_render::Level0Solid<'_>);
                pictura_render::build_keys_solid(local, &keys, &level0, solid)
            }
        });
    }
    built
}

/// The display RGBA [`display_region`] gives every pixel of a level-0
/// rectangle, read from tile states without compositing (#1610): the stored
/// composite's uniform tiles, or the layers through [`CompositeSolid`], then
/// converted to the display as `display_region` converts them.
enum DisplaySolid<'a> {
    Stored(&'a PixelBuffer),
    Layers(CompositeSolid<'a>),
}

impl<'a> DisplaySolid<'a> {
    /// The probe for the source `display_region` reads for `doc`.
    fn new(doc: &'a Document, painting: bool) -> Option<Self> {
        if !painting && doc.composite_is_authoritative() && DocumentComposite::is_stored(doc) {
            let buffer = doc.composite.buffer();
            return (buffer.width == doc.width && buffer.height == doc.height)
                .then_some(Self::Stored(buffer));
        }
        CompositeSolid::new(doc).map(Self::Layers)
    }

    /// `r` lies inside the document.
    fn solid(&self, doc: &Document, r: PsdRect) -> Option<[u8; 4]> {
        let raw = match self {
            Self::Stored(buffer) => {
                let h = buffer.height as usize;
                let xs = r.left as usize..r.right as usize;
                let (top, bottom) = (r.top as usize, r.bottom as usize);
                let px = (0..usize::from(buffer.channels))
                    .map(|c| {
                        buffer
                            .data
                            .uniform_over(xs.clone(), c * h + top..c * h + bottom)
                    })
                    .collect::<Option<Vec<u8>>>()?;
                PixelBuffer {
                    width: 1,
                    height: 1,
                    channels: buffer.channels,
                    data: px.into(),
                }
            }
            Self::Layers(layers) => PixelBuffer {
                width: 1,
                height: 1,
                channels: 4,
                data: layers.solid(r)?.to_vec().into(),
            },
        };
        let frame = into_rgba_frame(pictura_codec::buffer_to_srgb(doc, &raw).into_owned());
        let mut px = [0u8; 4];
        for (c, value) in px.iter_mut().enumerate() {
            *value = frame.data.sample(c)?;
        }
        Some(px)
    }
}

#[cfg(test)]
#[path = "rebuild_tests.rs"]
mod tests;
