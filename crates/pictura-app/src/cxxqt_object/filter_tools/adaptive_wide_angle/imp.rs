use super::worker::{Output, RenderRequest, Scheduler, Surface, Task};
use super::*;

use std::collections::VecDeque;
use std::sync::{Arc, Mutex};

use cxx_qt::CxxQtType;
use cxx_qt_lib::{QImage, QImageFormat, QString};
use pictura_codec::Exif;
use pictura_filters::{
    awa_two_to_one, AwaConstraint, AwaCorrection, AwaOrientation, AwaParams, AwaSource, AwaWarp,
};

use super::super::super::helpers::active_pixel_layer;
use super::super::document_supported;
use super::super::lens_correction::matched_profile;

mod editing;
pub(in crate::cxxqt_object) use editing::*;

/// The kind's slot count: Correction, Scale, Focal Length, Crop Factor, the
/// offset, the kept constraint set, then Auto's profile id and distortion.
const SLOTS: usize = 14;
/// Correction's slot value for Auto.
const AUTO: i32 = 3;

/// Focal Length × Crop Factor (the 35 mm equivalent) stays in this range, so
/// the Focal Length field's own range follows Crop Factor, as CS6's does:
/// 4.05–121.41 mm at the opening crop of 0.57, 23.1–692.0 at 0.10. Read off
/// CS6 captures.
pub(super) const EQUIVALENT_RANGE: (f64, f64) = (4.05 * 0.57, 121.41 * 0.57);
pub(in crate::cxxqt_object) const CROP_RANGE: (f64, f64) = (0.1, 10.0);

/// The Focal Length field's range at `crop`.
pub(in crate::cxxqt_object) fn focal_range(crop: f64) -> (f64, f64) {
    let crop = crop.clamp(CROP_RANGE.0, CROP_RANGE.1);
    (EQUIVALENT_RANGE.0 / crop, EQUIVALENT_RANGE.1 / crop)
}

/// ponytail: the eight most recent constraint sets stay in memory for the
/// process; a Last Filter that names an older one is refused.
pub(super) const KEPT: usize = 8;

pub(super) struct Store {
    next: u32,
    sets: VecDeque<(u32, Arc<Vec<AwaConstraint>>)>,
}

pub(super) static STORE: Mutex<Store> = Mutex::new(Store {
    next: 1,
    sets: VecDeque::new(),
});

pub(super) fn store() -> std::sync::MutexGuard<'static, Store> {
    STORE.lock().unwrap_or_else(|e| e.into_inner())
}

pub(super) fn register(set: Arc<Vec<AwaConstraint>>) -> u32 {
    let mut store = store();
    let id = store.next;
    store.next = store.next.wrapping_add(1).max(1);
    if store.sets.len() == KEPT {
        store.sets.pop_front();
    }
    store.sets.push_back((id, set));
    id
}

/// The constraint set `id` names. Id 0 is no constraints; an id no longer
/// kept is `None`.
pub(in crate::cxxqt_object) fn awa_constraints(id: u32) -> Option<Arc<Vec<AwaConstraint>>> {
    if id == 0 {
        return Some(Arc::default());
    }
    store()
        .sets
        .iter()
        .find(|(kept, _)| *kept == id)
        .map(|(_, set)| set.clone())
}

/// The correction a slot value names; Auto (3) is a Perspective lens with
/// the profile's distortion.
pub(in crate::cxxqt_object) fn awa_correction(value: f64) -> AwaCorrection {
    match value.round() as i64 {
        1 | 3 => AwaCorrection::Perspective,
        2 => AwaCorrection::FullSpherical,
        _ => AwaCorrection::Fisheye,
    }
}

pub(super) fn correction_index(c: AwaCorrection) -> f64 {
    match c {
        AwaCorrection::Fisheye => 0.0,
        AwaCorrection::Perspective => 1.0,
        AwaCorrection::FullSpherical => 2.0,
    }
}

/// The dialog's Focal Length and Crop Factor for EXIF FocalLength and
/// FocalLengthIn35mmFilm (crop 1 without it); an equivalent past the range
/// is clamped to it.
pub(super) fn lens_from_exif(exif: &Exif) -> Option<[f64; 2]> {
    let focal = exif.get(0x920a)?.as_f64().filter(|f| *f > 0.0)?;
    let equivalent = exif
        .get(0xa405)
        .and_then(|v| v.as_f64())
        .filter(|f| *f > 0.0)
        .unwrap_or(focal);
    let round = |v: f64| (v * 100.0).round() / 100.0;
    let crop = round((equivalent / focal).clamp(CROP_RANGE.0, CROP_RANGE.1));
    let (low, high) = focal_range(crop);
    Some([round(focal.clamp(low, high)), crop])
}

pub(in crate::cxxqt_object::filter_tools) fn exif_text(exif: &Exif, tags: &[u16]) -> String {
    tags.iter()
        .filter_map(|&t| exif.get(t).map(|v| v.display().trim().to_string()))
        .filter(|s| !s.is_empty())
        .collect::<Vec<_>>()
        .join(" ")
}

