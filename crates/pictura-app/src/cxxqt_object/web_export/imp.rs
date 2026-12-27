use super::*;

use super::super::picture::picture_rgba;
use cxx_qt::CxxQtType;
use cxx_qt_lib::QString;
use ffi::{WebMetadata, WebPalette, WebSliceCell, WebSliceHtmlSettings, WebSliceMarkup};
use pictura_codec::{ColorReduction, Dither, Indexed, PaletteOptions};
use pictura_core::{Layer, PsdRect};
use pictura_render::planar::buffer_to_rgba_bytes;

pub(super) fn dither_of(code: i32) -> Dither {
    match code {
        1 => Dither::Diffusion,
        2 => Dither::Pattern,
        3 => Dither::Noise,
        _ => Dither::None,
    }
}

pub(super) fn size(rgba: &[u8], width: i32, height: i32) -> Option<(u32, u32)> {
    let (w, h) = (u32::try_from(width).ok()?, u32::try_from(height).ok()?);
    (w > 0 && h > 0 && rgba.len() >= (w as usize) * (h as usize) * 4).then_some((w, h))
}

pub(super) fn web_flattened(view: &PictureView) -> Vec<u8> {
    let rust = view.rust();
    let Some(doc) = rust.session.doc.as_ref() else {
        return Vec::new();
    };
    picture_rgba(doc, rust, true)
}

/// The bounds a layer's subtree covers: its own rect for a leaf, the union of
/// its children for a group (falling back to the group rect when the children
/// have no area).
pub(super) fn subtree_bounds(layer: &Layer) -> PsdRect {
    if !layer.is_group() {
        return layer.rect;
    }
    let mut union: Option<PsdRect> = None;
    for child in layer.children() {
        let rect = subtree_bounds(child);
        if rect.right <= rect.left || rect.bottom <= rect.top {
            continue;
        }
        union = Some(match union {
            None => rect,
            Some(u) => PsdRect {
                left: u.left.min(rect.left),
                top: u.top.min(rect.top),
                right: u.right.max(rect.right),
                bottom: u.bottom.max(rect.bottom),
            },
        });
    }
    union.unwrap_or(layer.rect)
}

/// Crop interleaved RGBA `w` x `h` to `rect` (already clamped, non-empty).
pub(super) fn crop_rgba(rgba: &[u8], w: u32, rect: (u32, u32, u32, u32)) -> Vec<u8> {
    let (x0, y0, cw, ch) = rect;
    let stride = cw as usize * 4;
    let mut out = vec![0u8; stride * ch as usize];
    for y in 0..ch as usize {
        let src = ((y0 as usize + y) * w as usize + x0 as usize) * 4;
        out[y * stride..y * stride + stride].copy_from_slice(&rgba[src..src + stride]);
    }
    out
}

/// The layer's bounds clamped to the document, or the whole document when the
/// subtree has no area (an adjustment layer, an empty group).
pub(super) fn layer_bounds(layer: &Layer, doc_w: u32, doc_h: u32) -> (u32, u32, u32, u32) {
    let rect = subtree_bounds(layer);
    let x0 = rect.left.max(0) as u32;
    let y0 = rect.top.max(0) as u32;
    let x1 = rect.right.clamp(0, doc_w as i32) as u32;
    let y1 = rect.bottom.clamp(0, doc_h as i32) as u32;
    if x1 <= x0 || y1 <= y0 {
        (0, 0, doc_w, doc_h)
    } else {
        (x0, y0, x1 - x0, y1 - y0)
    }
}

pub(super) fn layer_flattened(view: &PictureView, index: i32) -> Vec<u8> {
    let rust = view.rust();
    let Some(doc) = rust.session.doc.as_ref() else {
        return Vec::new();
    };
    layer_flattened_buffer(doc, index as usize, rust.gpu_compute)
}

/// The testable core of [`layer_flattened`]: composite top-level layer `index`
/// alone and crop to its bounds, prefixed with the little-endian `u32` width
/// and height (empty without that layer).
pub(super) fn layer_flattened_buffer(
    doc: &pictura_core::Document,
    index: usize,
    gpu_compute: bool,
) -> Vec<u8> {
    let Some(layer) = doc.layers.get(index) else {
        return Vec::new();
    };
    let mut scratch = doc.clone();
    scratch.layers = pictura_core::LayerStack::from_layers(vec![layer.clone()]);
    let buffer = pictura_render::composite(pictura_render::CompositeRequest::whole(
        &scratch,
        gpu_compute,
    ))
    .0;
    let srgb = pictura_codec::buffer_to_srgb(&scratch, &buffer);
    let rgba = buffer_to_rgba_bytes(&srgb);
    let (x0, y0, cw, ch) = layer_bounds(layer, doc.width, doc.height);
    let cropped = crop_rgba(&rgba, srgb.width, (x0, y0, cw, ch));
    let mut out = Vec::with_capacity(8 + cropped.len());
    out.extend_from_slice(&cw.to_le_bytes());
    out.extend_from_slice(&ch.to_le_bytes());
    out.extend_from_slice(&cropped);
    out
}

