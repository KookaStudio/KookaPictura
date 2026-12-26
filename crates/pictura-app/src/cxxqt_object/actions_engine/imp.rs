use core::pin::Pin;
use cxx_qt::CxxQtType;
use cxx_qt_lib::QString;
use pictura_script::engine::ActionsEngine;

#[derive(Default)]
pub struct ActionsEngineRust {
    pub(super) engine: ActionsEngine,
    pub(super) image_processor_job: Option<super::image_processor_ops::ImageProcessorJob>,
    pub(super) image_processor_open_sources:
        Vec<crate::cxxqt_object::helpers::image_processor_open_sources::OpenProcessorSource>,
}

pub(in crate::cxxqt_object) fn q(value: &str) -> QString {
    QString::from(value)
}

impl super::ffi::ActionsEngine {
    pub(super) fn engine_mut(self: Pin<&mut Self>) -> &mut ActionsEngine {
        &mut self.rust_mut().get_mut().engine
    }

    pub(super) fn update(
        mut self: Pin<&mut Self>,
        change: impl FnOnce(&mut ActionsEngine) -> bool,
    ) -> bool {
        let changed = change(self.as_mut().engine_mut());
        if changed {
            self.as_mut().changed();
        }
        changed
    }
}
