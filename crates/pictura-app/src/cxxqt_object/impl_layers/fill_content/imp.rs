use super::*;

use super::super::super::edit::Edit;
use super::super::super::image_view::{default_layer_mask, rgba_image};
use super::super::super::impl_layers_create::{decode_blend_key, decode_color};
use core::pin::Pin;
use cxx_qt::CxxQtType;
use cxx_qt_lib::{QImage, QString, QStringList};
use pictura_core::{BlendMode, Document, FillContent, Layer, LayerKind, PsdRect};
use pictura_render::{GradientFillParams, GradientKind, GradientStop, PatternFillParams};

pub(super) fn layer<'a>(doc: &'a Document, path: &str) -> Option<&'a Layer> {
    pictura_render::resolve_path(doc, path)
}

pub(super) fn fill_adjustment(doc: &Document, path: &str) -> Option<FillContent> {
    let layer = layer(doc, path)?;
    if layer.kind() != LayerKind::Fill {
        return None;
    }
    layer.fill_content().cloned()
}

pub(super) fn layer_fill_kind(view: &PictureView, path: &QString) -> QString {
    let Some(doc) = view.rust().session.doc.as_ref() else {
        return QString::default();
    };
    match fill_adjustment(doc, &path.to_string()) {
        Some(pictura_core::FillContent::Solid(_)) => QString::from("solid-color"),
        Some(pictura_core::FillContent::Gradient(_)) => QString::from("gradient"),
        Some(pictura_core::FillContent::Pattern(_)) => QString::from("pattern"),
        _ => QString::default(),
    }
}

pub(super) fn layer_fill_color(view: &PictureView, path: &QString) -> u32 {
    let Some(doc) = view.rust().session.doc.as_ref() else {
        return 0;
    };
    match fill_adjustment(doc, &path.to_string()) {
        Some(pictura_core::FillContent::Solid([r, g, b, a])) => {
            (a as u32) << 24 | (r as u32) << 16 | (g as u32) << 8 | b as u32
        }
        _ => 0,
    }
}

pub(super) fn kind_key(kind: GradientKind) -> &'static str {
    match kind {
        GradientKind::Linear => "linear",
        GradientKind::Radial => "radial",
        GradientKind::Angle => "angled",
        GradientKind::Reflected => "reflected",
        GradientKind::Diamond => "diamond",
    }
}

pub(super) fn kind_from_key(key: &str) -> Option<GradientKind> {
    Some(match key {
        "linear" => GradientKind::Linear,
        "radial" => GradientKind::Radial,
        "angled" => GradientKind::Angle,
        "reflected" => GradientKind::Reflected,
        "diamond" => GradientKind::Diamond,
        _ => return None,
    })
}

pub(super) fn format_stops(stops: &[GradientStop]) -> String {
    stops
        .iter()
        .map(|stop| {
            format!(
                "{}:{:02x}{:02x}{:02x}",
                stop.location, stop.color[0], stop.color[1], stop.color[2]
            )
        })
        .collect::<Vec<_>>()
        .join(",")
}

pub(super) fn layer_fill_gradient(view: &PictureView, path: &QString) -> QString {
    let Some(doc) = view.rust().session.doc.as_ref() else {
        return QString::default();
    };
    match fill_adjustment(doc, &path.to_string()) {
        Some(pictura_core::FillContent::Gradient(params)) => QString::from(
            format!(
                "{}|{}|{}|{}|{}",
                kind_key(params.kind),
                params.angle_deg,
                params.scale,
                u8::from(params.reverse),
                format_stops(&params.stops)
            )
            .as_str(),
        ),
        _ => QString::default(),
    }
}

pub(super) fn layer_fill_pattern(view: &PictureView, path: &QString) -> QString {
    let Some(doc) = view.rust().session.doc.as_ref() else {
        return QString::default();
    };
    match fill_adjustment(doc, &path.to_string()) {
        Some(pictura_core::FillContent::Pattern(params)) => QString::from(
            format!(
                "{}|{}|{}|{}|{}",
                params.pattern_id,
                params.scale,
                u8::from(params.link_with_layer),
                params.origin.0,
                params.origin.1
            )
            .as_str(),
        ),
        _ => QString::default(),
    }
}