pub(super) fn web_quantize(rgba: &[u8], width: i32, height: i32, palette: &WebPalette) -> Vec<u8> {
    let Some((w, h)) = size(rgba, width, height) else {
        return Vec::new();
    };
    let reduction = match palette.reduction {
        0 => ColorReduction::Perceptual,
        2 => ColorReduction::Adaptive,
        3 => ColorReduction::Restrictive,
        4 => ColorReduction::BlackAndWhite,
        5 => ColorReduction::Grayscale,
        _ => ColorReduction::Selective,
    };
    let options = PaletteOptions {
        reduction,
        colors: palette.colors.clamp(2, 256) as u16,
        dither: dither_of(palette.dither),
        amount: palette.amount.clamp(0, 100) as u8,
        transparency: palette.transparency,
        mapped_transparency: palette.mapped_transparency,
        matte: [
            (palette.matte >> 16) as u8,
            (palette.matte >> 8) as u8,
            palette.matte as u8,
        ],
    };
    let indexed = pictura_codec::quantize_with_web_snap(
        rgba,
        w,
        h,
        options,
        palette.web_snap.clamp(0, 100) as u8,
    );
    let n = indexed.palette.len() as u16;
    let mut out = n.to_be_bytes().to_vec();
    out.extend(indexed.palette.iter().flatten());
    out.extend_from_slice(&indexed.indices);
    out
}

pub(super) fn web_encode_gif(indexed: &[u8], width: i32, height: i32, interlaced: bool) -> Vec<u8> {
    let (Ok(w), Ok(h)) = (u32::try_from(width), u32::try_from(height)) else {
        return Vec::new();
    };
    let Some(n) = indexed
        .get(..2)
        .map(|b| usize::from(u16::from_be_bytes([b[0], b[1]])))
    else {
        return Vec::new();
    };
    let pixels = (w as usize) * (h as usize);
    if n == 0 || indexed.len() != 2 + n * 4 + pixels {
        return Vec::new();
    }
    let palette = indexed[2..2 + n * 4].as_chunks::<4>().0.to_vec();
    let image = Indexed {
        width: w,
        height: h,
        palette,
        indices: indexed[2 + n * 4..].to_vec(),
    };
    pictura_codec::encode_gif(&image, interlaced)
}

pub(super) fn web_encode_wbmp(
    rgba: &[u8],
    width: i32,
    height: i32,
    dither: i32,
    amount: i32,
) -> Vec<u8> {
    let Some((w, h)) = size(rgba, width, height) else {
        return Vec::new();
    };
    pictura_codec::encode_wbmp(rgba, w, h, dither_of(dither), amount.clamp(0, 100) as u8)
}

pub(super) fn web_quantize_locked(
    rgba: &[u8],
    width: i32,
    height: i32,
    palette: &WebPalette,
    locked: &[u8],
) -> Vec<u8> {
    let Some((w, h)) = size(rgba, width, height) else {
        return Vec::new();
    };
    let locked: Vec<[u8; 3]> = locked.as_chunks::<3>().0.to_vec();
    let indexed = pictura_codec::quantize_locked_with_web_snap(
        rgba,
        w,
        h,
        options_of(palette),
        &locked,
        palette.web_snap.clamp(0, 100) as u8,
    );
    pictura_codec::pack_indexed(&indexed)
}

pub(super) fn web_quantize_custom(
    rgba: &[u8],
    width: i32,
    height: i32,
    palette: &WebPalette,
    table: &[u8],
) -> Vec<u8> {
    let Some((w, h)) = size(rgba, width, height) else {
        return Vec::new();
    };
    let table: Vec<[u8; 4]> = table.as_chunks::<4>().0.to_vec();
    let indexed = pictura_codec::quantize_custom(rgba, w, h, options_of(palette), &table);
    pictura_codec::pack_indexed(&indexed)
}