/// The lens profile Auto corrects with: its id, name, and the radial
/// distortion of the sub-profile nearest the shot.
#[derive(Debug, Clone, PartialEq)]
pub(super) struct AutoLens {
    id: i32,
    name: String,
    distortion: [f64; 6],
}

pub(super) struct Session {
    w: f64,
    h: f64,
    source: Arc<Mutex<super::worker::WorkspaceSource>>,
    params: AwaParams,
    displayed_params: AwaParams,
    warp: Option<Arc<AwaWarp>>,
    candidate: Option<(u64, Arc<AwaWarp>, AwaParams)>,
    pending_display: Option<(u64, u64, Arc<AwaWarp>, AwaParams)>,
    generation: u64,
    displayed_generation: u64,
    displayed_view_id: u64,
    next_request: u64,
    wanted_view: Option<RenderSpec>,
    wanted_detail: Option<RenderSpec>,
    ready_view: Option<Frame>,
    ready_detail: Option<Frame>,
    wanted_hit: Option<u64>,
    ready_hit: Option<(u64, Result<Option<[f64; 2]>, ()>)>,
    wanted_selection: Option<u64>,
    ready_selection: Option<(u64, Result<Option<(usize, i32)>, ()>)>,
    displayed_mesh: Vec<f64>,
    displayed_geometry: Vec<f64>,
    scheduler: Scheduler,
    exif_lens: Option<[f64; 2]>,
    camera: String,
    lens: String,
    /// The installed profile the EXIF matched, if any.
    auto: Option<AutoLens>,
    /// Correction is Auto: `params` is Perspective with the profile's (or
    /// the loaded slots') distortion.
    auto_on: bool,
}

#[derive(Clone, Copy)]
struct RenderSpec {
    id: u64,
    surface: Surface,
    origin: [f64; 2],
    zoom: f64,
    width: usize,
    height: usize,
    preview: bool,
    show_mesh: bool,
}

struct Frame {
    generation: u64,
    id: u64,
    width: usize,
    height: usize,
    bytes: Vec<u8>,
    mesh: Vec<f64>,
    geometry: Vec<f64>,
}

impl Session {
    fn resolve(&mut self) {
        self.generation = self.generation.wrapping_add(1).max(1);
        self.candidate = None;
        self.pending_display = None;
        self.ready_view = None;
        self.ready_detail = None;
        self.scheduler.solve(
            self.generation,
            self.params.clone(),
            self.w as u32,
            self.h as u32,
        );
    }

    fn queue(&mut self, spec: RenderSpec) {
        let Some((generation, warp, params)) = &self.candidate else {
            return;
        };
        if *generation != self.generation {
            return;
        }
        if spec.surface == Surface::Detail
            && (self.displayed_generation != *generation
                || !self
                    .wanted_view
                    .is_some_and(|view| view.id == self.displayed_view_id))
        {
            return;
        }
        self.scheduler.render(RenderRequest {
            generation: *generation,
            id: spec.id,
            surface: spec.surface,
            source: self.source.clone(),
            warp: spec.preview.then(|| warp.clone()),
            mesh_warp: spec.show_mesh.then(|| warp.clone()),
            mesh_preview: spec.preview,
            geometry_warp: warp.clone(),
            geometry_params: params.clone(),
            origin: spec.origin,
            zoom: spec.zoom,
            width: spec.width,
            height: spec.height,
        });
    }

    fn poll(&mut self) {
        match self.scheduler.poll() {
            Some(Output::Solved {
                generation,
                warp,
                params,
            }) if generation == self.generation => {
                self.candidate = Some((generation, Arc::new(warp), params));
                if let Some(spec) = self.wanted_view {
                    self.queue(spec);
                }
            }
            Some(Output::Rendered {
                generation,
                id,
                surface,
                width,
                height,
                bytes,
                mesh,
                geometry,
            }) if generation == self.generation => {
                let wanted = match surface {
                    Surface::Viewport => self.wanted_view,
                    Surface::Detail => self.wanted_detail,
                };
                if wanted.is_some_and(|wanted| wanted.id == id) {
                    let frame = Some(Frame {
                        generation,
                        id,
                        width,
                        height,
                        bytes,
                        mesh,
                        geometry,
                    });
                    match surface {
                        Surface::Viewport => self.ready_view = frame,
                        Surface::Detail => self.ready_detail = frame,
                    }
                }
            }
            Some(Output::Hit {
                generation,
                viewport_id,
                id,
                point,
            }) if generation == self.displayed_generation
                && viewport_id == self.displayed_view_id
                && self.wanted_hit == Some(id) =>
            {
                self.ready_hit = Some((
                    id,
                    Ok(point.filter(|p| {
                        (0.0..=self.w).contains(&p[0]) && (0.0..=self.h).contains(&p[1])
                    })),
                ));
            }
            Some(Output::HitFailed {
                generation,
                viewport_id,
                id,
            }) if generation == self.displayed_generation
                && viewport_id == self.displayed_view_id
                && self.wanted_hit == Some(id) =>
            {
                self.ready_hit = Some((id, Err(())));
            }
            Some(Output::Selection {
                generation,
                viewport_id,
                id,
                selection,
            }) if generation == self.displayed_generation
                && viewport_id == self.displayed_view_id
                && self.wanted_selection == Some(id) =>
            {
                self.ready_selection = Some((id, Ok(selection)));
            }
            Some(Output::SelectionFailed {
                generation,
                viewport_id,
                id,
            }) if generation == self.displayed_generation
                && viewport_id == self.displayed_view_id
                && self.wanted_selection == Some(id) =>
            {
                self.ready_selection = Some((id, Err(())));
            }
            _ => {}
        }
    }

