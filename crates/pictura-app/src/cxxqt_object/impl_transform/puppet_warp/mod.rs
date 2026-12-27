use crate::cxxqt_object::edit::Edit;
use crate::cxxqt_object::geometry::layer_has_effects;
use crate::cxxqt_object::image_view::{buffer_to_image, level_display_image, rgba_image};
use crate::cxxqt_object::impl_core::mask_region_plane;
use crate::cxxqt_object::impl_layers::overlay_rgba;
use crate::cxxqt_object::qobject::PictureView;
use crate::cxxqt_object::state::PictureViewRust;
use core::pin::Pin;
use cxx_qt::CxxQtType;
use cxx_qt_lib::{QImage, QRect, QString};
use pictura_codec::{
    encode_puppet_warp_filter, PuppetWarpFilter, PuppetWarpPin, PUPPET_WARP_FILTER_ID,
    PUPPET_WARP_FILTER_NAME,
};
use pictura_core::memory::{governor, Reservation};
use pictura_core::{Document, PixelBuffer, PsdRect, SmartFilter, VectorSubpath};
use pictura_ops::puppet_warp::{Mesh, Pin as MeshPin};

mod replay;
mod surface;
mod target;

use surface::{dimensions, replace_color, replace_mask, replace_vector, Pixels};
use target::{Snapshot, TargetKind};

#[cfg(test)]
mod tests;

const PREVIEW_PIXELS: u64 = 1024 * 1024;
const PREVIEW_WORK_PIXELS: u64 = 8 * 1024 * 1024;
const PIN_FIELDS: usize = 6;

pub struct PuppetWarpSession {
    snapshot: Option<Snapshot>,
    mesh: Option<Mesh>,
    spec: Option<Spec>,
    preview: Option<Preview>,
}

struct Preview {
    doc: Document,
    _memory: Reservation<'static>,
}

struct Spec {
    pins: Vec<MeshPin>,
    mode: i32,
    density: i32,
    expansion: i32,
}

pub fn puppet_warp_available(view: &PictureView) -> bool {
    target::puppet_warp_available(view)
}

pub fn puppet_warp_begin(mut view: Pin<&mut PictureView>) -> Box<PuppetWarpSession> {
    view.as_mut().settle_pending_composite();
    Box::new(PuppetWarpSession {
        snapshot: target::snapshot(&view),
        mesh: None,
        spec: None,
        preview: None,
    })
}

pub fn puppet_warp_size(session: &PuppetWarpSession) -> Vec<i32> {
    session.snapshot.as_ref().map_or_else(Vec::new, |snap| {
        let (width, height) = snap.size();
        vec![width as i32, height as i32]
    })
}

pub fn puppet_warp_frame(session: &PuppetWarpSession) -> Vec<i32> {
    session.snapshot.as_ref().map_or_else(Vec::new, |snap| {
        let rect = snap.binding.rect;
        vec![rect.left, rect.top, rect.width(), rect.height()]
    })
}

pub fn puppet_warp_current(view: &PictureView, session: &PuppetWarpSession) -> bool {
    session.snapshot.as_ref().is_some_and(|snap| {
        std::ptr::from_ref(view).addr() == snap.owner
            && target::target(view.rust()).is_some_and(|(binding, _)| binding == snap.binding)
    })
}

fn parse_pin(pin: &[f64; PIN_FIELDS]) -> Option<MeshPin> {
    let &[rest_x, rest_y, target_x, target_y, angle, ordinal] = pin;
    if !(0.0..=f64::from(u32::MAX)).contains(&ordinal) || ordinal.fract() != 0.0 {
        return None;
    }
    Some(MeshPin {
        rest: [rest_x, rest_y],
        target: [target_x, target_y],
        angle: (!angle.is_nan()).then_some(angle),
        ordinal: ordinal as u32,
    })
}