fn options_of(palette: &WebPalette) -> pictura_codec::PaletteOptions {
    let reduction = match palette.reduction {
        0 => pictura_codec::ColorReduction::Perceptual,
        2 => pictura_codec::ColorReduction::Adaptive,
        3 => pictura_codec::ColorReduction::Restrictive,
        4 => pictura_codec::ColorReduction::BlackAndWhite,
        5 => pictura_codec::ColorReduction::Grayscale,
        _ => pictura_codec::ColorReduction::Selective,
    };
    pictura_codec::PaletteOptions {
        reduction,
        colors: palette.colors.clamp(2, 256) as u16,
        dither: dither_of(palette.dither),
        amount: palette.amount.clamp(0, 100) as u8,
        transparency: palette.transparency,
        mapped_transparency: palette.mapped_transparency,
        matte: [
            (palette.matte >> 16) as u8,
            (palette.matte >> 8) as u8,
            palette.matte as u8,
        ],
    }
}

fn packed_indexed(packed: &[u8], width: i32, height: i32) -> Option<pictura_codec::Indexed> {
    let (w, h) = (u32::try_from(width).ok()?, u32::try_from(height).ok()?);
    pictura_codec::unpack_indexed(packed, w, h)
}

pub(super) fn web_palette_sort(packed: &[u8], width: i32, height: i32, sort: i32) -> Vec<u8> {
    let Some(indexed) = packed_indexed(packed, width, height) else {
        return Vec::new();
    };
    let sort = match sort {
        0 => pictura_codec::PaletteSort::Hue,
        1 => pictura_codec::PaletteSort::Luminance,
        _ => pictura_codec::PaletteSort::Popularity,
    };
    pictura_codec::pack_indexed(&pictura_codec::palette_sort(&indexed, sort))
}

pub(super) fn web_palette_delete(packed: &[u8], width: i32, height: i32, index: i32) -> Vec<u8> {
    let Some(indexed) = packed_indexed(packed, width, height) else {
        return Vec::new();
    };
    let Ok(index) = u8::try_from(index) else {
        return Vec::new();
    };
    if usize::from(index) >= indexed.palette.len() {
        return Vec::new();
    }
    pictura_codec::pack_indexed(&pictura_codec::palette_delete(&indexed, index))
}

pub(super) fn web_act_parse(bytes: &[u8]) -> Vec<u8> {
    let Some(table) = pictura_codec::parse_act(bytes) else {
        return Vec::new();
    };
    let mut out = Vec::with_capacity(4 + table.colors.len() * 4);
    out.extend_from_slice(&(table.colors.len() as u16).to_be_bytes());
    for (i, color) in table.colors.iter().enumerate() {
        out.extend_from_slice(&[
            color[0],
            color[1],
            color[2],
            if table.transparent == Some(i as u8) {
                0
            } else {
                255
            },
        ]);
    }
    let clear = table.transparent.map_or(0u16, |index| u16::from(index) + 1);
    out.extend_from_slice(&clear.to_be_bytes());
    out
}

pub(super) fn web_act_encode(packed: &[u8]) -> Vec<u8> {
    let Some(n) = packed
        .get(..2)
        .map(|b| usize::from(u16::from_be_bytes([b[0], b[1]])))
    else {
        return Vec::new();
    };
    if n == 0 || packed.len() != 4 + n * 4 {
        return Vec::new();
    }
    let table = pictura_codec::ColorTable {
        colors: packed[2..2 + n * 4]
            .as_chunks::<4>()
            .0
            .iter()
            .map(|c| [c[0], c[1], c[2]])
            .collect(),
        transparent: {
            let clear = u16::from_be_bytes([packed[2 + n * 4], packed[2 + n * 4 + 1]]);
            (clear > 0 && clear <= n as u16).then(|| (clear - 1) as u8)
        },
    };
    pictura_codec::encode_act(&table)
}

pub(super) fn web_metadata(view: &PictureView) -> WebMetadata {
    let Some(doc) = view.rust().session.doc.as_ref() else {
        return WebMetadata {
            exif: Vec::new(),
            iptc: Vec::new(),
            xmp: Vec::new(),
            history_xmp: Vec::new(),
        };
    };
    let mut metadata = pictura_codec::raster_metadata(doc);
    view.rust()
        .session
        .compatibility
        .credentials
        .clean_output_xmp(&mut metadata.xmp);
    let history_xmp = view
        .rust()
        .session
        .history_log
        .stage_bytes(metadata.xmp.as_deref(), usize::MAX)
        .ok()
        .flatten()
        .map(|staged| staged.packet().as_bytes().to_vec())
        .unwrap_or_default();
    WebMetadata {
        exif: metadata.exif.unwrap_or_default(),
        iptc: metadata.iptc.unwrap_or_default(),
        xmp: metadata.xmp.unwrap_or_default(),
        history_xmp,
    }
}

