//! Per-open output choices are separate from reusable develop settings.

use super::{imp::raw_document, store::RECORD_LIMIT, PictureView};
use crate::cxxqt_object::helpers::safe_io;
use core::pin::Pin;
use cxx_qt::CxxQtType;
use cxx_qt_lib::QString;
use pictura_codec::{DevelopedRgb, ImageBudget};
use pictura_color::{convert_space_16, Intent, Profile};
use pictura_core::Document;
use pictura_ops::resize::{axis_taps, source_coord, Resample};
use rayon::prelude::*;
use std::path::Path;

#[derive(Clone, Default)]
pub(super) struct Workflow {
    profile: Option<Vec<u8>>,
    eight: bool,
    width: usize,
    height: usize,
    ppi: u16,
    target: u8,
    amount: u8,
    enhance: bool,
}

impl Workflow {
    pub(super) fn parse(text: &str, budget: ImageBudget) -> Option<Self> {
        #[derive(serde::Deserialize)]
        struct Options {
            profile: String,
            depth: u8,
            width: u32,
            height: u32,
            ppi: u16,
            target: u8,
            amount: u8,
            enhance: bool,
        }
        let o: Options = serde_json::from_str(text).ok()?;
        let pixels = u64::from(o.width) * u64::from(o.height);
        if !matches!(o.depth, 8 | 16)
            || (o.width == 0) != (o.height == 0)
            || o.width.max(o.height) > budget.max_dimension
            || pixels > budget.max_alloc_bytes / 8
            || pixels > budget.max_document_bytes / 32
            || o.ppi > 9999
            || o.target > 3
            || !(1..=3).contains(&o.amount)
        {
            return None;
        }
        let profile = if o.profile == "sRGB" {
            None
        } else {
            let path = Path::new(&o.profile);
            if !path.is_absolute() {
                return None;
            }
            let bytes = safe_io::read_regular_capped(path, 16 * 1024 * 1024).ok()?;
            if bytes.get(16..20)? != b"RGB " {
                return None;
            }
            convert(&bytes, &[0; 3]).ok()?;
            Some(bytes)
        };
        Some(Self {
            profile,
            eight: o.depth == 8,
            width: o.width as usize,
            height: o.height as usize,
            ppi: o.ppi,
            target: o.target,
            amount: o.amount,
            enhance: o.enhance,
        })
    }

    pub(super) fn object_compatible(&self) -> bool {
        self.profile.is_none() && self.width == 0 && self.target == 0 && !self.enhance
    }

    pub(super) fn depth(&self) -> pictura_core::BitDepth {
        if self.eight {
            pictura_core::BitDepth::Eight
        } else {
            pictura_core::BitDepth::Sixteen
        }
    }

    pub(super) fn icc(&self) -> Vec<u8> {
        self.profile
            .clone()
            .unwrap_or_else(|| Profile::srgb().to_icc())
    }

    pub(super) fn resolution(&self, original: Option<f64>) -> Option<f64> {
        if self.ppi == 0 {
            original
        } else {
            Some(self.ppi.into())
        }
    }

    pub(super) fn set_resolution(&self, doc: &mut Document, original: Option<f64>) {
        if let Some(ppi) = self.resolution(original) {
            pictura_codec::set_document_resolution(
                doc,
                pictura_codec::Resolution { ppi, per_cm: false },
            );
        }
    }

    pub(super) fn render(&self, mut image: DevelopedRgb) -> Result<DevelopedRgb, String> {
        if self.enhance {
            // Local detail approximation on native samples before output resampling.
            sharpen(&mut image, 0.35);
        }
        if self.width != 0 && (image.width, image.height) != (self.width, self.height) {
            image = resize(&image, self.width, self.height);
        }
        if self.target != 0 {
            let strength = [0.0, 0.45, 0.95, 0.7][self.target as usize];
            sharpen(&mut image, strength * self.amount as f64 / 2.0);
        }
        if let Some(icc) = &self.profile {
            image.rgb = convert(icc, &image.rgb)?;
        }
        Ok(image)
    }

    pub(super) fn document(
        &self,
        name: &str,
        image: DevelopedRgb,
        original: Option<f64>,
        gpu: bool,
    ) -> Result<Document, String> {
        let image = self.render(image)?;
        self.output_document(name, &image, original, gpu)
    }