    fn request_hit(&mut self, point: [f64; 2], preview: bool) -> u64 {
        let Some(warp) = &self.warp else {
            return 0;
        };
        self.next_request = self.next_request.wrapping_add(1).max(1);
        let id = self.next_request;
        self.wanted_hit = Some(id);
        self.ready_hit = None;
        self.wanted_selection = None;
        self.ready_selection = None;
        if preview {
            self.scheduler.hit(
                self.displayed_generation,
                self.displayed_view_id,
                id,
                warp.clone(),
                point,
            );
        } else {
            self.ready_hit = Some((
                id,
                Ok(
                    ((0.0..=self.w).contains(&point[0]) && (0.0..=self.h).contains(&point[1]))
                        .then_some(point),
                ),
            ));
        }
        id
    }

    #[allow(clippy::too_many_arguments)]
    fn request_selection(
        &mut self,
        point: [f64; 2],
        preview: bool,
        selected: i32,
        show: bool,
        path_tolerance: f64,
        handle_tolerance: f64,
    ) -> u64 {
        let Some(warp) = &self.warp else {
            return 0;
        };
        self.next_request = self.next_request.wrapping_add(1).max(1);
        let id = self.next_request;
        self.wanted_selection = Some(id);
        self.ready_selection = None;
        self.wanted_hit = None;
        self.ready_hit = None;
        self.scheduler.selection(Task::Selection {
            generation: self.displayed_generation,
            viewport_id: self.displayed_view_id,
            id,
            warp: warp.clone(),
            params: self.displayed_params.clone(),
            point,
            preview,
            selected: usize::try_from(selected).ok(),
            show,
            path_tolerance,
            handle_tolerance,
        });
        id
    }

    fn selection_status(&self, id: u64) -> i32 {
        if id == 0 || self.wanted_selection != Some(id) {
            return -2;
        }
        match self.ready_selection.as_ref() {
            Some((ready, Ok(Some(_)))) if *ready == id => 1,
            Some((ready, Ok(None))) if *ready == id => 2,
            Some((ready, Err(()))) if *ready == id => -1,
            _ => 0,
        }
    }

    fn hit_status(&self, id: u64) -> i32 {
        if id == 0 || self.wanted_hit != Some(id) {
            return -2;
        }
        match self.ready_hit.as_ref() {
            Some((ready, Ok(Some(_)))) if *ready == id => 1,
            Some((ready, Ok(None))) if *ready == id => 2,
            Some((ready, Err(()))) if *ready == id => -1,
            _ => 0,
        }
    }

    fn request_render(
        &mut self,
        surface: Surface,
        origin: [f64; 2],
        zoom: f64,
        width: usize,
        height: usize,
        preview: bool,
        show_mesh: bool,
    ) {
        self.next_request = self.next_request.wrapping_add(1).max(1);
        let spec = RenderSpec {
            id: self.next_request,
            surface,
            origin,
            zoom,
            width,
            height,
            preview,
            show_mesh,
        };
        match surface {
            Surface::Viewport => {
                self.wanted_view = Some(spec);
                self.ready_view = None;
                self.pending_display = None;
                self.wanted_detail = None;
                self.ready_detail = None;
            }
            Surface::Detail => {
                self.wanted_detail = Some(spec);
                self.ready_detail = None;
            }
        }
        self.queue(spec);
    }

    fn take_render(&mut self, surface: Surface) -> Option<Frame> {
        let mut frame = match surface {
            Surface::Viewport => self.ready_view.take(),
            Surface::Detail => self.ready_detail.take(),
        }?;
        if frame.generation != self.generation {
            return None;
        }
        if surface == Surface::Detail
            && (frame.generation != self.displayed_generation
                || !self
                    .wanted_view
                    .is_some_and(|view| view.id == self.displayed_view_id))
        {
            return None;
        }
        if surface == Surface::Viewport {
            let (generation, warp, params) = self.candidate.as_ref()?;
            if *generation != frame.generation {
                return None;
            }
            self.pending_display = Some((*generation, frame.id, warp.clone(), params.clone()));
            self.displayed_mesh = std::mem::take(&mut frame.mesh);
            self.displayed_geometry = std::mem::take(&mut frame.geometry);
        }
        Some(frame)
    }