fn solved(
    session: &PuppetWarpSession,
    pins: &[f64],
    mode: i32,
    density: i32,
    expansion: i32,
) -> Option<(Mesh, Spec)> {
    let (pins, trailing) = pins.as_chunks::<PIN_FIELDS>();
    if pins.len() > 32 || !trailing.is_empty() {
        return None;
    }
    let snap = session.snapshot.as_ref()?;
    let (width, height) = snap.size();
    let pins = pins.iter().map(parse_pin).collect::<Option<Vec<_>>>()?;
    let mesh = Mesh::solve(width, height, &pins, mode, density, expansion)?;
    let bounds = mesh.bounds();
    let (w, h) = dimensions(bounds)?;
    let origin = [f64::from(bounds.left), f64::from(bounds.top)];
    if !mesh.can_raster(origin, 1.0, w, h) || offset(bounds, snap.binding.rect).is_none() {
        return None;
    }
    if snap.binding.kind == TargetKind::SmartObject {
        let (width, height) = snap.size();
        if pins.iter().any(|pin| {
            pin.target[0] < 0.0
                || pin.target[1] < 0.0
                || pin.target[0] > f64::from(width)
                || pin.target[1] > f64::from(height)
        }) {
            return None;
        }
    }
    Some((
        mesh,
        Spec {
            pins,
            mode,
            density,
            expansion,
        },
    ))
}

pub fn puppet_warp_configure(
    session: &mut PuppetWarpSession,
    pins: &[f64],
    mode: i32,
    density: i32,
    expansion: i32,
) -> i32 {
    session.preview = None;
    session.spec = None;
    session.mesh = None;
    if let Some((mesh, spec)) = solved(session, pins, mode, density, expansion) {
        session.spec = Some(spec);
        session.mesh = Some(mesh);
    }
    session
        .mesh
        .as_ref()
        .map_or(0, |mesh| if mesh.is_identity() { 1 } else { 2 })
}

pub fn puppet_warp_pin_angle(session: &PuppetWarpSession, ordinal: u32) -> f64 {
    session
        .mesh
        .as_ref()
        .and_then(|mesh| mesh.pin_angle(ordinal))
        .unwrap_or(0.0)
}

pub fn puppet_warp_bounds(session: &PuppetWarpSession) -> Vec<i32> {
    session.mesh.as_ref().map_or_else(Vec::new, |mesh| {
        let bounds = mesh.bounds();
        vec![bounds.left, bounds.top, bounds.width(), bounds.height()]
    })
}

pub fn puppet_warp_triangles(session: &PuppetWarpSession) -> Vec<f64> {
    session.mesh.as_ref().map_or_else(Vec::new, |mesh| {
        mesh.triangles().flatten().flatten().collect()
    })
}

pub fn puppet_warp_hit(session: &PuppetWarpSession, x: f64, y: f64) -> Vec<f64> {
    let Some(snap) = session.snapshot.as_ref() else {
        return Vec::new();
    };
    let Some([u, v]) = session
        .mesh
        .as_ref()
        .and_then(|mesh| mesh.source_at([x, y]))
    else {
        return Vec::new();
    };
    let (width, height) = snap.size();
    if (0.0..f64::from(width)).contains(&u) && (0.0..f64::from(height)).contains(&v) {
        vec![u, v]
    } else {
        Vec::new()
    }
}

fn apply_preview_mask(color: &mut PixelBuffer, mask: &PixelBuffer, density: u8) {
    let count = color.pixel_count();
    let alpha = (color.channels as usize - 1) * count;
    for i in 0..count {
        let coverage = 255 - (u32::from(density) * u32::from(255 - mask.data[i]) + 127) / 255;
        color.data[alpha + i] = ((u32::from(color.data[alpha + i]) * coverage + 127) / 255) as u8;
    }
}

