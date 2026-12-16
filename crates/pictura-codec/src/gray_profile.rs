//! Gray and Spot working spaces: the application's registered spaces, the Gray
//! incoming-profile policy, Assign/Convert for Grayscale documents, the gray
//! display lookup, and the Spot dot-gain curve.

use std::borrow::Cow;
use std::cell::RefCell;
use std::sync::RwLock;

use pictura_color::{convert_space, convert_space_16, ConversionOptions, Policy, Profile};
use pictura_core::{BitDepth, ColorMode, Document, LayerStack, PixelBuffer, Plane, Samples};

struct Registered {
    gray: Option<Vec<u8>>,
    spot: Option<Vec<u8>>,
    dot_gain: Option<[u8; 256]>,
}

/// The working Gray and Spot spaces Color Settings selected. Color Settings is
/// application-wide, and the display, ink-preview, and open-probe readers run
/// without a view, so the application registers them here once per change.
static REGISTERED: RwLock<Registered> = RwLock::new(Registered {
    gray: None,
    spot: None,
    dot_gain: None,
});

/// Register the application's working Gray and Spot profiles. A profile that
/// does not parse as Gray is ignored, leaving that reader at its identity.
pub fn set_working_spaces(gray: Option<&[u8]>, spot: Option<&[u8]>) {
    let gray = gray
        .filter(|icc| gray_profile(icc).is_some())
        .map(<[u8]>::to_vec);
    let dot_gain = spot
        .and_then(gray_profile)
        .and_then(|p| dot_gain_lookup(&p));
    let spot = spot.filter(|_| dot_gain.is_some()).map(<[u8]>::to_vec);
    *REGISTERED.write().unwrap_or_else(|e| e.into_inner()) = Registered {
        gray,
        spot,
        dot_gain,
    };
}

/// The registered working Spot profile's bytes.
pub fn registered_working_spot() -> Option<Vec<u8>> {
    REGISTERED
        .read()
        .unwrap_or_else(|e| e.into_inner())
        .spot
        .clone()
}

/// The registered working Gray profile's bytes.
pub fn registered_working_gray() -> Option<Vec<u8>> {
    REGISTERED
        .read()
        .unwrap_or_else(|e| e.into_inner())
        .gray
        .clone()
}

/// The registered Spot dot-gain lookup (ink amount → shown ink amount).
pub fn registered_dot_gain() -> Option<[u8; 256]> {
    REGISTERED
        .read()
        .unwrap_or_else(|e| e.into_inner())
        .dot_gain
}

fn gray_profile(icc: &[u8]) -> Option<Profile> {
    Profile::from_icc(icc).ok().filter(Profile::is_gray_space)
}

/// The dot-gain lookup of a Spot profile: entry `a` (ink amount, 255 = full
/// ink) is the ink amount shown once the profile's gray `255 − a` is mapped to
/// sGray, the encoding the ink previews blend in.
///
/// ponytail: approximate. Adobe's dot-gain display is unpublished.
pub fn dot_gain_lookup(spot: &Profile) -> Option<[u8; 256]> {
    let shown = pictura_color::gray_lookup(spot, &Profile::s_gray())?;
    let mut lut = [0u8; 256];
    for (amount, slot) in lut.iter_mut().enumerate() {
        *slot = 255 - shown[255 - amount];
    }
    Some(lut)
}

/// Whether two ICC profiles are the same, ignoring the header's creation date
/// and profile ID, which tools rewrite without changing the profile.
pub fn same_icc(a: &[u8], b: &[u8]) -> bool {
    if a.len() != b.len() || a.len() < 128 {
        return a == b;
    }
    let differs = |range: std::ops::Range<usize>| a[range.clone()] != b[range];
    !(differs(0..24) || differs(36..84) || differs(100..a.len()))
}

/// The Grayscale document's Gray profile, when it records one.
pub fn document_gray_profile(doc: &Document) -> Option<Profile> {
    gray_profile(doc.source.working_profile().as_deref()?)
}

fn is_gray_document(doc: &Document) -> bool {
    doc.mode == ColorMode::Grayscale && doc.source.mode().is_none()
}

