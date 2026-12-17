//! GPU (wgpu/Vulkan) compositor for the separable and non-separable blend
//! modes and the supported adjustment layers.
//!
//! `composite_gpu_region` mirrors the CPU oracle [`crate::composite_rgba`] pass for
//! pass: the same per-layer loop, mask/opacity handling, pass-through/isolated
//! group semantics, and the W3C + reference blend formulas, executed by a
//! wgpu compute shader. It is proven, not assumed — the parity test in
//! `tests/gpu_parity/` diffs it against the CPU compositor within ±1 LSB.
//!
//! # Region compositing
//!
//! [`crate::composite`] runs the same kernel over a clamped document
//! rectangle when the request asks for the GPU: the canvas, the mask, and group
//! inner canvases are region-sized, and each invocation maps a region-local
//! index to document coordinates for layer-rect and mask sampling. A layer
//! source is region-sized only when it is built on a miss; a hit binds the
//! whole-document upload kept by a previous full composite and uses its
//! document-space layout. Only the region is dispatched and read back, so the
//! output is byte-identical to the same slice of the full composite.
//! The whole-document GPU oracle is the region kernel over the whole document.
//!
//! # CPU-only modes
//!
//! Dissolve is the only CPU-only blend mode. The GPU compositor returns
//! [`GpuError::UnsupportedMode`] for a visible layer using it;
//! [`crate::composite`] then falls back to the CPU compositor. DarkerColor
//! and LighterColor *are* handled (they are per-pixel whole-RGB comparisons, not
//! triplet math), and the four non-separable modes (Hue, Saturation, Color,
//! Luminosity) run the PDF/CSS triplet math on the GPU.
//!
//! # Adjustment layers
//!
//! Invert, Posterize, Threshold, Brightness/Contrast and Hue/Saturation
//! adjustment layers are applied on the GPU at the layer's stack position. Any
//! other adjustment (or an undecodable block) returns
//! [`GpuError::UnsupportedAdjustment`]; the caller falls back to CPU.
//!
//! # Never panics on a missing GPU
//!
//! Adapter/device creation, buffer sizing beyond the device limits, and the
//! readback all return [`GpuError`] instead of unwinding. The caller keeps the
//! CPU path.
//!
//! ponytail: source samples and mask coverage are assembled on the CPU per
//! layer and uploaded as planar 8-bit bytes; the shader does the unpack, blend
//! and source-over. Move channel sampling into WGSL if upload bandwidth ever
//! shows up in a profile.

use std::fmt;
use std::sync::OnceLock;

use pictura_adjust::Adjustment;

use crate::GpuRoute;
#[cfg(test)]
use pictura_core::Layer;
use pictura_core::{
    BitDepth, BlendMode, Channel, ColorLabel, ColorMode, Document, LockFlags, PixelBuffer, PsdRect,
};

mod assemble;
mod backend;
mod clip;
mod effect;
mod lut;
mod plan;
mod raster;
mod resident;
mod select;
mod shader;
mod stroke;

pub use select::{
    backend_label, compiled_backends, dx12_compiler, dx12_compiler_label, env_candidates,
    gpu_backend_status, platform, probe_backend, probe_backend_outcome, resolve_candidates,
    selected_backend, set_backend, set_safe_mode, GpuBackend, GpuBackendStatus, Platform,
    ProbeOutcome, ProbeReport,
};
pub use stroke::{GpuPaintMode, GpuStroke, GpuStrokeParams};

pub(crate) use backend::{device_lost, grid_2d, shared_device};
use backend::{devices, Gpu};

#[cfg(test)]
use assemble::{
    assemble_mask, assemble_mask_fill, assemble_mask_per_pixel, assemble_source,
    assemble_source_per_pixel, assemble_source_rowwise, mask_has_data, mask_influence_rect,
    source_geom, Region,
};

/// Why the GPU compositor could not run. The caller falls back to CPU.
#[derive(Debug, Clone)]
pub enum GpuError {
    /// No GPU adapter on the selected backend, or the device could not be
    /// created.
    Unavailable,
    /// The document needs buffers larger than the device limits.
    TooLarge,
    /// The GPU output could not be mapped back to the host.
    Readback,
    /// The region's host-side buffers do not fit the memory governor's room;
    /// the CPU composites it in bands instead (#1290).
    Memory,
    /// A mode with no GPU implementation is present in the stack.
    UnsupportedMode(BlendMode),
    /// An adjustment layer with no GPU implementation is present in the stack.
    UnsupportedAdjustment,
    /// A channel-less smart-object layer is present: it renders from its
    /// embedded source, which the GPU has no path for.
    UnsupportedSmartObject,
    /// A channel-less type layer is present (it renders from its text model):
    /// the GPU has no path for it.
    UnsupportedText,
    /// A visible layer carries an enabled object-based layer effect.
    UnsupportedLayerEffect,
    /// A layer carries a non-default Blend If range, which the GPU has no
    /// shader for.
    UnsupportedAdvancedBlending,
    /// The document records a source bit depth: the CPU composites it from
    /// native-precision samples, which the 8-bit shader cannot match.
    UnsupportedDepth,
    /// A smart object's enabled filters apply: the CPU re-renders its source
    /// through them, which the GPU has no path for.
    UnsupportedSmartFilter,
}