pub fn puppet_warp_render(
    session: &PuppetWarpSession,
    x: f64,
    y: f64,
    scale: f64,
    w: i32,
    h: i32,
) -> QImage {
    let render = || {
        let snap = session.snapshot.as_ref()?;
        let mesh = session.mesh.as_ref()?;
        let (w, h) = (u32::try_from(w).ok()?, u32::try_from(h).ok()?);
        let n = u64::from(w) * u64::from(h);
        if n == 0 || n > PREVIEW_PIXELS {
            return None;
        }
        let _held = governor().reserve(n * 16, "Puppet Warp preview").ok()?;
        let default = snap.binding.mask_default.map(f64::from);
        let mut result = snap
            .pixels
            .as_ref()?
            .raster(mesh, default, [x, y], scale, w, h)?;
        if let (Some(mask), Some(density)) = (&snap.linked_mask, snap.linked_mask_density) {
            let warped_mask =
                mesh.raster(mask, snap.binding.linked_mask_default, [x, y], scale, w, h)?;
            if let Pixels::Eight { buffer, .. } = &mut result {
                apply_preview_mask(buffer, &warped_mask, density);
            }
        }
        match result {
            Pixels::Eight { buffer, .. } => Some(buffer_to_image(&buffer)),
            _ => None,
        }
    };
    render().unwrap_or_default()
}

fn offset(local: PsdRect, source: PsdRect) -> Option<PsdRect> {
    Some(PsdRect {
        left: source.left.checked_add(local.left)?,
        top: source.top.checked_add(local.top)?,
        right: source.left.checked_add(local.right)?,
        bottom: source.top.checked_add(local.bottom)?,
    })
}

fn raster_replacement(
    snap: &Snapshot,
    mesh: &Mesh,
) -> Option<(
    PsdRect,
    Pixels,
    Option<PixelBuffer<u8>>,
    Reservation<'static>,
)> {
    let bounds = mesh.bounds();
    let (w, h) = dimensions(bounds)?;
    let rect = offset(bounds, snap.binding.rect)?;
    let held = governor()
        .reserve(u64::from(w) * u64::from(h) * 20, "Puppet Warp replacement")
        .ok()?;
    let origin = [f64::from(bounds.left), f64::from(bounds.top)];
    let default = snap.binding.mask_default.map(f64::from);
    let result = snap
        .pixels
        .as_ref()?
        .raster(mesh, default, origin, 1.0, w, h)?;
    let linked_result = if let Some(mask) = &snap.linked_mask {
        Some(mesh.raster(mask, snap.binding.linked_mask_default, origin, 1.0, w, h)?)
    } else {
        None
    };
    Some((rect, result, linked_result, held))
}

fn smart_filter(width: u32, height: u32, spec: &Spec) -> Option<SmartFilter> {
    let filter = PuppetWarpFilter {
        pins: spec
            .pins
            .iter()
            .map(|pin| PuppetWarpPin {
                rest: pin.rest,
                target: pin.target,
                angle: pin.angle,
                ordinal: pin.ordinal,
            })
            .collect(),
        mode: spec.mode,
        density: spec.density,
        expansion: spec.expansion,
        source: [width, height],
    };
    Some(SmartFilter {
        filter_id: PUPPET_WARP_FILTER_ID,
        name: PUPPET_WARP_FILTER_NAME.to_string(),
        enabled: true,
        options: encode_puppet_warp_filter(&filter).into(),
        ..Default::default()
    })
}

const VECTOR_STEP_PX: f64 = 4.0;
const VECTOR_MAX_STEPS: usize = 512;