    fn present(&mut self) -> bool {
        let Some((generation, id, warp, params)) = self.pending_display.take() else {
            return false;
        };
        if generation != self.generation || !self.wanted_view.is_some_and(|view| view.id == id) {
            return false;
        }
        self.warp = Some(warp);
        self.displayed_params = params;
        self.displayed_generation = generation;
        self.displayed_view_id = id;
        self.wanted_hit = None;
        self.ready_hit = None;
        self.wanted_selection = None;
        self.ready_selection = None;
        if let Some(spec) = self.wanted_detail {
            self.queue(spec);
        }
        true
    }

    fn constraints(&mut self) -> &mut Vec<AwaConstraint> {
        Arc::make_mut(&mut self.params.constraints)
    }

    fn fraction(&self, x: f64, y: f64) -> [f64; 2] {
        [x / self.w, y / self.h]
    }

    fn display(&self, p: [f64; 2], preview: bool) -> [f64; 2] {
        if preview {
            self.warp.as_ref().map_or(p, |warp| warp.forward(p))
        } else {
            p
        }
    }
}

pub(super) static SESSION: Mutex<Option<Session>> = Mutex::new(None);

pub(super) fn with_session<R>(default: R, f: impl FnOnce(&mut Session) -> R) -> R {
    let mut guard = SESSION.lock().unwrap_or_else(|e| e.into_inner());
    guard.as_mut().map_or(default, f)
}

pub(super) fn orientation_of(code: i32) -> AwaOrientation {
    match code {
        1 => AwaOrientation::Horizontal,
        2 => AwaOrientation::Vertical,
        _ => AwaOrientation::Unfixed,
    }
}

pub(super) fn awa_begin(view: &PictureView) -> bool {
    let rust = view.rust();
    if crate::cxxqt_object::helpers::mask_editing(rust) {
        return false;
    }
    let Some(doc) = rust.session.doc.as_ref().filter(|d| document_supported(d)) else {
        return false;
    };
    let Some(layer) = active_pixel_layer(doc, rust.layer_target.single()) else {
        return false;
    };
    let (w, h) = (layer.rect.width(), layer.rect.height());
    if w <= 0 || h <= 0 {
        return false;
    }
    let source = if layer
        .smart_object()
        .is_some_and(|so| so.kind == pictura_core::SmartObjectKind::Embedded)
    {
        let path = rust.layer_target.single().unwrap_or_default();
        let upto = rust
            .smart_filter_edit
            .as_ref()
            .filter(|(p, _)| p == path)
            .map_or(usize::MAX, |(_, i)| *i);
        super::worker::WorkspaceSource::Smart {
            doc: Box::new(doc.clone()),
            path: path.into(),
            upto,
            width: w as u32,
            height: h as u32,
        }
    } else {
        let Some(source) = layer_source(layer, w, h) else {
            return false;
        };
        super::worker::WorkspaceSource::Ready(Arc::new(source))
    };
    let exif = pictura_codec::read_metadata(doc).exif;
    let exif_lens = lens_from_exif(&exif);
    let auto = matched_profile(&exif).and_then(|(profile, model)| {
        let distortion: [f64; 6] = model.distortion;
        (distortion != [0.0; 6]).then(|| AutoLens {
            id: profile.id(),
            name: profile.name.clone(),
            distortion,
        })
    });
    let mut params = AwaParams::default();
    if let Some([focal, crop]) = exif_lens {
        params.focal_length = focal;
        params.crop_factor = crop;
    }
    if let Some(auto) = &auto {
        params.correction = AwaCorrection::Perspective;
        params.distortion = auto.distortion;
    }
    let mut session = Session {
        w: f64::from(w),
        h: f64::from(h),
        source: Arc::new(Mutex::new(source)),
        displayed_params: params.clone(),
        params,
        warp: None,
        candidate: None,
        pending_display: None,
        generation: 0,
        displayed_generation: 0,
        displayed_view_id: 0,
        next_request: 0,
        wanted_view: None,
        wanted_detail: None,
        ready_view: None,
        ready_detail: None,
        wanted_hit: None,
        ready_hit: None,
        wanted_selection: None,
        ready_selection: None,
        displayed_mesh: Vec::new(),
        displayed_geometry: Vec::new(),
        scheduler: Scheduler::default(),
        exif_lens,
        camera: exif_text(&exif, &[0x010f, 0x0110]),
        lens: exif_text(&exif, &[0xa434]),
        auto_on: auto.is_some(),
        auto,
    };
    session.resolve();
    *SESSION.lock().unwrap_or_else(|e| e.into_inner()) = Some(session);
    true
}

