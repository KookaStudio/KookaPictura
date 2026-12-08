//! The Edit clipboard bridge: Cut / Copy / Copy Merged / Paste / Paste in
//! Place / Paste Into / Paste Outside / Clear and `Purge > Clipboard`. Free
//! functions over a [`PictureView`] (its own bridge, so the `PictureView`
//! declaration list does not grow). One clipboard serves every open document,
//! so a copy in one tab pastes into another; the shell mirrors it to the system
//! clipboard through `clipboard_export` / `clipboard_import`. Copy and Purge
//! record no history; Cut, Clear, and each paste record exactly one state, and
//! every refusal records nothing.
//!
//! [`PictureView`]: super::qobject::PictureView

mod imp;
mod transfer;

use super::qobject::PictureView;
pub(super) use imp::*;
use transfer::*;

#[cxx_qt::bridge]
pub mod ffi {
    /// Which Edit paste command runs.
    #[namespace = "pictura"]
    enum PasteKind {
        Plain,
        InPlace,
        Into,
        Outside,
    }

    /// Where a drop into another document places its copies: `Keep` their
    /// source positions (a Layers-panel drag), `Offset` them by the pointer's
    /// travel, `Centre` them on the canvas (a Move-tool drop on a tab), or
    /// `Shift`: keep a same-size document's position, else centre.
    #[namespace = "pictura"]
    enum DropPlacement {
        Keep,
        Offset,
        Centre,
        Shift,
    }

    unsafe extern "C++" {
        include!("cxx-qt-lib/qstring.h");
        type QString = cxx_qt_lib::QString;
        include!("cxx-qt-lib/qstringlist.h");
        type QStringList = cxx_qt_lib::QStringList;

        include!("pictura_app/src/cxxqt_object.cxxqt.h");
        #[namespace = "pictura"]
        type PictureView = super::PictureView;
    }

    #[namespace = "pictura"]
    extern "Rust" {
        /// `Copy` (`merged == false`) / `Copy Merged`: replace the clipboard with the selected pixels of the layer at `path` or of the visible composite; the whole layer/canvas without a selection. No history; false (clipboard kept) when nothing is copied.
        fn clipboard_copy(view: Pin<&mut PictureView>, path: &QString, merged: bool) -> bool;

        /// `Cut`: `Copy` then `Clear` as one "Cut" state; false without mutating on either refusal.
        fn clipboard_cut(view: Pin<&mut PictureView>, path: &QString) -> bool;

        /// `Clear`: erase the selection (the whole layer without one) from the layer at `path`; one "Clear" state; false on a lock or when nothing changes.
        fn clipboard_clear(view: Pin<&mut PictureView>, path: &QString) -> bool;

        /// Paste the clipboard as a new layer above `path`: Plain and InPlace at the clip's own document rect, Into centred on the selection bounds, Outside centred on document point `(centre_x, centre_y)`. Every paste deselects into the reselect store; Into/Outside also mask by the selection. One state; returns the new path or empty.
        fn clipboard_paste(
            view: Pin<&mut PictureView>,
            path: &QString,
            kind: PasteKind,
            centre_x: f64,
            centre_y: f64,
        ) -> QString;

        /// Whether the clipboard holds a copy.
        fn clipboard_has_contents() -> bool;

        /// The copy as packed straight RGBA (selection folded into alpha) for the system clipboard; empty with zero dimensions when there is none.
        fn clipboard_export(width: &mut i32, height: &mut i32) -> Vec<u8>;

        /// Replace the copy with another application's packed straight RGBA image, placed at the canvas origin; false (copy kept) for a zero dimension or a short buffer.
        fn clipboard_import(width: i32, height: i32, rgba: &[u8]) -> bool;

        /// `Purge > Clipboard`: drop the copy. Not undoable.
        fn clipboard_purge();

        /// Deep-copy each layer at `paths` of `source` into `view` at the New Layer position of `dest_anchor` — a Layers-panel or Move-tool drag onto another document. Source order is preserved for a sibling and a group anchor; `source_anchor` picks the active copy (the topmost copy when it was not copied). Duplicates are dropped and all paths resolve before the first insert; `paths` must not contain a node and its selected ancestor. `source` and `view` must be different documents. A different color mode or bit depth converts the copies to `view`'s; a Bitmap, Indexed, Duotone, or Multichannel `view` of another mode refuses and names its mode (`"indexed"`, ...) in `refused_mode`, which reads `"conversion"` when the engine cannot convert the copies. The copies are placed by `placement` (`dx`, `dy` for `Offset`). One "Duplicate Layer" state; returns the new paths in source order, or empty when nothing is copied.
        #[allow(clippy::too_many_arguments)]
        fn copy_layers_from_document(
            view: Pin<&mut PictureView>,
            source: &PictureView,
            paths: &QStringList,
            dest_anchor: &QString,
            source_anchor: &QString,
            placement: DropPlacement,
            dx: i32,
            dy: i32,
            refused_mode: &mut QString,
        ) -> QStringList;

        /// Why a copy from `source` into `view` would be refused by mode: the destination mode's key (`"indexed"`, ...) when it is a Bitmap, Indexed, Duotone, or Multichannel document of another mode, else empty. A drag checks it while hovering.
        fn copy_refusal(view: &PictureView, source: &PictureView) -> QString;

        /// Copy the pixels the live selection of `source` covers on its active layer into `view` as a new `Layer N` at the New Layer position of `dest_anchor` — a Move-tool drag of selected pixels onto another document — converted and refused as `copy_layers_from_document` does, placed by `placement`. One "Duplicate Layer" state; returns the new path, or empty when nothing is copied.
        fn copy_selection_from_document(
            view: Pin<&mut PictureView>,
            source: &PictureView,
            dest_anchor: &QString,
            placement: DropPlacement,
            dx: i32,
            dy: i32,
            refused_mode: &mut QString,
        ) -> QString;
    }
}