fn warped_subpaths(
    vector: &pictura_core::VectorMask,
    rect: PsdRect,
    mesh: &Mesh,
) -> Option<Vec<VectorSubpath>> {
    let origin = [f64::from(rect.left), f64::from(rect.top)];
    let map_doc = |point: [f64; 2]| -> [f64; 2] {
        let local = [point[0] - origin[0], point[1] - origin[1]];
        let moved = mesh.map_point(local).unwrap_or(local);
        [moved[0] + origin[0], moved[1] + origin[1]]
    };
    let to_units = |point: [f64; 2]| -> [i32; 2] {
        if !point[0].is_finite() || !point[1].is_finite() {
            return [0, 0];
        }
        [
            (point[0] * 256.0)
                .round()
                .clamp(f64::from(i32::MIN), f64::from(i32::MAX)) as i32,
            (point[1] * 256.0)
                .round()
                .clamp(f64::from(i32::MIN), f64::from(i32::MAX)) as i32,
        ]
    };
    let subpaths = vector
        .subpaths
        .iter()
        .map(|subpath| {
            let count = subpath.points.len();
            let mut points = Vec::new();
            if count > 0 {
                let segments = if subpath.closed {
                    count
                } else {
                    count.saturating_sub(1)
                };
                for index in 0..segments {
                    let a = subpath.points[index];
                    let b = subpath.points[(index + 1) % count];
                    let (ax, ay) = (f64::from(a[0]) / 256.0, f64::from(a[1]) / 256.0);
                    let (bx, by) = (f64::from(b[0]) / 256.0, f64::from(b[1]) / 256.0);
                    let steps = (((bx - ax).hypot(by - ay) / VECTOR_STEP_PX).ceil() as usize)
                        .clamp(1, VECTOR_MAX_STEPS);
                    for step in 0..steps {
                        let t = step as f64 / steps as f64;
                        points.push(to_units(map_doc([ax + (bx - ax) * t, ay + (by - ay) * t])));
                    }
                }
                if !subpath.closed {
                    let a = subpath.points[count - 1];
                    points.push(to_units(map_doc([
                        f64::from(a[0]) / 256.0,
                        f64::from(a[1]) / 256.0,
                    ])));
                }
            }
            VectorSubpath {
                closed: subpath.closed,
                operation: subpath.operation,
                fill_rule: subpath.fill_rule,
                points,
            }
        })
        .collect();
    Some(subpaths)
}

fn preview_rect(area: &QRect, level: u32) -> Option<(PsdRect, u64)> {
    if level > 20 {
        return None;
    }
    let scale = 1_i32.checked_shl(level)?;
    let (x, y, w, h) = (area.x(), area.y(), area.width(), area.height());
    if w <= 0 || h <= 0 || x % scale != 0 || y % scale != 0 || w % scale != 0 || h % scale != 0 {
        return None;
    }
    let work = u64::try_from(w).ok()?.checked_mul(u64::try_from(h).ok()?)?;
    if work > PREVIEW_WORK_PIXELS {
        return None;
    }
    let (w, h) = (w / scale, h / scale);
    let pixels = u64::try_from(w).ok()?.checked_mul(u64::try_from(h).ok()?)?;
    if pixels > PREVIEW_PIXELS {
        return None;
    }
    let rect = PsdRect {
        left: x / scale,
        top: y / scale,
        right: (x / scale).checked_add(w)?,
        bottom: (y / scale).checked_add(h)?,
    };
    Some((rect, pixels))
}

fn preview_level(
    doc: &Document,
    solo_path: Option<&str>,
    rect: PsdRect,
    level: usize,
) -> Option<pictura_render::PyramidLevel> {
    if let Some(path) = solo_path {
        let mask = pictura_render::resolve_path(doc, path)?.mask.as_ref()?;
        let source = |region| mask_region_plane(mask, region);
        Some(pictura_render::region_level(
            &source,
            (doc.width, doc.height),
            rect,
            level,
        ))
    } else {
        Some(pictura_render::composite_region_level(
            doc,
            rect,
            level,
            &|chunk| pictura_codec::buffer_to_srgb(doc, &chunk).into_owned(),
        ))
    }
}