pub(super) fn web_history_omitted(suffix: &QString, raw: &WebMetadata, level: i32) -> bool {
    full_xmp(level)
        && ["jpg", "jpeg", "jpe"].contains(&suffix.to_string().to_ascii_lowercase().as_str())
        && raw.xmp.len() <= pictura_codec::JPEG_XMP_MAX_BYTES
        && raw.history_xmp.len() > pictura_codec::JPEG_XMP_MAX_BYTES
}

fn full_xmp(level: i32) -> bool {
    matches!(level, 3 | 4)
}

pub(super) fn web_embed_metadata(
    bytes: &[u8],
    suffix: &QString,
    raw: &WebMetadata,
    level: i32,
) -> Vec<u8> {
    let xmp = if full_xmp(level)
        && !raw.history_xmp.is_empty()
        && !web_history_omitted(suffix, raw, level)
    {
        &raw.history_xmp
    } else {
        &raw.xmp
    };
    let raw = pictura_codec::WebMetadata {
        exif: (!raw.exif.is_empty()).then(|| raw.exif.clone()),
        iptc: (!raw.iptc.is_empty()).then(|| raw.iptc.clone()),
        xmp: (!xmp.is_empty()).then(|| xmp.clone()),
    };
    pictura_codec::embed_web_metadata(
        bytes,
        &suffix.to_string(),
        &raw,
        pictura_codec::MetadataLevel::from_code(level),
    )
    .unwrap_or_default()
}

pub(super) fn web_export_slices(view: &PictureView) -> Vec<i32> {
    let Some(doc) = view.rust().session.doc.as_ref() else {
        return Vec::new();
    };
    pictura_render::resolve_export_slices(doc)
        .into_iter()
        .flat_map(|slice| {
            [
                slice.rect.left,
                slice.rect.top,
                slice.rect.width(),
                slice.rect.height(),
                slice.number as i32,
                slice.user_index.map_or(-1, |index| index as i32),
            ]
        })
        .collect()
}

pub(super) fn web_resolved_slices(view: &PictureView) -> Vec<WebSliceCell> {
    let Some(doc) = view.rust().session.doc.as_ref() else {
        return Vec::new();
    };
    pictura_render::resolve_export_slices(doc)
        .into_iter()
        .map(|slice| {
            let metadata = slice.user_index.and_then(|index| doc.slices.get(index));
            WebSliceCell {
                name: metadata.map_or_else(String::new, |meta| meta.name.clone()),
                x: slice.rect.left,
                y: slice.rect.top,
                width: slice.rect.width(),
                height: slice.rect.height(),
                number: slice.number as i32,
                user_index: slice.user_index.map_or(-1, |index| index as i32),
                url: metadata.map_or_else(String::new, |meta| meta.url.clone()),
                target: metadata.map_or_else(String::new, |meta| meta.target.clone()),
                message: metadata.map_or_else(String::new, |meta| meta.message.clone()),
                alt: metadata.map_or_else(String::new, |meta| meta.alt.clone()),
                cell_text: metadata.map_or_else(String::new, |meta| meta.cell_text.clone()),
                no_image: metadata.is_some_and(|meta| meta.no_image),
            }
        })
        .collect()
}

