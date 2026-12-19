//! Prepare one output copy without mutating its source document.

use pictura_core::{BitDepth, ColorMode, Document};
use pictura_script::image_processor::model::{fit_dimensions, ImageProcessorSettings};

#[allow(dead_code)]
#[derive(Clone, Copy)]
pub(in crate::cxxqt_object) enum OutputFormat {
    Jpeg,
    Psd,
    Tiff,
}

pub(in crate::cxxqt_object) struct PreparedOutput {
    pub document: Document,
    _reservation: pictura_core::memory::Reservation<'static>,
}

#[allow(dead_code)]
pub(in crate::cxxqt_object) fn prepare_output(
    source: &Document,
    format: OutputFormat,
    settings: &ImageProcessorSettings,
    first_profile: Option<&pictura_codec::Profile>,
) -> Result<PreparedOutput, &'static str> {
    let options = match format {
        OutputFormat::Jpeg => &settings.jpeg,
        OutputFormat::Psd => &settings.psd,
        OutputFormat::Tiff => &settings.tiff,
    };
    if !options.enabled {
        return Err("Output format is not selected.");
    }
    if matches!(format, OutputFormat::Jpeg)
        && (pictura_render::document_color_mode(source) != ColorMode::Rgb
            || !matches!(
                pictura_render::document_bit_depth(source),
                BitDepth::Eight | BitDepth::Sixteen
            ))
    {
        return Err("JPEG requires an 8- or 16-bit RGB source.");
    }
    let bounds = match options.resize {
        Some(bounds) => fit_dimensions(source.width, source.height, bounds)
            .ok_or("Invalid resize dimensions.")?,
        None => (source.width, source.height),
    };
    let geometry = super::memory_gate::image_size_cost(source, bounds.0, bounds.1);
    let save = super::save_gate::save_cost(source);
    let extra = u64::from(source.width)
        .checked_mul(u64::from(source.height))
        .and_then(|pixels| pixels.checked_mul(32))
        .ok_or("Output memory estimate overflow.")?;
    let cost = super::memory_gate::CommitCost {
        working: geometry
            .working
            .checked_add(save.working)
            .and_then(|value| value.checked_add(extra))
            .ok_or("Output memory estimate overflow.")?,
        spillable: geometry
            .spillable
            .checked_add(save.spillable)
            .ok_or("Output memory estimate overflow.")?,
    };
    let reservation = super::save_gate::reserve_save_checked(&cost)
        .map_err(|_| "Not enough memory to prepare output.")?;
    let mut output = source.clone();
    if let Some(profile) = first_profile {
        if !pictura_codec::convert_document(&mut output, profile) {
            return Err("Could not convert the first-image profile.");
        }
    }
    if let Some(bounds) = options.resize {
        let (width, height) = fit_dimensions(output.width, output.height, bounds)
            .ok_or("Invalid resize dimensions.")?;
        if (width, height) != (output.width, output.height) {
            pictura_render::resize_document(
                &mut output,
                width,
                height,
                pictura_ops::Resample::Automatic,
            )
            .map_err(|_| "Could not resize the output.")?;
            pictura_render::DocumentComposite::new(&mut output)
                .refresh(pictura_render::CompositeScope::Full, false);
        }
    }
    if matches!(format, OutputFormat::Jpeg)
        && settings.convert_srgb
        && !pictura_codec::convert_document(&mut output, &pictura_codec::Profile::srgb())
    {
        return Err("Could not convert the JPEG profile to sRGB.");
    }
    if matches!(format, OutputFormat::Jpeg)
        && pictura_render::document_bit_depth(&output) == BitDepth::Sixteen
    {
        pictura_render::convert_bit_depth(&mut output, BitDepth::Eight)
            .map_err(|_| "Could not convert JPEG to 8 bits.")?;
    }
    if !settings.copyright.is_empty() {
        pictura_codec::set_iptc_fields(&mut output, &[(2, 116, settings.copyright.clone())]);
        if pictura_codec::read_metadata(&output)
            .iptc
            .text(2, 116)
            .as_deref()
            != Some(settings.copyright.as_str())
        {
            return Err("Could not update the copyright notice.");
        }
    }
    if !settings.include_icc {
        pictura_codec::strip_document_icc(&mut output);
    }
    Ok(PreparedOutput {
        document: output,
        _reservation: reservation,
    })
}

#[cfg(test)]
#[path = "image_processor_prepare_tests.rs"]
mod tests;