fn prepare_workspace_preview(view: &PictureView, session: &mut PuppetWarpSession) -> Option<()> {
    if !puppet_warp_current(view, session) {
        return None;
    }
    if session.preview.is_none() {
        let snap = session.snapshot.as_ref()?;
        let mesh = session.mesh.as_ref()?;
        if mesh.is_identity() {
            return None;
        }
        let mut doc = view.rust().session.doc.as_ref()?.clone();
        let held = match snap.binding.kind {
            TargetKind::Color | TargetKind::RasterMask => {
                let (rect, result, linked_result, held) = raster_replacement(snap, mesh)?;
                let layer = pictura_render::resolve_path_mut(&mut doc, &snap.binding.path)?;
                if snap.binding.kind == TargetKind::RasterMask {
                    replace_mask(layer, rect, &result);
                } else {
                    replace_color(
                        layer,
                        rect,
                        &result,
                        linked_result.as_ref(),
                        snap.binding.linked_mask_default,
                    );
                }
                held
            }
            TargetKind::VectorMask => {
                let subpaths = warped_subpaths(snap.vector.as_ref()?, snap.binding.rect, mesh)?;
                let (width, height) = (doc.width, doc.height);
                let layer = pictura_render::resolve_path_mut(&mut doc, &snap.binding.path)?;
                if !replace_vector(layer, subpaths, width, height) {
                    return None;
                }
                governor()
                    .reserve(4096, "Puppet Warp vector preview")
                    .ok()?
            }
            TargetKind::SmartObject => {
                let spec = session.spec.as_ref()?;
                let (width, height) = snap.size();
                let filter = smart_filter(width, height, spec)?;
                if !pictura_render::apply_smart_filter(&mut doc, &snap.binding.path, filter, None) {
                    return None;
                }
                governor()
                    .reserve(4096, "Puppet Warp Smart Filter preview")
                    .ok()?
            }
        };
        session.preview = Some(Preview { doc, _memory: held });
    }
    Some(())
}

// [0] means the visible viewport is required, [] means refusal, and
// [1, left, top, right, bottom, ...] contains old and new influence bounds.
pub fn puppet_warp_workspace_damage(
    view: &PictureView,
    session: &mut PuppetWarpSession,
) -> Vec<i32> {
    if prepare_workspace_preview(view, session).is_none() {
        return Vec::new();
    }
    let Some(snap) = session.snapshot.as_ref() else {
        return Vec::new();
    };
    let Some(before) = view.rust().session.doc.as_ref() else {
        return Vec::new();
    };
    let Some(after) = session.preview.as_ref().map(|preview| &preview.doc) else {
        return Vec::new();
    };
    if view.rust().mask_solo_active() {
        return vec![0];
    }
    if matches!(
        snap.binding.kind,
        TargetKind::VectorMask | TargetKind::SmartObject
    ) {
        return vec![0];
    }
    let path = &snap.binding.path;
    let Some([old, new]) = workspace_damage_bounds(before, after, path) else {
        return vec![0];
    };
    vec![
        1, old.left, old.top, old.right, old.bottom, new.left, new.top, new.right, new.bottom,
    ]
}

fn workspace_damage_bounds(
    before: &Document,
    after: &Document,
    path: &str,
) -> Option<[PsdRect; 2]> {
    // Nested groups, adjustments, and other styled layers may propagate changes
    // beyond a leaf's local reach; keep those cases on the viewport fallback.
    if path.contains('/')
        || before.layers.iter().enumerate().any(|(index, layer)| {
            index.to_string() != path
                && (layer.is_group() || layer.has_adjustment_content() || layer_has_effects(layer))
        })
    {
        return None;
    }
    Some([
        pictura_render::damage::influence(before, path)?,
        pictura_render::damage::influence(after, path)?,
    ])
}