pub(super) fn web_slice_html(
    cells: Vec<WebSliceCell>,
    canvas_width: i32,
    canvas_height: i32,
    title: &QString,
    image_dir: &QString,
    settings: &WebSliceHtmlSettings,
    raw: &WebMetadata,
) -> WebSliceMarkup {
    let mut metadata = std::collections::BTreeMap::new();
    let cells: Vec<_> = cells
        .into_iter()
        .map(|cell| {
            metadata.insert(
                cell.name.clone(),
                pictura_codec::SliceHtmlMetadata {
                    url: cell.url,
                    target: cell.target,
                    message: cell.message,
                    alt: cell.alt,
                    cell_text: cell.cell_text,
                    no_image: cell.no_image,
                },
            );
            pictura_codec::SliceCell {
                name: cell.name,
                x: cell.x.max(0) as u32,
                y: cell.y.max(0) as u32,
                width: cell.width.max(0) as u32,
                height: cell.height.max(0) as u32,
            }
        })
        .collect();
    let (width, height) = (canvas_width.max(0) as u32, canvas_height.max(0) as u32);
    let title =
        pictura_codec::web_document_title(&raw.xmp, &raw.iptc).unwrap_or_else(|| title.to_string());
    let image_dir = image_dir.to_string();
    let layout = if settings.layout == 1 {
        pictura_codec::SliceLayout::Css
    } else {
        pictura_codec::SliceLayout::Table
    };
    let config = pictura_codec::SliceHtmlOptions {
        title: &title,
        image_dir: &image_dir,
        layout,
    };
    let settings = pictura_codec::HtmlOutputSettings {
        xhtml: settings.xhtml,
        tag_case: settings.tag_case,
        attribute_case: settings.attribute_case,
        indentation: settings.indentation,
        line_ending: settings.line_ending,
        comments: settings.comments,
        always_alt: settings.always_alt,
        quote_attributes: settings.quote_attributes,
        close_tags: settings.close_tags,
        zero_margins: settings.zero_margins,
        empty_cells: settings.empty_cells,
        td_dimensions: settings.td_dimensions,
        spacer_cells: settings.spacer_cells,
        css_reference: settings.css_reference,
        background_color: settings.background_color.clone(),
        background_image: settings.background_image.clone(),
        tile_background: settings.tile_background,
        copyright: pictura_codec::web_document_copyright(&raw.xmp, &raw.iptc, &raw.exif),
        metadata,
    };
    WebSliceMarkup {
        html: pictura_codec::slice_html_with_settings(width, height, &cells, &config, &settings),
        needs_spacer: layout == pictura_codec::SliceLayout::Table
            && !settings.tile_background
            && pictura_codec::slice_needs_spacer(width, height, &cells, &settings),
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::cxxqt_object::tests::pixel_layer;
    use pictura_core::{BitDepth, ColorMode, Document};

    fn at(mut layer: Layer, left: i32, top: i32) -> Layer {
        let (w, h) = (layer.rect.width(), layer.rect.height());
        layer.rect = PsdRect {
            left,
            top,
            right: left + w,
            bottom: top + h,
        };
        layer
    }

    fn px(rgba: &[u8], i: usize) -> [u8; 4] {
        [
            rgba[i * 4],
            rgba[i * 4 + 1],
            rgba[i * 4 + 2],
            rgba[i * 4 + 3],
        ]
    }

    fn dims(packed: &[u8]) -> (u32, u32) {
        (
            u32::from_le_bytes([packed[0], packed[1], packed[2], packed[3]]),
            u32::from_le_bytes([packed[4], packed[5], packed[6], packed[7]]),
        )
    }

    #[test]
    fn layer_flattened_crops_a_pixel_layer_to_its_rect() {
        let mut doc = Document::new(4, 4, ColorMode::Rgb, BitDepth::Eight);
        doc.layers = pictura_core::LayerStack::from_layers(vec![
            pixel_layer("base", 4, 4, (10, 20, 30)),
            at(pixel_layer("top", 2, 2, (200, 100, 50)), 1, 1),
        ]);
        let rgba = layer_flattened_buffer(&doc, 1, false);
        // 2 x 2, the top layer's colour, fully opaque.
        assert_eq!(dims(&rgba), (2, 2));
        assert_eq!(rgba.len(), 8 + 2 * 2 * 4);
        let data = &rgba[8..];
        assert_eq!(px(data, 0), [200, 100, 50, 255]);
        assert_eq!(px(data, 3), [200, 100, 50, 255]);
    }

    #[test]
    fn layer_flattened_crops_a_group_to_the_child_union() {
        let mut doc = Document::new(8, 8, ColorMode::Rgb, BitDepth::Eight);
        let mut group = pixel_layer("group", 0, 0, (0, 0, 0));
        group.set_group_children(pictura_core::LayerStack::default());
        group.channels_mut().clear();
        group.set_group_children(pictura_core::LayerStack::from_layers(vec![
            at(pixel_layer("a", 2, 2, (1, 2, 3)), 1, 1),
            at(pixel_layer("b", 1, 1, (4, 5, 6)), 5, 5),
        ]));
        doc.layers = pictura_core::LayerStack::from_layers(vec![group]);
        let rgba = layer_flattened_buffer(&doc, 0, false);
        // The union of (1,1)-(3,3) and (5,5)-(6,6) is (1,1)-(6,6): 5 x 5.
        assert_eq!(dims(&rgba), (5, 5));
    }

    #[test]
    fn layer_flattened_is_empty_without_that_layer() {
        let doc = Document::new(4, 4, ColorMode::Rgb, BitDepth::Eight);
        assert!(layer_flattened_buffer(&doc, 0, false).is_empty());
    }
}