/// A pixel layer's planes as the session's source; `None` without a colour
/// plane of the layer's size.
fn layer_source(layer: &pictura_core::Layer, w: i32, h: i32) -> Option<AwaSource> {
    let plane = w as usize * h as usize;
    // Planes are shared, not copied: the modal dialog never edits the layer.
    let channel = |id: i16| {
        layer
            .channels()
            .iter()
            .find(|c| c.id == id && c.data.len() == plane)
            .map(|c| c.data.clone())
    };
    let c0 = channel(0)?;
    let color = [
        c0.clone(),
        channel(1).unwrap_or_else(|| c0.clone()),
        channel(2).unwrap_or(c0),
    ];
    Some(AwaSource::new(w as u32, h as u32, color, channel(-1)))
}

pub(super) fn awa_geometry() -> Vec<i32> {
    with_session(Vec::new(), |s| vec![s.w as i32, s.h as i32])
}

pub(super) fn awa_full_spherical_allowed() -> bool {
    with_session(false, |s| awa_two_to_one(s.w as u32, s.h as u32))
}

pub(super) fn awa_lens_settings() -> Vec<f64> {
    with_session(Vec::new(), |s| {
        vec![s.params.focal_length, s.params.crop_factor]
    })
}

pub(super) fn awa_focal_range(crop: f64) -> Vec<f64> {
    let (low, high) = focal_range(crop);
    vec![low, high]
}

pub(super) fn awa_exif_lens() -> Vec<f64> {
    with_session(Vec::new(), |s| {
        s.exif_lens.map(Vec::from).unwrap_or_default()
    })
}

pub(super) fn awa_camera_model() -> QString {
    with_session(QString::default(), |s| QString::from(s.camera.as_str()))
}

pub(super) fn awa_lens_model() -> QString {
    with_session(QString::default(), |s| QString::from(s.lens.as_str()))
}

pub(super) fn awa_auto_profile() -> QString {
    with_session(QString::default(), |s| {
        s.auto
            .as_ref()
            .map_or_else(QString::default, |a| QString::from(a.name.as_str()))
    })
}

pub(super) fn awa_auto_available() -> bool {
    with_session(false, |s| s.auto.is_some())
}

pub(super) fn awa_set_lens(correction: i32, scale: f64, focal: f64, crop: f64) {
    with_session((), |s| {
        s.auto_on = correction == AUTO && s.auto.is_some();
        s.params.correction = awa_correction(f64::from(correction));
        s.params.distortion = match &s.auto {
            Some(auto) if s.auto_on => auto.distortion,
            _ => [0.0; 6],
        };
        s.params.scale = scale / 100.0;
        s.params.focal_length = focal;
        s.params.crop_factor = crop;
        s.resolve();
    });
}

pub(super) fn awa_set_offset(x: f64, y: f64) {
    with_session((), |s| {
        s.params.offset = [x / s.w, y / s.h];
        s.resolve();
    });
}

pub(super) fn awa_offset() -> Vec<f64> {
    with_session(Vec::new(), |s| {
        vec![s.params.offset[0] * s.w, s.params.offset[1] * s.h]
    })
}

pub(super) fn awa_add_line(ax: f64, ay: f64, bx: f64, by: f64, orientation: i32) -> i32 {
    with_session(-1, |s| {
        let points = vec![s.fraction(ax, ay), s.fraction(bx, by)];
        let constraints = s.constraints();
        constraints.push(AwaConstraint {
            points,
            polygon: false,
            orientation: orientation_of(orientation),
        });
        let index = constraints.len() as i32 - 1;
        s.resolve();
        index
    })
}

pub(super) fn awa_add_polygon(points: &[f64]) -> i32 {
    if points.len() < 6 {
        return -1;
    }
    with_session(-1, |s| {
        let points = points
            .as_chunks::<2>()
            .0
            .iter()
            .map(|[x, y]| s.fraction(*x, *y))
            .collect();
        let constraints = s.constraints();
        constraints.push(AwaConstraint {
            points,
            polygon: true,
            orientation: AwaOrientation::Unfixed,
        });
        let index = constraints.len() as i32 - 1;
        s.resolve();
        index
    })
}

pub(super) fn awa_set_orientation(index: i32, orientation: i32) -> bool {
    with_session(false, |s| {
        let Ok(i) = usize::try_from(index) else {
            return false;
        };
        if i >= s.params.constraints.len() || s.params.constraints[i].polygon {
            return false;
        }
        let next = if orientation == 3 {
            let Some(warp) = &s.warp else {
                return false;
            };
            let Some(path) = warp.constraint_paths(i, true).into_iter().next() else {
                return false;
            };
            let (a, b) = (path[0], path[path.len() - 1]);
            AwaOrientation::Fixed((b[1] - a[1]).atan2(b[0] - a[0]))
        } else {
            orientation_of(orientation)
        };
        s.constraints()[i].orientation = next;
        s.resolve();
        true
    })
}

pub(super) fn awa_move_point(index: i32, point: i32, x: f64, y: f64) -> bool {
    with_session(false, |s| {
        let p = s.fraction(x, y);
        let (Ok(i), Ok(k)) = (usize::try_from(index), usize::try_from(point)) else {
            return false;
        };
        let Some(slot) = s.constraints().get_mut(i).and_then(|c| c.points.get_mut(k)) else {
            return false;
        };
        *slot = p;
        s.resolve();
        true
    })
}