pub(super) fn parse_gradient(payload: &str) -> Option<GradientFillParams> {
    let mut parts = payload.split('|');
    let kind = kind_from_key(parts.next()?)?;
    let angle_deg: f32 = parts.next()?.parse().ok()?;
    let scale: f32 = parts.next()?.parse().ok()?;
    let reverse = parts.next()? == "1";
    let stops = parts
        .next()?
        .split(',')
        .filter(|stop| !stop.is_empty())
        .map(|stop| {
            let (location, hex) = stop.split_once(':')?;
            let location: u16 = location.parse().ok()?;
            let value = u32::from_str_radix(hex.trim_start_matches('#'), 16).ok()?;
            Some(GradientStop {
                location,
                color: [(value >> 16) as u8, (value >> 8) as u8, value as u8],
            })
        })
        .collect::<Option<Vec<_>>>()?;
    if stops.len() < 2 || !angle_deg.is_finite() || !scale.is_finite() {
        return None;
    }
    Some(GradientFillParams {
        stops,
        reverse,
        kind,
        angle_deg,
        scale,
    })
}

pub(super) fn parse_pattern(payload: &str) -> Option<PatternFillParams> {
    let mut parts = payload.split('|');
    let pattern_id = parts.next()?.to_string();
    if pattern_id.is_empty() {
        return None;
    }
    let scale: f32 = parts.next()?.parse().ok()?;
    let link_with_layer = parts.next()? == "1";
    let x: i32 = parts.next()?.parse().ok()?;
    let y: i32 = parts.next()?.parse().ok()?;
    if !scale.is_finite() {
        return None;
    }
    Some(PatternFillParams {
        pattern_id,
        scale,
        link_with_layer,
        origin: (x, y),
    })
}

pub(super) fn layer_rect(layer: &Layer) -> Option<PsdRect> {
    let rect = layer.rect;
    (rect.width() > 0 && rect.height() > 0).then_some(rect)
}

pub(super) fn set_fill(
    mut view: Pin<&mut PictureView>,
    path: &QString,
    label: &str,
    fill: FillContent,
) -> bool {
    let path = path.to_string();
    let mut changed = false;
    view.as_mut().edit(label, |rust| {
        let Some(doc) = rust.session.doc.as_mut() else {
            return Edit::None;
        };
        let Some(layer) = pictura_render::resolve_path_mut(doc, &path) else {
            return Edit::None;
        };
        if layer.kind() != LayerKind::Fill || layer.fill_content() == Some(&fill) {
            return Edit::None;
        }
        layer.set_fill_content(fill);
        changed = true;
        match layer_rect(layer) {
            // The fill preview lives in the row thumbnail, so the panel
            // must refresh after an accepted edit.
            Some(rect) => Edit::regions(vec![rect], true),
            None => Edit::Full,
        }
    });
    changed
}

pub(super) fn set_layer_fill_color(
    view: Pin<&mut PictureView>,
    path: &QString,
    color: u32,
) -> bool {
    let rgba = [
        (color >> 16) as u8,
        (color >> 8) as u8,
        color as u8,
        (color >> 24) as u8,
    ];
    set_fill(view, path, "Solid Color Fill", FillContent::Solid(rgba))
}

fn recolor_layer(doc: &mut Document, path: &str, rgb: [u8; 3]) -> bool {
    let Some(layer) = pictura_render::resolve_path_mut(doc, path) else {
        return false;
    };
    if layer.lock.is_all()
        || (pictura_core::layer_pixel_locked(layer) && !pictura_render::has_forced_locks(layer))
    {
        return false;
    }
    let [r, g, b] = rgb;
    match layer.kind() {
        LayerKind::Fill => {
            let Some(FillContent::Solid(previous)) = layer.fill_content() else {
                return false;
            };
            let replacement = [r, g, b, previous[3]];
            replacement != *previous && layer.set_fill_content(FillContent::Solid(replacement))
        }
        LayerKind::Shape => {
            let opacity = layer.fill;
            let changed = pictura_render::set_shape_fill(layer, Some([r, g, b]));
            if changed && opacity != 0 {
                layer.fill = opacity;
            }
            changed
        }
        LayerKind::Text => {
            let (Some(tool), Some(mut spec)) =
                (layer.type_tool(), pictura_render::type_layer_spec(layer))
            else {
                return false;
            };
            // Runs the spec holds are kept; ones it cannot hold would be lost.
            let kept = pictura_codec::type_tool_has_uniform_runs(tool)
                || (!spec.runs.is_empty() && pictura_codec::type_tool_has_uniform_paragraphs(tool));
            if !kept {
                return false;
            }
            let mut changed = false;
            let runs = spec.runs.iter_mut().map(|run| &mut run.character);
            for character in std::iter::once(&mut spec.character).chain(runs) {
                changed |= character.rgba()[..3] != [r, g, b];
                let [_, rgb @ ..] = &mut character.fill_color;
                *rgb = [r, g, b].map(|v| f64::from(v) / 255.0);
            }
            if !changed {
                return false;
            }
            spec.overrides.character.fill_color = Some(spec.character.fill_color);
            pictura_render::replace_type_layer(doc, path, &spec)
        }
        _ => false,
    }
}