impl fmt::Display for GpuError {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        match self {
            GpuError::Unavailable => {
                write!(f, "no usable GPU adapter/device on the selected backend")
            }
            GpuError::TooLarge => write!(f, "document exceeds GPU buffer limits"),
            GpuError::Readback => write!(f, "GPU readback failed"),
            GpuError::Memory => write!(f, "region buffers exceed the memory room"),
            GpuError::UnsupportedMode(m) => write!(f, "blend mode {m:?} is CPU-only"),
            GpuError::UnsupportedAdjustment => write!(f, "adjustment kind is CPU-only"),
            GpuError::UnsupportedSmartObject => {
                write!(f, "channel-less smart-object source is CPU-only")
            }
            GpuError::UnsupportedText => {
                write!(f, "channel-less type layer is CPU-only")
            }
            GpuError::UnsupportedLayerEffect => {
                write!(f, "layer effect is CPU-only")
            }
            GpuError::UnsupportedAdvancedBlending => {
                write!(f, "advanced blending is CPU-only")
            }
            GpuError::UnsupportedDepth => {
                write!(
                    f,
                    "a 16/32-bit source composites at native depth on the CPU"
                )
            }
            GpuError::UnsupportedSmartFilter => write!(f, "smart filters are CPU-only"),
        }
    }
}

impl std::error::Error for GpuError {}

pub use crate::backend::Backend;

/// Composite `doc` on the GPU for Normal + every separable mode.
///
/// Returns the same 4-channel planar straight-alpha 8-bit buffer as
/// [`crate::composite_rgba`], within ±1 LSB for the supported modes. Returns
/// [`GpuError`] when no device on the selected backend is usable or the stack
/// contains a CPU-only mode; it never panics.
#[cfg(test)]
pub(crate) fn composite_gpu(doc: &Document) -> Result<PixelBuffer, GpuError> {
    composite_gpu_region(doc, 0, 0, doc.width, doc.height).map(|(pixels, _)| pixels)
}

/// Composite a document-space region `[x0, x0+rw) × [y0, y0+rh)` on the GPU.
///
/// The same kernel as the whole-document GPU oracle, with every buffer (canvas, per-layer
/// source, mask, group inner canvases) sized to the region and each invocation
/// mapping a region-local index to document coordinates. `x0 + rw <= doc.width`
/// and `y0 + rh <= doc.height` are the caller's responsibility.
pub(crate) fn composite_gpu_region(
    doc: &Document,
    x0: u32,
    y0: u32,
    rw: u32,
    rh: u32,
) -> Result<(PixelBuffer, Option<u64>), GpuError> {
    // A stack the GPU cannot composite exactly must report why, even when the
    // device is unusable, so the eligibility check precedes the availability
    // gate.
    let region = PsdRect {
        left: x0 as i32,
        top: y0 as i32,
        right: (x0 + rw) as i32,
        bottom: (y0 + rh) as i32,
    };
    let full = x0 == 0 && y0 == 0 && rw == doc.width && rh == doc.height;
    let plans = plan::plan_stack(doc, (!full).then_some(region))
        .inspect_err(crate::metrics::count_decline)?;
    // A device that cannot reproduce the CPU oracle on the validation scene is
    // treated as no device: a wrong-but-plausible composite is worse than the
    // CPU path. See `gpu_composite_verified`.
    if !gpu_available() {
        crate::metrics::count_decline(&GpuError::Unavailable);
        return Err(GpuError::Unavailable);
    }
    composite_gpu_region_raw(doc, &plans, x0, y0, rw, rh).inspect_err(crate::metrics::count_decline)
}