pub(super) fn awa_remove(index: i32) -> bool {
    with_session(false, |s| {
        let Ok(i) = usize::try_from(index) else {
            return false;
        };
        if i >= s.params.constraints.len() {
            return false;
        }
        s.constraints().remove(i);
        s.resolve();
        true
    })
}

pub(super) fn awa_constraint_count() -> i32 {
    with_session(0, |s| s.displayed_params.constraints.len() as i32)
}

pub(super) fn awa_constraint_state(index: i32) -> i32 {
    with_session(-1, |s| {
        let Ok(i) = usize::try_from(index) else {
            return -1;
        };
        let Some(warp) = &s.warp else {
            return -1;
        };
        if i >= warp.constraint_count() {
            return -1;
        }
        match warp.constraint_state(i) {
            None => 4,
            Some(AwaOrientation::Unfixed) => 0,
            Some(AwaOrientation::Horizontal) => 1,
            Some(AwaOrientation::Vertical) => 2,
            Some(AwaOrientation::Fixed(_)) => 3,
        }
    })
}

pub(super) fn awa_constraint_polygon(index: i32) -> bool {
    with_session(false, |s| {
        usize::try_from(index)
            .ok()
            .and_then(|i| s.displayed_params.constraints.get(i))
            .is_some_and(|c| c.polygon)
    })
}

pub(super) fn awa_constraint_points(index: i32, preview: bool) -> Vec<f64> {
    with_session(Vec::new(), |s| {
        let Some(c) = usize::try_from(index)
            .ok()
            .and_then(|i| s.displayed_params.constraints.get(i))
        else {
            return Vec::new();
        };
        c.points
            .iter()
            .flat_map(|p| s.display([p[0] * s.w, p[1] * s.h], preview))
            .collect()
    })
}

pub(super) fn awa_arc(ax: f64, ay: f64, bx: f64, by: f64, preview: bool) -> Vec<f64> {
    with_session(Vec::new(), |s| {
        s.warp.as_ref().map_or_else(Vec::new, |warp| {
            warp.arc([ax, ay], [bx, by], preview)
                .into_iter()
                .flatten()
                .collect()
        })
    })
}

pub(super) fn awa_worker_hold_for_test(stage: i32) -> u64 {
    with_session(0, |session| session.scheduler.hold_for_test(stage))
}

pub(super) fn awa_worker_hold_reached_for_test(id: u64) -> bool {
    super::worker_hold::reached(id)
}
pub(super) fn awa_worker_hold_stopped_for_test(id: u64) -> bool {
    super::worker_hold::stopped(id)
}
pub(super) fn awa_worker_hold_release_for_test(id: u64) {
    super::worker_hold::release(id);
}

#[allow(clippy::too_many_arguments)]
pub(super) fn awa_selection_start(
    x: f64,
    y: f64,
    preview: bool,
    selected: i32,
    show: bool,
    path_tolerance: f64,
    handle_tolerance: f64,
) -> u64 {
    with_session(0, |session| {
        session.request_selection(
            [x, y],
            preview,
            selected,
            show,
            path_tolerance,
            handle_tolerance,
        )
    })
}

pub(super) fn awa_input_cancel(id: u64) {
    if id == 0 {
        return;
    }
    with_session((), |session| {
        if session.wanted_hit == Some(id) {
            session.wanted_hit = None;
            session.ready_hit = None;
        }
        if session.wanted_selection == Some(id) {
            session.wanted_selection = None;
            session.ready_selection = None;
        }
        session.scheduler.cancel_input(id);
    });
}

pub(super) fn awa_selection_status(id: u64) -> i32 {
    with_session(-2, |session| session.selection_status(id))
}

pub(super) fn awa_selection_take(id: u64) -> Vec<i32> {
    with_session(Vec::new(), |session| {
        if session.selection_status(id) <= 0 {
            return Vec::new();
        }
        session.wanted_selection = None;
        session
            .ready_selection
            .take()
            .and_then(|(_, result)| result.ok().flatten())
            .map_or_else(Vec::new, |(index, point)| vec![index as i32, point])
    })
}

pub(super) fn awa_hit_start(x: f64, y: f64, preview: bool) -> u64 {
    with_session(0, |session| session.request_hit([x, y], preview))
}

pub(super) fn awa_hit_status(id: u64) -> i32 {
    with_session(-2, |session| session.hit_status(id))
}

pub(super) fn awa_hit_take(id: u64) -> Vec<f64> {
    with_session(Vec::new(), |session| {
        if !session
            .ready_hit
            .as_ref()
            .is_some_and(|(ready, _)| *ready == id && id != 0)
        {
            return Vec::new();
        }
        session.wanted_hit = None;
        session
            .ready_hit
            .take()
            .and_then(|(_, point)| point.ok().flatten())
            .map_or_else(Vec::new, Vec::from)
    })
}