/// Assign Profile for a Grayscale document: record `target` as its Gray
/// profile and resource 1039, or remove both for `None` (Don't Color Manage).
/// No pixel changes. False for a non-Grayscale document or a non-Gray target.
pub fn assign_gray_profile(doc: &mut Document, target: Option<&Profile>) -> bool {
    if !is_gray_document(doc) || target.is_some_and(|p| !p.is_gray_space()) {
        return false;
    }
    let icc = target.map(Profile::to_icc);
    crate::icc::set_icc_resource(doc, icc.as_deref());
    doc.source.set_working_profile(icc.map(Into::into));
    true
}

/// Convert to Profile for a Grayscale document: transform the composite, every
/// layer's gray channel, and 16-bit stores from the document's Gray profile
/// (`working` when it is untagged, else Gray Gamma 2.2) to `dst`, then assign
/// `dst`. False without mutating for a non-Grayscale document, a non-Gray
/// destination, or a document profile that is not Gray.
pub fn convert_gray_document_with(
    doc: &mut Document,
    dst: &Profile,
    working: Option<&[u8]>,
    options: ConversionOptions,
) -> bool {
    if !is_gray_document(doc) || !dst.is_gray_space() {
        return false;
    }
    let src = match doc.source.working_profile().as_deref() {
        Some(icc) => match gray_profile(icc) {
            Some(profile) => profile,
            None => return false,
        },
        None => working
            .and_then(gray_profile)
            .unwrap_or_else(Profile::gray_gamma22),
    };
    if !convert_gray_pixels(doc, &src, dst, options) {
        return false;
    }
    assign_gray_profile(doc, Some(dst))
}

/// Apply the Gray incoming-profile policy to a just-read Grayscale document.
pub(crate) fn apply_gray_policy(
    mut doc: Document,
    policy: Policy,
    working: Option<&[u8]>,
    options: ConversionOptions,
) -> Document {
    if !is_gray_document(&doc) {
        return doc;
    }
    let embedded = crate::icc::icc_resource_bytes(&doc);
    let parsed = embedded.as_deref().and_then(gray_profile);
    match (policy, embedded, parsed) {
        (Policy::Off, embedded, _) => {
            if embedded.is_some() {
                crate::icc::set_icc_resource(&mut doc, None);
            }
            doc.source.set_working_profile(None);
            doc.source.set_original_profile(None);
        }
        (Policy::Preserve, Some(bytes), Some(_)) => {
            doc.source.set_working_profile(Some(bytes.into()));
        }
        (Policy::Convert, Some(bytes), Some(src)) => {
            let target = working.and_then(|icc| Some((icc, gray_profile(icc)?)));
            match target {
                Some((icc, dst)) if !same_icc(&bytes, icc) => {
                    if convert_gray_pixels(&mut doc, &src, &dst, options) {
                        crate::icc::set_icc_resource(&mut doc, Some(icc));
                        doc.source.set_working_profile(Some(icc.to_vec().into()));
                        doc.source.set_original_profile(Some(bytes.into()));
                    } else {
                        doc.source.set_working_profile(Some(bytes.into()));
                    }
                }
                _ => doc.source.set_working_profile(Some(bytes.into())),
            }
        }
        // An untagged file, or one whose profile is not Gray, stays as read.
        _ => {}
    }
    doc
}

/// The 8-bit lookup `src` → `dst` makes with the caller's intent and
/// black-point compensation.
fn lookup(src: &Profile, dst: &Profile, options: ConversionOptions) -> Option<[u8; 256]> {
    let ramp: Vec<u8> = (0..=255).collect();
    convert_space(
        src,
        dst,
        &ramp,
        options.intent,
        options.black_point_compensation,
    )
    .ok()?
    .try_into()
    .ok()
}

fn convert_u16(
    values: &[u16],
    src: &Profile,
    dst: &Profile,
    options: ConversionOptions,
) -> Option<Vec<u16>> {
    convert_space_16(
        src,
        dst,
        values,
        options.intent,
        options.black_point_compensation,
    )
    .ok()
}

fn narrow(values: &[u16]) -> Vec<u8> {
    Samples::U16(values.to_vec().into()).narrow_to_u8()
}