pub fn puppet_warp_workspace_preview(
    view: &PictureView,
    session: &mut PuppetWarpSession,
    area: &QRect,
    level: u32,
) -> QImage {
    let mut render = || -> Option<QImage> {
        let (rect, pixels) = preview_rect(area, level)?;
        let _output = governor()
            .reserve(pixels.checked_mul(8)?, "Puppet Warp viewport")
            .ok()?;
        prepare_workspace_preview(view, session)?;
        let doc = &session.preview.as_ref()?.doc;
        let solo_path = if view.rust().mask_solo_active() {
            view.rust().layers.solo().as_deref()
        } else {
            None
        };
        let frame = preview_level(doc, solo_path, rect, level as usize)?;
        Some(level_display_image(&frame))
    };
    render().unwrap_or_default()
}

pub fn puppet_warp_workspace_mask_overlay(
    view: &PictureView,
    session: &PuppetWarpSession,
    max_side: i32,
) -> QImage {
    let make = || {
        if !puppet_warp_current(view, session) {
            return None;
        }
        let rust = view.rust();
        let path = rust.layers.overlay().as_deref()?;
        let doc = &session.preview.as_ref()?.doc;
        let (width, height, rgba) = overlay_rgba(
            doc,
            path,
            rust.mask_display.options(),
            max_side.max(1) as u32,
        )?;
        Some(rgba_image(rgba, width as i32, height as i32))
    };
    make().unwrap_or_default()
}

pub fn puppet_warp_commit(mut view: Pin<&mut PictureView>, session: &PuppetWarpSession) -> bool {
    let (Some(snap), Some(mesh)) = (&session.snapshot, &session.mesh) else {
        return false;
    };
    view.as_mut().settle_pending_composite();
    let valid = |rust: &PictureViewRust| {
        target::target(rust).is_some_and(|(binding, _)| binding == snap.binding)
    };
    if std::ptr::from_ref(&*view).addr() != snap.owner || !valid(view.rust()) {
        return false;
    }
    if mesh.is_identity() {
        return true;
    }
    match snap.binding.kind {
        TargetKind::Color | TargetKind::RasterMask => {
            let Some((rect, result, linked_result, _held)) = raster_replacement(snap, mesh) else {
                return false;
            };
            if rect == snap.binding.rect && unchanged(snap, &result, linked_result.as_ref()) {
                return true;
            }
            let outcome = view.edit("Puppet Warp", |rust| {
                if !valid(rust) {
                    return Edit::None;
                }
                let Some(doc) = rust.session.doc.as_ref() else {
                    return Edit::None;
                };
                let damage = Edit::mask_change(doc, &snap.binding.path);
                let Some(layer) = rust
                    .session
                    .doc
                    .as_mut()
                    .and_then(|doc| pictura_render::resolve_path_mut(doc, &snap.binding.path))
                else {
                    return Edit::None;
                };
                if snap.binding.kind == TargetKind::RasterMask {
                    replace_mask(layer, rect, &result);
                } else {
                    replace_color(
                        layer,
                        rect,
                        &result,
                        linked_result.as_ref(),
                        snap.binding.linked_mask_default,
                    );
                }
                let mask = snap.binding.mask_default.is_some();
                let effects = layer_has_effects(layer)
                    || ((mask || snap.linked_mask.is_some())
                        && layer.mask.as_ref().is_some_and(|m| m.feather() > 0.0));
                rust.session.last_transform = None;
                if effects {
                    damage
                } else {
                    Edit::regions(vec![snap.binding.rect, rect], true)
                }
            });
            !matches!(outcome, Edit::None)
        }
        TargetKind::VectorMask => {
            let Some(vector) = snap.vector.as_ref() else {
                return false;
            };
            let Some(subpaths) = warped_subpaths(vector, snap.binding.rect, mesh) else {
                return false;
            };
            if snap
                .vector
                .as_ref()
                .is_some_and(|vector| vector.subpaths == subpaths)
            {
                return true;
            }
            let outcome = view.edit("Puppet Warp", |rust| {
                if !valid(rust) {
                    return Edit::None;
                }
                let Some(doc) = rust.session.doc.as_ref() else {
                    return Edit::None;
                };
                let damage = Edit::changing_layers(doc, vec![snap.binding.path.clone()], true);
                let (width, height) = (doc.width, doc.height);
                let Some(layer) = rust
                    .session
                    .doc
                    .as_mut()
                    .and_then(|doc| pictura_render::resolve_path_mut(doc, &snap.binding.path))
                else {
                    return Edit::None;
                };
                if !replace_vector(layer, subpaths.clone(), width, height) {
                    return Edit::None;
                }
                rust.session.last_transform = None;
                damage
            });
            !matches!(outcome, Edit::None)
        }
        TargetKind::SmartObject => {
            let Some(spec) = session.spec.as_ref() else {
                return false;
            };
            let (width, height) = snap.size();
            let Some(filter) = smart_filter(width, height, spec) else {
                return false;
            };
            let outcome = view.edit("Puppet Warp", |rust| {
                if !valid(rust) {
                    return Edit::None;
                }
                let Some(doc) = rust.session.doc.as_mut() else {
                    return Edit::None;
                };
                if !pictura_render::apply_smart_filter(
                    doc,
                    &snap.binding.path,
                    filter.clone(),
                    None,
                ) {
                    return Edit::None;
                }
                rust.session.last_transform = None;
                Edit::layer(&snap.binding.path, true)
            });
            !matches!(outcome, Edit::None)
        }
    }
}