/// The ungated region kernel. Callers own the plan: [`composite_gpu_region`]
/// builds it before the availability gate, and [`gpu_composite_verified`]
/// checks its static validation scene. Splitting it out lets the validation
/// bypass [`gpu_available`] without recursing.
fn composite_gpu_region_raw(
    doc: &Document,
    plans: &[plan::LayerPlan<'_>],
    x0: u32,
    y0: u32,
    rw: u32,
    rh: u32,
) -> Result<(PixelBuffer, Option<u64>), GpuError> {
    if rw == 0 || rh == 0 {
        return Ok((PixelBuffer::new(rw, rh, 4), None));
    }
    // `Gpu::new` checks the device limits first, so an oversized region stays
    // `TooLarge`; it allocates nothing region-sized.
    let gpu = Gpu::new(x0, y0, rw, rh)?;
    // Held until the readback is copied out. On a unified-memory GPU every
    // buffer is host memory, so a 17000² region would take gigabytes the CPU's
    // banded path never needs.
    let Some(_held) =
        pictura_core::memory::governor().reserve_if_room(region_host_bytes(plans, rw, rh))
    else {
        return Err(GpuError::Memory);
    };
    let canvas = gpu.zero_canvas();
    for layer_plan in plans {
        gpu.composite_plan(&canvas, layer_plan, doc);
    }
    gpu.read_canvas(&canvas)
}

/// The host bytes a region composite may hold at once: 4 a pixel each for the
/// canvas, the planar readback, its staging buffer and the output, plus what
/// every plan uploads ([`plan_bytes_per_pixel`]).
fn region_host_bytes(plans: &[plan::LayerPlan<'_>], rw: u32, rh: u32) -> u64 {
    let n = u64::from(rw) * u64::from(rh);
    let per_pixel: u64 = plans.iter().map(plan_bytes_per_pixel).sum();
    n.saturating_mul(16 + per_pixel)
}

/// The region-sized bytes per pixel `plan` uploads or allocates: a 4-plane
/// source and a mask for each layer and each effect pass, and an inner canvas
/// (plus its mask) for each isolated or clipping group. Summed, not maxed: a
/// dropped buffer may live until the queue drains.
fn plan_bytes_per_pixel(plan: &plan::LayerPlan<'_>) -> u64 {
    const SOURCE_AND_MASK: u64 = 4 + 1;
    const INNER_CANVAS: u64 = 4;
    let passes = plan
        .effects
        .as_ref()
        .map_or(0, |p| (p.below.len() + p.fold.len() + p.above.len()) as u64);
    let body = match &plan.body {
        plan::Body::Decline(_) => 0,
        plan::Body::Group {
            pass_through,
            children,
        } => {
            let own = if *pass_through { 0 } else { INNER_CANVAS + 1 };
            own + children.iter().map(plan_bytes_per_pixel).sum::<u64>()
        }
        plan::Body::ClipGroup { clipped, .. } => {
            INNER_CANVAS + SOURCE_AND_MASK * (1 + clipped.len() as u64)
        }
        _ => SOURCE_AND_MASK,
    };
    SOURCE_AND_MASK * passes + body
}

/// Whether a usable adapter/device exists on the selected backend and its
/// compositor reproduces the CPU oracle.
///
/// Cached behind `devices()`'s and [`gpu_composite_verified`]'s `OnceLock`s;
/// cheap to call repeatedly and never panics.
pub fn gpu_available() -> bool {
    devices().is_ok() && gpu_composite_verified()
}

/// Whether a device exists on the selected backend, without running the CPU
/// oracle validation. Lets the probe distinguish "no adapter" from "adapter
/// present but validation failed". Never panics.
pub fn device_available() -> bool {
    devices().is_ok()
}

/// A read-only summary of the adapter the compositor would use.
#[derive(Debug, Clone, PartialEq, Eq)]
pub struct GpuAdapterInfo {
    pub name: String,
    pub device_type: String,
    pub backend: String,
    pub driver: String,
    pub driver_info: String,
}

/// The cached compositor adapter's summary, or `None` when no usable adapter
/// exists. Never panics.
pub fn gpu_adapter_info() -> Option<GpuAdapterInfo> {
    let info = devices().ok()?.adapter_info();
    Some(GpuAdapterInfo {
        name: info.name,
        device_type: format!("{:?}", info.device_type),
        backend: format!("{:?}", info.backend),
        driver: info.driver,
        driver_info: info.driver_info,
    })
}

/// How many times the validation scene ran, for the at-most-once test.
#[cfg(test)]
static VALIDATION_RUNS: std::sync::atomic::AtomicUsize = std::sync::atomic::AtomicUsize::new(0);

/// Whether the device's compute compositor reproduces the CPU oracle.
///
/// Some drivers (observed on Mesa's Honeykrisp for the Apple M1) accept the
/// compositor's pipelines but return wrong pixels for anything but the
/// simplest stacks. A wrong composite is not a [`GpuError`], so it cannot be
/// caught by the per-call fallback; this one-time check composites a small
/// representative scene on the GPU and compares it to [`crate::composite_rgba`].
/// A mismatch disables the GPU for the process, so every compositing call keeps
/// the CPU path. Cached; the check runs at most once.
fn gpu_composite_verified() -> bool {
    static VERIFIED: OnceLock<bool> = OnceLock::new();
    *VERIFIED.get_or_init(|| {
        #[cfg(test)]
        VALIDATION_RUNS.fetch_add(1, std::sync::atomic::Ordering::Relaxed);
        let doc = validation_document();
        let Ok(plans) = plan::plan_stack(&doc, None) else {
            backend::record_error("validation plan failed");
            return false;
        };
        let cpu = crate::composite_rgba(&doc);
        let Ok((gpu, _)) = composite_gpu_region_raw(&doc, &plans, 0, 0, doc.width, doc.height)
        else {
            backend::record_error("validation composite failed");
            return false;
        };
        let matches = gpu.width == cpu.width
            && gpu.height == cpu.height
            && gpu.data.len() == cpu.data.len()
            && gpu
                .data
                .iter()
                .zip(cpu.data.iter())
                .all(|(g, c)| g.abs_diff(*c) <= 1);
        if !matches {
            backend::record_error("validation mismatch");
        }
        matches
    })
}

/// A tiny scene that exercises the paths a broken driver gets wrong: an opaque
/// gradient backdrop plus a half-transparent gradient source in a separable
/// mode. Kept small so the check is cheap; a uniform-white stack would pass on a
/// device that only composites the first few pixels correctly.
fn validation_document() -> Document {
    const N: u32 = 8;
    let layer = |name: &str, blend: BlendMode, sample: fn(u32, u32) -> (u8, u8, u8, u8)| {
        let mut channels: Vec<Channel> = (0..4)
            .map(|id| Channel {
                id: if id == 3 { -1 } else { id as i16 },
                data: vec![0u8; (N * N) as usize].into(),
            })
            .collect();
        for y in 0..N {
            for x in 0..N {
                let (r, g, b, a) = sample(x, y);
                let i = (y * N + x) as usize;
                channels[0].data.as_mut_slice()[i] = r;
                channels[1].data.as_mut_slice()[i] = g;
                channels[2].data.as_mut_slice()[i] = b;
                channels[3].data.as_mut_slice()[i] = a;
            }
        }
        pictura_codec::layer_from_parts(pictura_core::LayerParts {
            name: name.into(),
            rect: PsdRect {
                top: 0,
                left: 0,
                bottom: N as i32,
                right: N as i32,
            },
            blend,
            opacity: 255,
            fill: 255,
            lock: LockFlags::default(),
            color: ColorLabel::None,
            clipping: false,
            visible: true,
            mask: None,
            adjustment: None,
            channels,
            children: pictura_core::LayerStack::default(),
            is_group: false,
            background: false,
            ..Default::default()
        })
    };
    let mut doc = Document::new(N, N, ColorMode::Rgb, BitDepth::Eight);
    doc.layers = pictura_core::LayerStack::from_layers(vec![
        layer("base", BlendMode::Normal, |x, y| {
            (x as u8 * 32, y as u8 * 32, (x + y) as u8 * 16, 255)
        }),
        layer("top", BlendMode::Multiply, |x, y| {
            (
                x as u8 * 16 + 8,
                y as u8 * 16 + 8,
                255 - x as u8 * 16,
                64 + x as u8 * 16,
            )
        }),
    ]);
    doc
}

/// An adjustment dispatch's shader kind and parameters: integer controls for
/// the CS6 inline kinds, real-valued ones for Light.
#[derive(Debug, Clone, Copy, PartialEq)]
pub(super) struct InlineAdjust {
    pub(super) kind: u32,
    pub(super) ints: [i32; 3],
    pub(super) floats: [f32; 6],
}

impl InlineAdjust {
    pub(super) const fn ints(kind: u32, ints: [i32; 3]) -> Self {
        Self {
            kind,
            ints,
            floats: [0.0; 6],
        }
    }
}

/// No adjustment: the ordinary blend/source-over dispatch.
const NO_ADJ: InlineAdjust = InlineAdjust::ints(0, [0; 3]);

/// A COMPUTE-visible storage-buffer bind-group layout entry, shared by the
/// compositor and filter pipelines (both alias their storage as `array<u32>`).
pub(crate) fn storage_entry(binding: u32, read_only: bool) -> wgpu::BindGroupLayoutEntry {
    wgpu::BindGroupLayoutEntry {
        binding,
        visibility: wgpu::ShaderStages::COMPUTE,
        ty: wgpu::BindingType::Buffer {
            ty: wgpu::BufferBindingType::Storage { read_only },
            has_dynamic_offset: false,
            min_binding_size: None,
        },
        count: None,
    }
}

/// The GPU route the catalogue declares for `adjustment`'s kind, or `None` when
/// the kind is outside the catalogue (Replace Color, Match Color).
pub(super) fn gpu_route(adjustment: &Adjustment) -> Option<GpuRoute> {
    Some(crate::entry_of(adjustment.kind()?)?.gpu)
}

/// The shader's inline dispatch for `adjustment`: its row's kind id plus up to
/// three integer params (or Light's six real ones), or `None` when the kind is
/// not inline-routed or this parameter shape is not modelled.
///
/// The route comes from the catalogue row, not from a second kind table; only
/// the parameter shape is decided here. Hue/Saturation carries Master alone —
/// colour ranges and Colorize run on the CPU.
pub(super) fn inline_params(adjustment: &Adjustment) -> Option<InlineAdjust> {
    let GpuRoute::Inline { id } = gpu_route(adjustment)? else {
        return None;
    };
    if let Adjustment::Light(p) = adjustment {
        // The values `LightKernel::new` derives; the shader takes exp2 itself.
        let floats = [
            p.exposure,
            p.contrast / 100.0,
            p.highlights / 100.0,
            p.shadows / 100.0,
            p.whites / 100.0,
            p.blacks / 100.0,
        ]
        .map(|v| v as f32);
        return Some(InlineAdjust {
            floats,
            ..InlineAdjust::ints(id, [0; 3])
        });
    }
    let params = match adjustment {
        Adjustment::Invert => (0, 0, 0),
        Adjustment::Posterize(levels) => (i32::from(*levels), 0, 0),
        Adjustment::Threshold(level) => (i32::from(*level), 0, 0),
        Adjustment::BrightnessContrast(p) => (i32::from(p.brightness), i32::from(p.contrast), 0),
        Adjustment::HueSaturation(p) if p.ranges.is_empty() && !p.colorize => (
            i32::from(p.hue),
            i32::from(p.saturation),
            i32::from(p.lightness),
        ),
        Adjustment::Levels(_)
        | Adjustment::Curves(_)
        | Adjustment::Exposure(_)
        | Adjustment::Vibrance(_)
        | Adjustment::HueSaturation(_)
        | Adjustment::ColorBalance(_)
        | Adjustment::BlackWhite(_)
        | Adjustment::PhotoFilter(_)
        | Adjustment::ChannelMixer(_)
        | Adjustment::ColorLookup(_)
        | Adjustment::Light(_)
        | Adjustment::ShadowsHighlights(_)
        | Adjustment::SelectiveColor(_)
        | Adjustment::GradientMap(_)
        | Adjustment::Desaturate
        | Adjustment::Equalize
        | Adjustment::Auto(_)
        | Adjustment::ConfiguredAuto(_)
        | Adjustment::ReplaceColor(_)
        | Adjustment::MatchColor(_)
        | Adjustment::Variations(_) => return None,
    };
    Some(InlineAdjust::ints(id, [params.0, params.1, params.2]))
}

/// Whether the GPU compositor can apply `adjustment`: the kind declares a route
/// and, for an inline route, this parameter shape is one the shader models.
pub(crate) fn dispatches_on_gpu(adjustment: &Adjustment) -> bool {
    match gpu_route(adjustment) {
        Some(GpuRoute::Inline { .. }) => inline_params(adjustment).is_some(),
        Some(GpuRoute::Lut) => pictura_adjust::adjustment_lut(adjustment).is_some(),
        Some(GpuRoute::None) | None => false,
    }
}

/// Whether `adjustment` composites through the lookup-table route.
pub(super) fn uses_lut(adjustment: &Adjustment) -> bool {
    matches!(gpu_route(adjustment), Some(GpuRoute::Lut))
}

/// Whether the GPU can composite `doc` exactly as the CPU oracle would.
#[cfg(test)]
fn check_supported(doc: &Document) -> Result<(), GpuError> {
    plan::plan_stack(doc, None).map(|_| ())
}

/// Fail a device-dependent test that has no usable GPU. Such tests are
/// `#[ignore]`d, so reaching this without a device is a misconfigured run, not
/// a pass.
#[cfg(test)]
pub(crate) fn require_gpu() {
    require_device(gpu_available());
}

#[cfg(test)]
pub(crate) fn require_device(available: bool) {
    assert!(
        available,
        "no usable GPU device on the selected backend; this test is #[ignore]d and needs one \
         (software-gpu in CI)"
    );
}

#[cfg(test)]
mod eligibility_tests;

#[cfg(test)]
mod route_tests;

#[cfg(test)]
mod oracle_tests;

#[cfg(test)]
mod request_tests;

/// Blend mode ids shared with the WGSL `switch`. `PassThrough` is Normal here
/// because the CPU isolated-group path treats it as Normal, and true
/// pass-through groups never reach a dispatch.
fn mode_id(mode: BlendMode) -> u32 {
    match mode {
        BlendMode::Normal | BlendMode::PassThrough => 1,
        BlendMode::Darken => 2,
        BlendMode::Multiply => 3,
        BlendMode::ColorBurn => 4,
        BlendMode::LinearBurn => 5,
        BlendMode::DarkerColor => 6,
        BlendMode::Lighten => 7,
        BlendMode::Screen => 8,
        BlendMode::ColorDodge => 9,
        BlendMode::LinearDodge => 10,
        BlendMode::LighterColor => 11,
        BlendMode::Overlay => 12,
        BlendMode::SoftLight => 13,
        BlendMode::HardLight => 14,
        BlendMode::VividLight => 15,
        BlendMode::LinearLight => 16,
        BlendMode::PinLight => 17,
        BlendMode::HardMix => 18,
        BlendMode::Difference => 19,
        BlendMode::Exclusion => 20,
        BlendMode::Subtract => 21,
        BlendMode::Divide => 22,
        BlendMode::Hue => 23,
        BlendMode::Saturation => 24,
        BlendMode::Color => 25,
        BlendMode::Luminosity => 26,
        // Rejected by `check_supported` before any dispatch.
        BlendMode::Dissolve => 0,
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use pictura_core::{
        BitDepth, Channel, ColorLabel, ColorMode, Document, LayerMask, LockFlags, PsdRect,
        SmartObject, SmartObjectKind,
    };
    use std::time::Instant;

    #[test]
    fn the_validation_scene_is_a_real_blend_of_alpha_pixels() {
        let doc = validation_document();
        assert_eq!((doc.width, doc.height), (8, 8));
        assert_eq!(doc.layers.len(), 2, "a backdrop plus a blended source");
        // The source is partially transparent and not a flat colour: a device
        // that drops alpha or composites only the first few pixels diverges.
        let alpha = doc.layers[1]
            .channels()
            .iter()
            .find(|c| c.id == -1)
            .expect("the source carries alpha");
        assert!(alpha.data.iter().any(|&a| a != 0 && a != 255));
        let red = doc.layers[1]
            .channels()
            .iter()
            .find(|c| c.id == 0)
            .expect("the source carries red");
        assert!(red.data.iter().any(|&r| r != red.data[0]));
    }

    /// The gate and the composite must agree: a device is available exactly when
    /// the validation scene composites on it, and a device that fails validation
    /// reports `Unavailable` so the caller keeps the CPU path.
    #[test]
    fn the_gpu_gate_is_consistent_with_the_validation_scene() {
        let doc = validation_document();
        if gpu_available() {
            assert!(
                composite_gpu(&doc).is_ok(),
                "an available device must composite the validation scene"
            );
        } else {
            assert!(matches!(composite_gpu(&doc), Err(GpuError::Unavailable)));
        }
    }

    /// The largest per-byte difference between two composites.
    fn max_delta(a: &PixelBuffer, b: &PixelBuffer) -> u8 {
        assert_eq!(a.data.len(), b.data.len());
        a.data
            .iter()
            .zip(b.data.iter())
            .map(|(x, y)| x.abs_diff(*y))
            .max()
            .unwrap_or(0)
    }

    #[test]
    #[ignore = "requires a Vulkan device; run with --profile gpu --run-ignored all"]
    fn resident_uploads_are_reused_and_never_stale() {
        require_gpu();
        let (w, h) = (64u32, 48u32);
        let mut doc = Document::new(w, h, ColorMode::Rgb, BitDepth::Eight);
        let rect = PsdRect {
            top: 0,
            left: 0,
            bottom: h as i32,
            right: w as i32,
        };
        doc.layers = pictura_core::LayerStack::from_layers(
            (0..2u8)
                .map(|k| {
                    pictura_codec::layer_from_parts(pictura_core::LayerParts {
                        rect,
                        opacity: 200,
                        fill: 255,
                        visible: true,
                        channels: (-1..3)
                            .map(|id| Channel {
                                id,
                                data: (0..(w * h) as usize)
                                    .map(|i| (i * (3 + k as usize) + (id + 1) as usize * 40) as u8)
                                    .collect(),
                            })
                            .collect(),
                        ..Default::default()
                    })
                })
                .collect(),
        );
        // Stamp every plane, as the history does after each capture.
        let stamp_all = |doc: &mut Document| {
            for layer in &mut doc.layers {
                for c in layer.channels_mut() {
                    c.data.set_stamp(pictura_core::fresh_stamp());
                }
            }
        };
        stamp_all(&mut doc);
        let check = |doc: &Document, what: &str| {
            let gpu = composite_gpu(doc).expect("gpu composite");
            let cpu = crate::composite_rgba(doc);
            assert!(
                max_delta(&gpu, &cpu) <= 1,
                "{what}: GPU differs from the CPU"
            );
        };

        check(&doc, "first");
        let hits = crate::metrics::counters().resident_hits;
        check(&doc, "again");
        assert!(
            crate::metrics::counters().resident_hits > hits,
            "an unchanged document re-uploaded its layers"
        );

        doc.layers[1].blend = BlendMode::Multiply;
        check(&doc, "blend change");

        // A write clears the plane's stamp: the cache must not serve it.
        doc.layers[1].channels_mut()[1].data.as_mut_slice()[100] ^= 0xFF;
        check(&doc, "unstamped edit");

        // The history then stamps the new bytes afresh.
        doc.layers[1].channels_mut()[1].data.as_mut_slice()[200] ^= 0xFF;
        stamp_all(&mut doc);
        check(&doc, "restamped edit");
    }

    #[test]
    fn gpu_adapter_info_never_panics() {
        if let Some(info) = super::gpu_adapter_info() {
            assert!(!info.name.is_empty(), "adapter name");
            assert!(!info.device_type.is_empty(), "device type");
            assert!(!info.backend.is_empty(), "backend");
        }
    }

    #[test]
    #[cfg(not(feature = "software-gpu"))]
    fn a_software_adapter_is_no_gpu() {
        assert!(!backend::accelerates(wgpu::DeviceType::Cpu));
        for real in [
            wgpu::DeviceType::DiscreteGpu,
            wgpu::DeviceType::IntegratedGpu,
            wgpu::DeviceType::VirtualGpu,
            wgpu::DeviceType::Other,
        ] {
            assert!(backend::accelerates(real), "{real:?}");
        }
    }

    #[test]
    fn grid_2d_tiles_without_gaps_or_overlap() {
        for n in [1u32, 63, 64, 65, 4096, 4_194_241, 8_388_608, 16_000_000] {
            let (gx, gy) = grid_2d(n, 65535).expect("65535 limit accepts every u32 count");
            assert!((1..=65535).contains(&gx), "gx {gx} out of range");
            assert!((1..=65535).contains(&gy), "gy {gy} out of range");
            // Invocation (x, y) maps to x + y * gx * 64, so the rows are
            // contiguous [y*gx*64, (y+1)*gx*64); covering n needs the product.
            assert!(gx as u64 * 64 * gy as u64 >= n as u64);
        }
    }

    #[test]
    fn grid_2d_rejects_product_past_limit_with_synthetic_small_limit() {
        // Synthetic 2-workgroup limit => 2*2*64 = 256 items.
        assert_eq!(grid_2d(256, 2), Some((2, 2)));
        assert_eq!(grid_2d(257, 2), None);
        // A limit of 1 rejects anything past a single 64-wide row.
        assert_eq!(grid_2d(64, 1), Some((1, 1)));
        assert_eq!(grid_2d(65, 1), None);
    }

    fn px_rect(w: u32, h: u32) -> PsdRect {
        PsdRect {
            top: 0,
            left: 0,
            bottom: h as i32,
            right: w as i32,
        }
    }

    fn pix_layer(w: u32, h: u32, channels: Vec<Channel>) -> Layer {
        pictura_codec::layer_from_parts(pictura_core::LayerParts {
            name: "t".into(),
            rect: px_rect(w, h),
            blend: BlendMode::Normal,
            opacity: 255,
            fill: 255,
            lock: LockFlags::default(),
            color: ColorLabel::None,
            clipping: false,
            visible: true,
            mask: None,
            adjustment: None,
            channels,
            children: pictura_core::LayerStack::default(),
            is_group: false,
            background: false,
            ..Default::default()
        })
    }

    fn ramp(n: usize, seed: u8) -> Vec<u8> {
        (0..n)
            .map(|i| (i as u8).wrapping_mul(31).wrapping_add(seed))
            .collect()
    }

    #[test]
    fn rowwise_source_matches_per_pixel() {
        let (w, h) = (5u32, 3u32);
        let n = (w * h) as usize;
        let region = Region { x0: 0, y0: 0, w, h };
        let doc = Document::new(w, h, ColorMode::Rgb, BitDepth::Eight);
        let chans = |ids: &[i16]| -> Vec<Channel> {
            ids.iter()
                .map(|&id| Channel {
                    id,
                    data: ramp(n, id as u8).into(),
                })
                .collect()
        };

        // RGB with all four channels: row-wise and per-pixel agree.
        let all = pix_layer(w, h, chans(&[0, 1, 2, -1]));
        let g = source_geom(region, &all, &doc).unwrap();
        let fast = assemble_source_rowwise(&all, &g).expect("covering RGB layer is row-wise");
        assert_eq!(fast, assemble_source_per_pixel(&all, &g));
        assert_eq!(assemble_source(region, &all, &doc).unwrap().0, fast);

        // Missing alpha: the alpha plane fills 255.
        let no_alpha = pix_layer(w, h, chans(&[0, 1, 2]));
        let g = source_geom(region, &no_alpha, &doc).unwrap();
        let fast = assemble_source_rowwise(&no_alpha, &g).expect("missing alpha is row-wise");
        assert_eq!(fast, assemble_source_per_pixel(&no_alpha, &g));
        assert!(
            fast[3 * n..4 * n].iter().all(|&b| b == 255),
            "absent alpha must read 255"
        );

        // Missing green/blue alias channel 0.
        let mono = pix_layer(w, h, chans(&[0, -1]));
        let g = source_geom(region, &mono, &doc).unwrap();
        let fast = assemble_source_rowwise(&mono, &g).expect("absent G/B alias channel 0");
        assert_eq!(fast, assemble_source_per_pixel(&mono, &g));
        assert_eq!(&fast[n..2 * n], &fast[..n]);
        assert_eq!(&fast[2 * n..3 * n], &fast[..n]);

        // Grayscale document: exactly two planes, colour from channel 0.
        let gdoc = Document::new(w, h, ColorMode::Grayscale, BitDepth::Eight);
        let gray = pix_layer(w, h, chans(&[0, -1]));
        let g = source_geom(region, &gray, &gdoc).unwrap();
        assert_eq!(g.planes, 2, "grayscale is two planes");
        let fast = assemble_source_rowwise(&gray, &g).expect("gray layer is row-wise");
        assert_eq!(fast, assemble_source_per_pixel(&gray, &g));

        // A short colour plane cannot cover the intersection -> fallback.
        let mut short = pix_layer(w, h, chans(&[0, 1, 2, -1]));
        short.channels_mut()[0].data.truncate(n - 1);
        let g = source_geom(region, &short, &doc).unwrap();
        assert!(
            assemble_source_rowwise(&short, &g).is_none(),
            "a short plane must take the per-pixel fallback"
        );
        assert_eq!(
            assemble_source(region, &short, &doc).unwrap().0,
            assemble_source_per_pixel(&short, &g)
        );
    }

    #[test]
    fn rowwise_mask_matches_per_pixel() {
        let (w, h) = (6u32, 4u32);
        let n = (w * h) as usize;
        let region = Region { x0: 0, y0: 0, w, h };

        // Maskless pixel layer -> constant-255 row fill.
        let mut l = pix_layer(w, h, Vec::new());
        assert!(!mask_has_data(&l));
        let r = mask_influence_rect(region, &l);
        assert_eq!(
            assemble_mask(region, &l),
            assemble_mask_per_pixel(region, &l, r)
        );
        assert_eq!(assemble_mask(region, &l), assemble_mask_fill(region, r));

        // A disabled mask still reads 255 everywhere.
        l.mask = Some(LayerMask {
            rect: px_rect(w, h),
            default_color: 9,
            disabled: true,
            flags: 0,
            data: Some(ramp(n, 5).into()),
            ..Default::default()
        });
        assert!(!mask_has_data(&l));
        let r = mask_influence_rect(region, &l);
        assert_eq!(
            assemble_mask(region, &l),
            assemble_mask_per_pixel(region, &l, r)
        );
        assert_eq!(assemble_mask(region, &l), assemble_mask_fill(region, r));

        // An enabled data-carrying mask keeps the per-pixel path.
        l.mask = Some(LayerMask {
            rect: px_rect(w, h),
            default_color: 9,
            disabled: false,
            flags: 0,
            data: Some(ramp(n, 5).into()),
            ..Default::default()
        });
        assert!(mask_has_data(&l));
        let r = mask_influence_rect(region, &l);
        assert_eq!(
            assemble_mask(region, &l),
            assemble_mask_per_pixel(region, &l, r)
        );
    }

    #[test]
    fn channel_less_smart_object_is_accepted() {
        let (w, h) = (2u32, 2u32);
        let n = (w * h) as usize;
        let mut source = Document::new(w, h, ColorMode::Rgb, BitDepth::Eight);
        for i in 0..n {
            source
                .composite
                .edit_data(|data| {
                    data[i] = 10;
                })
                .expect("pixel edit preserves geometry");
            source
                .composite
                .edit_data(|data| {
                    data[n + i] = 20;
                })
                .expect("pixel edit preserves geometry");
            source
                .composite
                .edit_data(|data| {
                    data[2 * n + i] = 30;
                })
                .expect("pixel edit preserves geometry");
        }
        let payload = pictura_codec::write_psd(&source).expect("payload writes");

        let mut doc = Document::new(w, h, ColorMode::Rgb, BitDepth::Eight);
        doc.layers = pictura_core::LayerStack::from_layers(vec![pictura_codec::layer_from_parts(
            pictura_core::LayerParts {
                name: "placed".into(),
                rect: px_rect(w, h),
                channels: Vec::new(),
                smart_object: Some(
                    {
                        let mut so = SmartObject::default();
                        so.filename = "source.psd".into();
                        so.kind = SmartObjectKind::Embedded;
                        so
                    }
                    .with_payload(payload),
                ),
                ..Default::default()
            },
        )]);

        // The cached smart source is accepted; the CPU oracle renders the
        // embedded source rather than the channel-less layer's opaque black.
        assert!(check_supported(&doc).is_ok());
        let (out, backend) = crate::composite_request::composite(
            crate::composite_request::CompositeRequest::whole(&doc, false),
        );
        assert_eq!(backend, Backend::Cpu);
        for i in 0..n {
            assert_eq!(
                [
                    out.data[i],
                    out.data[n + i],
                    out.data[2 * n + i],
                    out.data[3 * n + i]
                ],
                [10, 20, 30, 255],
                "pixel {i}"
            );
        }
    }

    fn profile_layer(n: u32, seed: u32, blend: BlendMode) -> Layer {
        let px = (n as usize) * (n as usize);
        let (mut r, mut g, mut b, mut a) =
            (vec![0u8; px], vec![0u8; px], vec![0u8; px], vec![0u8; px]);
        for y in 0..n {
            for x in 0..n {
                let i = (y * n + x) as usize;
                r[i] = (x * 7 + seed * 31) as u8;
                g[i] = (y * 5 + seed * 17) as u8;
                b[i] = (x ^ y) as u8;
                a[i] = if seed == 0 { 255 } else { 160 };
            }
        }
        pictura_codec::layer_from_parts(pictura_core::LayerParts {
            name: format!("layer{seed}"),
            rect: px_rect(n, n),
            blend,
            opacity: 255,
            fill: 255,
            lock: LockFlags::default(),
            color: ColorLabel::None,
            clipping: false,
            visible: true,
            mask: None,
            adjustment: None,
            channels: vec![
                Channel {
                    id: 0,
                    data: r.into(),
                },
                Channel {
                    id: 1,
                    data: g.into(),
                },
                Channel {
                    id: 2,
                    data: b.into(),
                },
                Channel {
                    id: -1,
                    data: a.into(),
                },
            ],
            children: pictura_core::LayerStack::default(),
            is_group: false,
            background: false,
            ..Default::default()
        })
    }

    /// The transfer half of the readback only (staging + copy + poll + map), so
    /// the profile can separate it from the de-interleave.
    fn read_transfer(gpu: &Gpu, canvas: &wgpu::Buffer) -> Result<(), GpuError> {
        let size = u64::from(gpu.n) * 4;
        let staging = gpu.device.create_buffer(&wgpu::BufferDescriptor {
            label: Some("pictura-profile-transfer"),
            size,
            usage: wgpu::BufferUsages::MAP_READ | wgpu::BufferUsages::COPY_DST,
            mapped_at_creation: false,
        });
        let mut encoder = gpu
            .device
            .create_command_encoder(&wgpu::CommandEncoderDescriptor {
                label: Some("pictura-profile-transfer"),
            });
        encoder.copy_buffer_to_buffer(canvas, 0, &staging, 0, size);
        gpu.queue.submit(Some(encoder.finish()));
        let slice = staging.slice(..);
        let (tx, rx) = std::sync::mpsc::channel();
        slice.map_async(wgpu::MapMode::Read, move |r| {
            let _ = tx.send(r);
        });
        let _ = gpu.device.poll(wgpu::PollType::wait_indefinitely());
        rx.recv()
            .map_err(|_| GpuError::Readback)?
            .map_err(|_| GpuError::Readback)?;
        let _mapped = slice.get_mapped_range().map_err(|_| GpuError::Readback)?;
        Ok(())
    }

    fn phase_ms(t: Instant) -> f64 {
        t.elapsed().as_secs_f64() * 1000.0
    }

    fn run_profile(n: u32) {
        if !gpu_available() {
            println!("gpu_phase {n}x{n} n/a: no usable Vulkan adapter");
            return;
        }
        let mut doc = Document::new(n, n, ColorMode::Rgb, BitDepth::Eight);
        doc.layers = pictura_core::LayerStack::from_layers(vec![
            profile_layer(n, 0, BlendMode::Normal),
            profile_layer(n, 1, BlendMode::Multiply),
        ]);
        // Warm-up keeps device/pipeline setup out of the phase numbers.
        let _ = composite_gpu_region(&doc, 0, 0, n, n);
        let gpu = match Gpu::new(0, 0, n, n) {
            Ok(g) => g,
            Err(e) => {
                println!("gpu_phase {n}x{n} n/a: {e}");
                return;
            }
        };

        let t = Instant::now();
        let canvas = gpu.zero_canvas();
        println!("gpu_phase zero_canvas {:.3} ms", phase_ms(t));

        let t = Instant::now();
        let srcs: Vec<_> = doc
            .layers
            .iter()
            .map(|l| gpu.build_source(l, &doc))
            .collect();
        println!("gpu_phase build_source {:.3} ms", phase_ms(t));

        let t = Instant::now();
        let masks: Vec<_> = doc.layers.iter().map(|l| gpu.build_mask(l, &doc)).collect();
        println!("gpu_phase build_mask {:.3} ms", phase_ms(t));

        let t = Instant::now();
        for (i, layer) in doc.layers.iter().enumerate() {
            if let Some((src, layout)) = &srcs[i] {
                gpu.dispatch(
                    &canvas,
                    src,
                    &masks[i],
                    *layout,
                    layer.blend,
                    layer.opacity,
                    layer.fill,
                    crate::text_gamma::applies_to(layer),
                    NO_ADJ,
                    None,
                );
            }
        }
        println!("gpu_phase dispatch {:.3} ms", phase_ms(t));

        let t = Instant::now();
        let _ = read_transfer(&gpu, &canvas);
        println!("gpu_phase read_submit_poll_map {:.3} ms", phase_ms(t));

        // Standalone de-interleave micro-benchmark on a synthetic packed buffer;
        // it is not part of the composite total (whose de-interleave is now the
        // GPU planar pass plus plane copies in `read_canvas`, printed as
        // `readback` below). Kept to measure the retained host gather.
        let packed = vec![0u8; gpu.n as usize * 4];
        let t = Instant::now();
        let _ = gpu.to_pixel_buffer(&packed);
        println!(
            "gpu_phase to_pixel_buffer_micro (not in total) {:.3} ms",
            phase_ms(t)
        );

        let t = Instant::now();
        let _ = gpu.read_canvas(&canvas);
        println!("gpu_phase readback {:.3} ms", phase_ms(t));

        let t = Instant::now();
        let _ = composite_gpu_region(&doc, 0, 0, n, n);
        println!("gpu_phase total {:.3} ms", phase_ms(t));
    }

    #[test]
    #[ignore = "requires a Vulkan GPU; run with --ignored --nocapture"]
    fn composite_profile_4000() {
        run_profile(4000);
    }

    #[test]
    #[ignore = "requires a Vulkan GPU; run with --ignored --nocapture"]
    fn composite_profile_1024() {
        run_profile(1024);
    }
}