/// Convert every gray plane of a Grayscale document. 8-bit planes go through
/// the lookup; 16-bit stores convert at their own depth and refresh the 8-bit
/// copy they back. 32-bit stores are left unconverted.
///
/// ponytail: 32-bit gray stores keep their values; an unbounded float pipeline
/// is the ceiling, as for RGB.
fn convert_gray_pixels(
    doc: &mut Document,
    src: &Profile,
    dst: &Profile,
    options: ConversionOptions,
) -> bool {
    let Some(lut) = lookup(src, dst, options) else {
        return false;
    };
    let n = doc.width as usize * doc.height as usize;
    let native = doc.source.planes().clone().filter(|store| {
        store.depth == BitDepth::Sixteen
            && store.width == doc.width
            && store.height == doc.height
            && store.samples.len() >= n
    });
    let native = native.and_then(|mut store| {
        let Samples::U16(values) = &mut store.samples else {
            return None;
        };
        let converted = convert_u16(&values[..n], src, dst, options)?;
        values[..n].copy_from_slice(&converted);
        Some((store, narrow(&converted)))
    });
    if doc.composite.pixel_count() == n && n > 0 {
        doc.composite.edit_data_slice(|data| match &native {
            Some((_, narrowed)) => data[..n].copy_from_slice(narrowed),
            None => data[..n].iter_mut().for_each(|v| *v = lut[usize::from(*v)]),
        });
    }
    if let Some((store, _)) = native {
        doc.source
            .replace_planes(Some(store))
            .expect("gray conversion preserves source depth");
    }
    convert_gray_layers(&mut doc.layers, &lut, src, dst, options);
    true
}

fn convert_gray_layers(
    layers: &mut LayerStack,
    lut: &[u8; 256],
    src: &Profile,
    dst: &Profile,
    options: ConversionOptions,
) {
    for layer in layers {
        let native = layer.source_channels.as_mut().and_then(|store| {
            if store.depth != BitDepth::Sixteen {
                return None;
            }
            let (_, samples) = store.planes.iter_mut().find(|(id, _)| *id == 0)?;
            let Samples::U16(values) = samples else {
                return None;
            };
            let converted = convert_u16(values, src, dst, options)?;
            values.copy_from_slice(&converted);
            Some(narrow(&converted))
        });
        if let Some(channel) = layer.channels_mut().iter_mut().find(|c| c.id == 0) {
            let data: Vec<u8> = match native {
                Some(narrowed) if narrowed.len() == channel.data.len() => narrowed,
                _ => channel.data.iter().map(|&v| lut[usize::from(v)]).collect(),
            };
            channel.data = data.into();
        }
        if let Some(children) = layer.children_mut() {
            convert_gray_layers(children, lut, src, dst, options);
        }
    }
}

/// The last display lookup built, keyed by the Gray profile's ICC bytes.
type CachedLookup = Option<(Vec<u8>, Option<[u8; 256]>)>;

thread_local! {
    static DISPLAY_LOOKUP: RefCell<CachedLookup> =
        const { RefCell::new(None) };
}

/// The canvas view of a Grayscale document's display buffer (three equal
/// planes and an optional alpha): each gray mapped from the document's Gray
/// profile, or `working` when untagged, to sRGB. Borrowed unchanged with no
/// Gray profile available.
pub fn gray_display_buffer<'a>(
    doc: &Document,
    buf: &'a PixelBuffer,
    working: Option<&[u8]>,
) -> Cow<'a, PixelBuffer> {
    let icc = match doc.source.working_profile().as_deref() {
        Some(icc) => icc.to_vec(),
        None => match working {
            Some(icc) => icc.to_vec(),
            None => return Cow::Borrowed(buf),
        },
    };
    // A flat document's stored composite is one gray plane (plus alpha); a
    // composited frame repeats the gray in three planes.
    let n = buf.pixel_count();
    let planes = match buf.channels {
        1 | 2 => 1,
        3 | 4 => 3,
        _ => return Cow::Borrowed(buf),
    };
    if n == 0 {
        return Cow::Borrowed(buf);
    }
    let lut = DISPLAY_LOOKUP.with(|cell| {
        let mut slot = cell.borrow_mut();
        if slot.as_ref().map(|(key, _)| key.as_slice()) != Some(icc.as_slice()) {
            let lut = gray_profile(&icc)
                .and_then(|src| pictura_color::gray_lookup(&src, &Profile::s_gray()));
            *slot = Some((icc, lut));
        }
        slot.as_ref().and_then(|(_, lut)| *lut)
    });
    let Some(lut) = lut else {
        return Cow::Borrowed(buf);
    };
    let data = Plane::build(buf.data.len(), |out| {
        out.copy_from_slice(&buf.data[..]);
        for v in &mut out[..planes * n] {
            *v = lut[usize::from(*v)];
        }
    });
    Cow::Owned(PixelBuffer {
        width: buf.width,
        height: buf.height,
        channels: buf.channels,
        data,
    })
}