pub(super) fn apply_swatch_to_selected_layers(view: Pin<&mut PictureView>, color: u32) {
    if view.rust().has_active_session() {
        return;
    }
    let [_, r, g, b] = color.to_be_bytes();
    view.edit("Apply Swatch", |rust| {
        let Some(doc) = rust.session.doc.as_mut() else {
            return Edit::None;
        };
        let mut damage = Some(Vec::new());
        let mut changed = false;
        for path in rust.layer_target.selected() {
            let before = pictura_render::damage::content_influence(doc, path);
            if recolor_layer(doc, path, [r, g, b]) {
                changed = true;
                let after = pictura_render::damage::content_influence(doc, path);
                let region = pictura_render::damage::union(before, after);
                damage = damage.zip(region).map(|(mut rects, rect)| {
                    rects.push(rect);
                    rects
                });
            }
        }
        if !changed {
            return Edit::None;
        }
        damage.map_or(Edit::Full, |rects| Edit::regions(rects, true))
    });
}

pub(super) fn apply_swatch_drop(view: Pin<&mut PictureView>, target: &QString, color: u32) -> bool {
    if view.rust().has_active_session() {
        return false;
    }
    let target = target.to_string();
    let [_, r, g, b] = color.to_be_bytes();
    let mut accepted = false;
    view.edit("Apply Swatch", |rust| {
        let Some(doc) = rust.session.doc.as_mut() else {
            return Edit::None;
        };
        let base = pictura_render::resolve_path(doc, &target);
        if base.is_none() && !target.is_empty() {
            return Edit::None;
        }
        let editable_color = base.is_some_and(|layer| {
            matches!(layer.kind(), LayerKind::Shape | LayerKind::Text)
                || matches!(layer.fill_content(), Some(FillContent::Solid(_)))
        });
        if editable_color {
            accepted = recolor_layer(doc, &target, [r, g, b]);
            return if accepted { Edit::Full } else { Edit::None };
        }

        let Some(layer) = fill_layer(
            doc,
            "solid-color",
            &format!("{r:02x}{g:02x}{b:02x}"),
            "",
            0,
            BlendMode::Normal,
            255,
            base.is_some(),
        ) else {
            return Edit::None;
        };
        let created = if target.is_empty() {
            pictura_render::insert_layer(doc, "", layer)
        } else {
            pictura_render::insert_layer_above(doc, &target, layer)
        };
        if created.is_empty() {
            return Edit::None;
        }
        accepted = true;
        rust.select_only_layer(&created);
        Edit::Structural { damage: None }
    });
    accepted
}

pub(super) fn set_layer_fill_gradient(
    view: Pin<&mut PictureView>,
    path: &QString,
    payload: &QString,
) -> bool {
    let Some(params) = parse_gradient(&payload.to_string()) else {
        return false;
    };
    set_fill(view, path, "Gradient Fill", FillContent::Gradient(params))
}

pub(super) fn set_layer_fill_pattern(
    mut view: Pin<&mut PictureView>,
    path: &QString,
    payload: &QString,
) -> bool {
    let payload = payload.to_string();
    let Some(params) = parse_pattern(&payload) else {
        return false;
    };
    let fill = FillContent::Pattern(params.clone());
    let path = path.to_string();
    let mut changed = false;
    view.as_mut().edit("Pattern Fill", |rust| {
        let Some(doc) = rust.session.doc.as_mut() else {
            return Edit::None;
        };
        {
            let Some(layer) = pictura_render::resolve_path_mut(doc, &path) else {
                return Edit::None;
            };
            if layer.kind() != LayerKind::Fill || layer.fill_content() == Some(&fill) {
                return Edit::None;
            }
        }
        if !ensure_payload_pattern(doc, &params.pattern_id, &payload) {
            return Edit::None;
        }
        let Some(layer) = pictura_render::resolve_path_mut(doc, &path) else {
            return Edit::None;
        };
        layer.set_fill_content(fill);
        changed = true;
        match layer_rect(layer) {
            // The fill preview lives in the row thumbnail, so the panel
            // must refresh after an accepted edit.
            Some(rect) => Edit::regions(vec![rect], true),
            None => Edit::Full,
        }
    });
    changed
}