pub(super) fn awa_workspace_poll() {
    with_session((), |session| session.poll());
}

pub(super) fn awa_workspace_busy() -> bool {
    with_session(false, |session| session.scheduler.busy())
}

pub(super) fn awa_workspace_ready() -> bool {
    with_session(false, |session| {
        session.warp.is_some() && session.displayed_generation == session.generation
    })
}

pub(super) fn awa_workspace_failed() -> bool {
    with_session(false, |session| session.scheduler.failed())
}

pub(super) fn awa_workspace_reap() -> bool {
    super::worker::reap()
}

#[allow(clippy::too_many_arguments)]
pub(super) fn awa_render_start(
    surface: i32,
    x: f64,
    y: f64,
    zoom: f64,
    w: i32,
    h: i32,
    preview: bool,
    show_mesh: bool,
) -> bool {
    if w <= 0 || h <= 0 || zoom <= 0.0 {
        return false;
    }
    let surface = if surface == 0 {
        Surface::Viewport
    } else {
        Surface::Detail
    };
    with_session(false, |session| {
        if surface == Surface::Viewport && session.scheduler.failed() && session.candidate.is_none()
        {
            session.resolve();
        }
        session.request_render(
            surface,
            [x, y],
            zoom,
            w as usize,
            h as usize,
            preview,
            show_mesh,
        );
        true
    })
}

pub(super) fn awa_workspace_present() -> bool {
    with_session(false, |session| session.present())
}

pub(super) fn awa_workspace_geometry_take() -> Vec<f64> {
    with_session(Vec::new(), |session| {
        std::mem::take(&mut session.displayed_geometry)
    })
}

pub(super) fn awa_workspace_mesh_take() -> Vec<f64> {
    with_session(Vec::new(), |session| {
        std::mem::take(&mut session.displayed_mesh)
    })
}

pub(super) fn awa_render_take(surface: i32) -> QImage {
    let surface = if surface == 0 {
        Surface::Viewport
    } else {
        Surface::Detail
    };
    with_session(QImage::default(), |session| {
        let Some(frame) = session.take_render(surface) else {
            return QImage::default();
        };
        let (Ok(width), Ok(height)) = (i32::try_from(frame.width), i32::try_from(frame.height))
        else {
            return QImage::default();
        };
        // SAFETY: the worker created exactly width*height premultiplied RGBA bytes.
        unsafe {
            QImage::from_raw_bytes(
                frame.bytes,
                width,
                height,
                QImageFormat::Format_RGBA8888_Premultiplied,
            )
        }
    })
}

pub(super) fn awa_load(values: &[f64]) -> bool {
    let Ok(values) = <&[f64; SLOTS]>::try_from(values) else {
        return false;
    };
    let [code, scale, focal, crop, ox, oy, id, profile, ..] = *values;
    let Some(constraints) = awa_constraints(id as u32) else {
        return false;
    };
    let correction = awa_correction(code);
    let auto = code.round() as i32 == AUTO;
    let distortion: [f64; 6] = std::array::from_fn(|k| values[8 + k]);
    with_session(false, |s| {
        if correction == AwaCorrection::FullSpherical && !awa_two_to_one(s.w as u32, s.h as u32) {
            return false;
        }
        if auto {
            // The slots carry the profile's coefficients, so Auto reopens
            // without the profile installed; the name is kept when it is.
            let name = s
                .auto
                .as_ref()
                .filter(|a| f64::from(a.id) == profile)
                .map(|a| a.name.clone())
                .unwrap_or_default();
            s.auto = Some(AutoLens {
                id: profile as i32,
                name,
                distortion,
            });
        }
        s.auto_on = auto;
        s.params = AwaParams {
            correction,
            scale: scale / 100.0,
            focal_length: focal,
            crop_factor: crop,
            offset: [ox, oy],
            constraints,
            distortion: if auto { distortion } else { [0.0; 6] },
        };
        s.resolve();
        true
    })
}