    pub(super) fn output_document(
        &self,
        name: &str,
        image: &DevelopedRgb,
        original: Option<f64>,
        gpu: bool,
    ) -> Result<Document, String> {
        let mut doc = raw_document(name, image, !self.eight, gpu)
            .ok_or("the developed image could not be built")?;
        pictura_codec::embed_document_icc(&mut doc, &self.icc());
        self.set_resolution(&mut doc, original);
        Ok(doc)
    }
}

fn convert(icc: &[u8], rgb: &[u16]) -> Result<Vec<u16>, String> {
    let dst = Profile::from_icc(icc).map_err(|e| e.to_string())?;
    convert_space_16(
        &Profile::srgb(),
        &dst,
        rgb,
        Intent::RelativeColorimetric,
        true,
    )
    .map_err(|e| e.to_string())
}

fn resize(src: &DevelopedRgb, width: usize, height: usize) -> DevelopedRgb {
    let taps = |n, dest| {
        let scale = n as f64 / dest as f64;
        let method = Resample::Automatic.for_axis(n, dest);
        (0..dest)
            .map(|i| axis_taps(source_coord(i, scale), n, method))
            .collect::<Vec<_>>()
    };
    let xs = taps(src.width, width);
    let ys = taps(src.height, height);
    let mut rgb = vec![0; width * height * 3];
    rgb.par_chunks_exact_mut(width * 3)
        .zip(ys)
        .for_each(|(row, y)| {
            for (out, x) in row.as_chunks_mut::<3>().0.iter_mut().zip(&xs) {
                let mut px = [0.0; 3];
                for j in 0..y.len {
                    for i in 0..x.len {
                        let start = 3 * (y.idx[j] * src.width + x.idx[i]);
                        let weight = y.weight[j] * x.weight[i];
                        for (c, v) in px.iter_mut().enumerate() {
                            *v += weight * f64::from(src.rgb[start + c]);
                        }
                    }
                }
                out.copy_from_slice(&px.map(|v| v.round() as u16));
            }
        });
    DevelopedRgb { width, height, rgb }
}

fn sharpen(image: &mut DevelopedRgb, amount: f64) {
    let stride = image.width * 3;
    let input = image.rgb.clone();
    image
        .rgb
        .par_chunks_exact_mut(stride)
        .enumerate()
        .for_each(|(y, row)| {
            let above = y.saturating_sub(1) * stride;
            let below = (y + 1).min(image.height - 1) * stride;
            for (i, v) in row.iter_mut().enumerate() {
                let left = if i < 3 { i } else { i - 3 };
                let right = if i + 3 >= stride { i } else { i + 3 };
                let blur = [above + i, below + i, y * stride + left, y * stride + right]
                    .map(|k| f64::from(input[k]))
                    .iter()
                    .sum::<f64>()
                    / 4.0;
                let sample = f64::from(*v);
                *v = (sample + amount * (sample - blur)).round() as u16;
            }
        });
}

pub fn raw_set_workflow(mut view: Pin<&mut PictureView>, json: &QString) -> bool {
    let Some(options) = Workflow::parse(&json.to_string(), super::super::imp::open_budget().0)
    else {
        return false;
    };
    let mut rust = view.as_mut().rust_mut();
    let Some(pending) = rust.opening.raw_mut() else {
        return false;
    };
    pending.workflow = options;
    true
}

pub fn raw_preset_to_xmp(settings: &QString) -> QString {
    let Ok(values) = pictura_codec::pictura_raw_from_text_checked(&settings.to_string()) else {
        return QString::default();
    };
    pictura_codec::pictura_raw_to_xmp(None, &values)
        .and_then(|bytes| String::from_utf8(bytes).ok())
        .map(QString::from)
        .unwrap_or_default()
}

pub fn raw_preset_from_xmp(xmp: &QString) -> QString {
    let packet = xmp.to_string();
    let bytes = packet.as_bytes();
    if bytes.len() as u64 > RECORD_LIMIT
        || !pictura_codec::raw_xmp_has_settings(bytes)
        || pictura_codec::validate_raw_settings_xmp(bytes).is_err()
    {
        return QString::default();
    }
    QString::from(pictura_codec::pictura_raw_to_text(
        &pictura_codec::pictura_raw_from_xmp(bytes),
    ))
}