pub(super) fn layer_is_editable_fill(view: &PictureView, path: &QString) -> bool {
    view.rust()
        .session
        .doc
        .as_ref()
        .and_then(|doc| layer(doc, &path.to_string()))
        .is_some_and(|layer| {
            pictura_render::is_fill_content_layer(layer) && !pictura_render::is_shape_layer(layer)
        })
}

pub(super) fn patterns_available(view: &PictureView) -> bool {
    view.rust().session.doc.is_some()
}

pub(super) fn available_pattern_ids(view: &PictureView) -> QStringList {
    let mut ids = document_pattern_ids(view);
    if view.rust().session.doc.is_some() {
        let names = pictura_render::layer_style_pattern_names();
        let stamp_count = pictura_paint::pattern::PATTERN_NAMES.len();
        let builtin = (stamp_count..names.len()).chain(0..stamp_count);
        for index in builtin {
            let id = QString::from(pictura_render::builtin_pattern_id(index).as_str());
            if !ids.iter().any(|existing| existing == &id) {
                ids.append(id);
            }
        }
    }
    ids
}

pub(super) fn document_pattern_ids(view: &PictureView) -> QStringList {
    let mut ids = QStringList::default();
    if let Some(doc) = view.rust().session.doc.as_ref() {
        for pattern in pictura_codec::decode_patterns(doc) {
            ids.append(QString::from(pattern.pattern_id.as_str()));
        }
    }
    ids
}

/// Ensure a fill's pattern is in the document. A document pattern is already
/// there; a built-in is encoded and appended so the compositor, thumbnail, and
/// saved PSD resolve it. False when the id is neither.
fn ensure_pattern(doc: &mut Document, id: &str) -> bool {
    if pictura_codec::decode_patterns(doc)
        .iter()
        .any(|pattern| pattern.pattern_id == id)
    {
        return true;
    }
    let Some(pattern) = pictura_render::builtin_pattern_by_id(id) else {
        return false;
    };
    let Some(record) = pictura_codec::encode_rgb_pattern(
        &pattern.pattern_id,
        &pattern.pattern_id,
        pattern.width,
        pattern.height,
        &pattern.rgba,
    ) else {
        return false;
    };
    pictura_codec::add_document_pattern(doc, &pattern.pattern_id, &record)
}

pub(in crate::cxxqt_object) fn ensure_payload_pattern(
    doc: &mut Document,
    id: &str,
    payload: &str,
) -> bool {
    let Some(hex) = payload.split('|').nth(5) else {
        return ensure_pattern(doc, id);
    };
    if hex.len() > 256 * 1024 * 1024 || !hex.len().is_multiple_of(2) {
        return false;
    }
    let unhex = |b: u8| match b {
        b'0'..=b'9' => Some(b - b'0'),
        b'a'..=b'f' => Some(b - b'a' + 10),
        _ => None,
    };
    let Some(bytes) = hex
        .as_bytes()
        .as_chunks::<2>()
        .0
        .iter()
        .map(|pair| Some(16 * unhex(pair[0])? + unhex(pair[1])?))
        .collect::<Option<Vec<_>>>()
    else {
        return false;
    };
    use pictura_codec::preset_library::{
        decode, document_pattern_id, embed_document_pattern, Format, Kind, Payload,
    };
    let Ok(mut parsed) = decode(Kind::Patterns, Format::Native, &bytes) else {
        return false;
    };
    let Some(entry) = parsed.library.entries.pop() else {
        return false;
    };
    let Payload::Pattern(pattern) = entry.payload else {
        return false;
    };
    if document_pattern_id(&pattern) != id {
        return false;
    }
    embed_document_pattern(doc, &entry.name, &pattern).is_some()
}

pub(super) fn pattern_thumbnail(view: &PictureView, id: &QString, size: i32) -> QImage {
    let size = size.clamp(1, 256) as u32;
    let Some(doc) = view.rust().session.doc.as_ref() else {
        return QImage::default();
    };
    let id = id.to_string();
    let document_patterns = pictura_codec::decode_patterns(doc);
    let builtin = pictura_render::builtin_pattern_by_id(&id);
    let Some(pattern) = document_patterns
        .iter()
        .find(|p| p.pattern_id == id)
        .or(builtin.as_ref())
    else {
        return QImage::default();
    };
    let pixels = (pattern.width as usize).saturating_mul(pattern.height as usize);
    if pattern.width == 0 || pattern.height == 0 || pattern.rgba.len() < pixels.saturating_mul(4) {
        return QImage::default();
    }
    let (tw, th) = if pattern.width >= pattern.height {
        (
            size,
            ((pattern.height as u64 * size as u64) / pattern.width as u64).max(1) as u32,
        )
    } else {
        (
            ((pattern.width as u64 * size as u64) / pattern.height as u64).max(1) as u32,
            size,
        )
    };
    let mut rgba = vec![0u8; (tw * th * 4) as usize];
    for ty in 0..th {
        let sy = ty * pattern.height / th;
        for tx in 0..tw {
            let sx = tx * pattern.width / tw;
            let src = ((sy * pattern.width + sx) * 4) as usize;
            let dst = ((ty * tw + tx) * 4) as usize;
            rgba[dst..dst + 4].copy_from_slice(&pattern.rgba[src..src + 4]);
        }
    }
    rgba_image(rgba, tw as i32, th as i32)
}