pub(super) fn awa_finish(keep: bool) -> Vec<f64> {
    let session = SESSION.lock().unwrap_or_else(|e| e.into_inner()).take();
    match session {
        Some(s) if keep => {
            let p = &s.params;
            let id = if p.constraints.is_empty() {
                0
            } else {
                register(p.constraints.clone())
            };
            let auto = s.auto.as_ref().filter(|_| s.auto_on);
            let mut slots = vec![
                if auto.is_some() {
                    f64::from(AUTO)
                } else {
                    correction_index(p.correction)
                },
                p.scale * 100.0,
                p.focal_length,
                p.crop_factor,
                p.offset[0],
                p.offset[1],
                f64::from(id),
                auto.map_or(0.0, |a| f64::from(a.id)),
            ];
            slots.extend(auto.map_or([0.0; 6], |a| a.distortion));
            slots
        }
        _ => Vec::new(),
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use pictura_codec::parse_exif;

    /// A little-endian EXIF stream: IFD0 with Make, Model and the Exif IFD
    /// pointer; the Exif IFD with FocalLength and FocalLengthIn35mmFilm.
    fn exif(focal: u32, equivalent: u16) -> Exif {
        let mut t = b"II*\0\x08\0\0\0".to_vec();
        let entry = |t: &mut Vec<u8>, tag: u16, kind: u16, count: u32, value: u32| {
            t.extend(tag.to_le_bytes());
            t.extend(kind.to_le_bytes());
            t.extend(count.to_le_bytes());
            t.extend(value.to_le_bytes());
        };
        // IFD0 at 8: 3 entries (2 + 36 + 4 bytes) ends at 50; Make's text
        // at 50, Model's four bytes inline.
        t.extend(3u16.to_le_bytes());
        entry(&mut t, 0x010f, 2, 8, 50);
        entry(&mut t, 0x0110, 2, 4, u32::from_le_bytes(*b"X10\0"));
        entry(&mut t, 0x8769, 4, 1, 60);
        t.extend(0u32.to_le_bytes());
        t.extend(b"ACME Co\0\0\0");
        // Exif IFD at 60: 2 entries ends at 90; the rational at 90.
        t.extend(2u16.to_le_bytes());
        entry(&mut t, 0x920a, 5, 1, 90);
        entry(&mut t, 0xa405, 3, 1, u32::from(equivalent));
        t.extend(0u32.to_le_bytes());
        t.extend(focal.to_le_bytes());
        t.extend(1u32.to_le_bytes());
        parse_exif(&t)
    }

    #[test]
    fn awa_hit_status_reports_superseded_requests() {
        let params = AwaParams::default();
        let warp = Arc::new(AwaWarp::solve(&params, 16, 16));
        let source = Arc::new(Mutex::new(super::worker::WorkspaceSource::Ready(Arc::new(
            AwaSource::new(
                16,
                16,
                [
                    vec![0; 256].into(),
                    vec![0; 256].into(),
                    vec![0; 256].into(),
                ],
                None,
            ),
        ))));
        let mut session = Session {
            w: 16.0,
            h: 16.0,
            source,
            params: params.clone(),
            displayed_params: params.clone(),
            warp: Some(warp.clone()),
            candidate: Some((1, warp.clone(), params.clone())),
            pending_display: None,
            generation: 1,
            displayed_generation: 1,
            displayed_view_id: 42,
            next_request: 42,
            wanted_view: None,
            wanted_detail: None,
            ready_view: None,
            ready_detail: None,
            wanted_hit: None,
            ready_hit: None,
            wanted_selection: None,
            ready_selection: None,
            displayed_mesh: Vec::new(),
            displayed_geometry: Vec::new(),
            scheduler: Scheduler::default(),
            exif_lens: None,
            camera: String::new(),
            lens: String::new(),
            auto: None,
            auto_on: false,
        };
        let first = session.request_hit([2.0, 3.0], false);
        assert_eq!(session.hit_status(first), 1);
        let second = session.request_hit([-1.0, 3.0], false);
        assert_eq!(session.hit_status(first), -2);
        assert_eq!(session.hit_status(second), 2);
        session.request_render(Surface::Viewport, [0.0, 0.0], 1.0, 16, 16, false, false);
        let viewport_id = session.wanted_view.unwrap().id;
        session.pending_display = Some((1, viewport_id, warp, params));
        assert!(session.present());
        assert_eq!(session.hit_status(second), -2);
    }

    #[test]
    fn exif_prefills_the_lens() {
        let e = exif(10, 15);
        assert_eq!(lens_from_exif(&e), Some([10.0, 1.5]));
        // The field's range follows the crop factor.
        let (low, high) = focal_range(0.57);
        assert!((low - 4.05).abs() < 1e-9 && (high - 121.41).abs() < 1e-9);
        assert!((focal_range(0.1).1 - 692.037).abs() < 1e-9);
        assert_eq!(exif_text(&e, &[0x010f, 0x0110]), "ACME Co X10");
        // A full-frame 50 mm lens shows as it is; a 200 mm one is past the
        // range and clamped to its top.
        assert_eq!(lens_from_exif(&exif(50, 50)), Some([50.0, 1.0]));
        assert_eq!(lens_from_exif(&exif(200, 200)), Some([69.2, 1.0]));
        assert_eq!(lens_from_exif(&Exif::default()), None);
    }

    #[test]
    fn kept_sets_are_found_by_id_and_zero_is_empty() {
        assert!(awa_constraints(0).unwrap().is_empty());
        let set = Arc::new(vec![AwaConstraint {
            points: vec![[0.1, 0.1], [0.9, 0.2]],
            polygon: false,
            orientation: AwaOrientation::Horizontal,
        }]);
        let id = register(set.clone());
        assert_eq!(awa_constraints(id).unwrap(), set);
        for _ in 0..KEPT {
            register(Arc::default());
        }
        assert!(awa_constraints(id).is_none(), "the oldest set is dropped");
    }
}
