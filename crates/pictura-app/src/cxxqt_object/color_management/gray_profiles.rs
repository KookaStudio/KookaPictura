//! Assign Profile and Convert to Profile for Grayscale documents, by
//! profile-catalogue id.

use super::imp::{intent_from_code, refresh_target};
use super::profiles;
use super::*;
use crate::cxxqt_object::edit::Edit;
use core::pin::Pin;
use cxx_qt::CxxQtType;
use cxx_qt_lib::QString;
use pictura_codec::{ConversionOptions, Profile};
use pictura_core::Document;

/// A Gray profile from the catalogue; `None` for an unknown or non-Gray id.
fn gray_profile(id: &str) -> Option<Profile> {
    let icc = profiles::profile_icc(id)?;
    Profile::from_icc(&icc).ok().filter(Profile::is_gray_space)
}

fn options(intent: i32, bpc: bool, dither: bool) -> ConversionOptions {
    ConversionOptions {
        intent: intent_from_code(intent),
        black_point_compensation: bpc,
        dither,
    }
}

/// Flatten when asked, then convert `doc` to `dst`; false when either step
/// refuses (the caller restores the document).
fn convert(
    doc: &mut Document,
    dst: &Profile,
    working: &[u8],
    options: ConversionOptions,
    flatten: bool,
) -> bool {
    if flatten && pictura_render::flatten(doc).is_err() {
        return false;
    }
    pictura_codec::convert_gray_document_with(doc, dst, Some(working), options)
}

pub fn assign_profile_id(mut view: Pin<&mut PictureView>, id: &QString) -> bool {
    if view.rust().modal_transform_blocks_edit() {
        return false;
    }
    let id = id.to_string();
    let target = if id.is_empty() {
        None
    } else {
        match gray_profile(&id) {
            Some(profile) => Some(profile),
            None => return false,
        }
    };
    {
        let mut rust = view.as_mut().rust_mut();
        let Some(doc) = rust.session.doc.as_mut() else {
            return false;
        };
        if !pictura_codec::assign_gray_profile(doc, target.as_ref()) {
            return false;
        }
    }
    view.as_mut().edit("Assign Profile", |_| Edit::Full);
    true
}

pub fn convert_profile_id_with_options(
    mut view: Pin<&mut PictureView>,
    id: &QString,
    intent: i32,
    bpc: bool,
    dither: bool,
    flatten: bool,
) -> bool {
    if view.rust().modal_transform_blocks_edit() {
        return false;
    }
    let Some(dst) = gray_profile(&id.to_string()) else {
        return false;
    };
    let options = options(intent, bpc, dither);
    let converted = {
        let mut rust = view.as_mut().rust_mut();
        if let Some(base) = rust.session.live.take_mode_preview() {
            rust.session.doc.set(Some(base));
        }
        let working = rust.colors.working_gray().clone();
        let Some(doc) = rust.session.doc.as_mut() else {
            return false;
        };
        let before = doc.clone();
        let done = convert(doc, &dst, &working, options, flatten);
        if !done {
            *doc = before;
        }
        done
    };
    if !converted {
        view.as_mut().recomposite();
        return false;
    }
    view.as_mut().edit("Convert to Profile", |_| Edit::Full);
    refresh_target(view);
    true
}

pub fn preview_convert_profile_id(
    mut view: Pin<&mut PictureView>,
    id: &QString,
    intent: i32,
    bpc: bool,
    dither: bool,
    flatten: bool,
) -> bool {
    let Some(dst) = gray_profile(&id.to_string()) else {
        return false;
    };
    let options = options(intent, bpc, dither);
    let converted = {
        let mut rust = view.as_mut().rust_mut();
        let working = rust.colors.working_gray().clone();
        let Some(mut preview) = rust.mode_preview_base() else {
            return false;
        };
        if !convert(&mut preview, &dst, &working, options, flatten) {
            return false;
        }
        rust.session.doc.set(Some(preview));
        true
    };
    view.as_mut().recomposite();
    converted
}