#[allow(clippy::too_many_arguments)]
pub(super) fn fill_layer(
    doc: &Document,
    kind: &str,
    payload: &str,
    name: &str,
    color: i32,
    blend: BlendMode,
    opacity: u8,
    clipping: bool,
) -> Option<Layer> {
    if doc.width == 0 || doc.height == 0 {
        return None;
    }
    let (name, adjustment) = match kind {
        "solid-color" => {
            let value = u32::from_str_radix(payload.trim_start_matches('#'), 16).ok()?;
            (
                if name.is_empty() {
                    pictura_render::next_layer_name(doc, "Color Fill")
                } else {
                    name.to_string()
                },
                pictura_render::encode_fill_content(&FillContent::Solid([
                    (value >> 16) as u8,
                    (value >> 8) as u8,
                    value as u8,
                    255,
                ])),
            )
        }
        "gradient" => (
            if name.is_empty() {
                pictura_render::next_layer_name(doc, "Gradient Fill")
            } else {
                name.to_string()
            },
            pictura_render::encode_gradient_fill_params(&parse_gradient(payload)?),
        ),
        "pattern" => (
            if name.is_empty() {
                pictura_render::next_layer_name(doc, "Pattern Fill")
            } else {
                name.to_string()
            },
            pictura_render::encode_pattern_fill(&parse_pattern(payload)?),
        ),
        _ => return None,
    };
    Some(pictura_codec::layer_from_parts(pictura_core::LayerParts {
        name,
        rect: PsdRect {
            top: 0,
            left: 0,
            bottom: doc.height as i32,
            right: doc.width as i32,
        },
        blend,
        opacity,
        fill: 255,
        lock: pictura_core::LockFlags::default(),
        color: decode_color(color),
        clipping,
        visible: true,
        mask: None,
        adjustment: Some(adjustment),
        channels: Vec::new(),
        children: pictura_core::LayerStack::default(),
        is_group: false,
        background: false,
        ..Default::default()
    }))
}

#[allow(clippy::too_many_arguments)]
pub(super) fn add_fill_layer(
    mut view: Pin<&mut PictureView>,
    kind: &QString,
    payload: &QString,
    selection_path: &QString,
    name: &QString,
    color: i32,
    blend_key: &QString,
    opacity: i32,
    clipping: bool,
) -> QString {
    let kind = kind.to_string();
    let payload = payload.to_string();
    let selection_path = selection_path.to_string();
    let name = name.to_string();
    let blend = decode_blend_key(&blend_key.to_string()).unwrap_or(BlendMode::Normal);
    let opacity = opacity.clamp(0, 255) as u8;
    let use_mask = view.rust().preferences.use_default_masks();
    let mut created = String::new();
    view.as_mut().edit("New Fill Layer", |rust| {
        let DocumentSession { doc, selection, .. } = &mut rust.session;
        let Some(doc) = doc.as_mut() else {
            return Edit::None;
        };
        let layer = fill_layer(doc, &kind, &payload, &name, color, blend, opacity, clipping);
        let Some(mut layer) = layer else {
            return Edit::None;
        };
        if kind == "pattern" {
            let Some(id) = payload.split('|').next() else {
                return Edit::None;
            };
            if !ensure_payload_pattern(doc, id, &payload) {
                return Edit::None;
            }
        }
        if use_mask {
            layer.mask = Some(default_layer_mask(
                doc,
                selection.as_ref().map(|selection| selection.coverage()),
            ));
        }
        created = pictura_render::insert_layer(doc, &selection_path, layer);
        if created.is_empty() {
            return Edit::None;
        }
        rust.select_only_layer(&created);
        Edit::Structural { damage: None }
    });
    QString::from(created.as_str())
}

use super::super::super::document_session::DocumentSession;
