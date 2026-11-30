//! CC Dynamic Text: the options-bar menu's and the Properties panel's Dynamic
//! Text change, declared in the Warp Text bridge (`warp.rs`) beside the other
//! Type-menu layer reshaping. Each change re-sets the type layer and records
//! one "Dynamic Text" state.

mod imp;

pub(super) use imp::type_dynamic_commit;