/// The applied session as an Action step's params (JSON), or empty when the
/// session has no solved mesh.
pub fn puppet_warp_record(session: &PuppetWarpSession) -> QString {
    let encoded = session
        .snapshot
        .as_ref()
        .zip(session.spec.as_ref())
        .and_then(|(snap, spec)| replay::encode(spec, snap.size()));
    QString::from(
        encoded
            .map_or_else(String::new, |value| value.to_string())
            .as_str(),
    )
}

/// A recorded step's options and pins for this session's target:
/// `[mode, density, expansion, pins…]` with pins packed as for
/// `puppet_warp_configure`, or empty when the params cannot apply.
pub fn puppet_warp_seed(session: &PuppetWarpSession, params: &QString) -> Vec<f64> {
    let Some(snap) = session.snapshot.as_ref() else {
        return Vec::new();
    };
    let Ok(value) = serde_json::from_str(&params.to_string()) else {
        return Vec::new();
    };
    replay::decode(&value, snap.size()).map_or_else(
        |_| Vec::new(),
        |decoded| {
            let mut out = vec![
                f64::from(decoded.mode),
                f64::from(decoded.density),
                f64::from(decoded.expansion),
            ];
            out.extend(decoded.pins);
            out
        },
    )
}

/// Apply a recorded step to the current target without the workspace.
/// Returns empty on success, otherwise the reason nothing changed.
pub fn puppet_warp_replay(mut view: Pin<&mut PictureView>, params: &QString) -> QString {
    QString::from(replay::apply(view.as_mut(), &params.to_string()).as_str())
}

fn unchanged(snap: &Snapshot, result: &Pixels, linked: Option<&PixelBuffer<u8>>) -> bool {
    let Some(original) = snap.pixels.as_ref() else {
        return false;
    };
    if !same_pixels(original, result) {
        return false;
    }
    match (linked, snap.linked_mask.as_ref()) {
        (Some(result), Some(original)) => result.data == original.data,
        (None, None) => true,
        _ => false,
    }
}

fn same_pixels(a: &Pixels, b: &Pixels) -> bool {
    match (a, b) {
        (Pixels::Eight { buffer: a, .. }, Pixels::Eight { buffer: b, .. }) => a == b,
        (Pixels::Sixteen { buffer: a, .. }, Pixels::Sixteen { buffer: b, .. }) => a == b,
        (Pixels::ThirtyTwo { buffer: a, .. }, Pixels::ThirtyTwo { buffer: b, .. }) => a == b,
        _ => false,
    }
}
