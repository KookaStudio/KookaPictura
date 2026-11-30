use super::super::{content_edit, content_reach, joined, layer_spec, release_positional_state};
use crate::cxxqt_object::qobject::PictureView;
use core::pin::Pin;
use cxx_qt::CxxQtType;
use cxx_qt_lib::QString;
use pictura_core::{DynamicPosition, DynamicShape, DynamicText};

pub(in crate::cxxqt_object::type_tools) fn type_dynamic_commit(
    mut view: Pin<&mut PictureView>,
    path: &QString,
    shape: i32,
    position: i32,
    reverse: bool,
) -> bool {
    let Some(spec) = layer_spec(view.as_ref().get_ref(), path) else {
        return false;
    };
    let dynamic = DynamicShape::from_id(shape).map(|shape| DynamicText {
        shape,
        position: DynamicPosition::from_id(position),
        reverse,
    });
    if spec.path.as_ref().and_then(|p| p.dynamic) == dynamic {
        return false;
    }
    let Some(next) = pictura_render::apply_dynamic(&spec, dynamic) else {
        return false;
    };
    let path = path.to_string();
    let before = content_reach(&view, &path);
    let replaced = view
        .as_mut()
        .rust_mut()
        .session
        .doc
        .as_mut()
        .is_some_and(|doc| pictura_render::replace_type_layer(doc, &path, &next));
    if replaced {
        let after = content_reach(&view, &path);
        let edit = content_edit(&view, joined(before, after));
        release_positional_state(view.as_mut());
        view.as_mut().edit("Dynamic Text", |_| edit);
    }
    replaced
}
