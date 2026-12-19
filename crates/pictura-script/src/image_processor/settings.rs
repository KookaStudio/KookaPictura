//! Versioned dialog settings exchanged through JSON.
use super::model::{ImageProcessorSettings, OutputSettings, ResizeBounds};
use serde::{Deserialize, Serialize};

#[derive(Clone, Debug, PartialEq, Eq, Serialize, Deserialize)]
#[serde(deny_unknown_fields)]
pub struct DialogSettings {
    pub version: u8,
    pub source: u8,
    pub set: String,
    pub action: String,
    #[serde(rename = "processorSourceFolder")]
    pub source_folder: String,
    #[serde(rename = "processorDestination")]
    pub destination: String,
    #[serde(rename = "processorCopyright")]
    pub copyright: String,
    #[serde(rename = "processorJpeg")]
    pub jpeg: bool,
    #[serde(rename = "processorPsd")]
    pub psd: bool,
    #[serde(rename = "processorTiff")]
    pub tiff: bool,
    #[serde(rename = "processorJpegResize")]
    pub jpeg_resize: bool,
    #[serde(rename = "processorPsdResize")]
    pub psd_resize: bool,
    #[serde(rename = "processorTiffResize")]
    pub tiff_resize: bool,
    #[serde(rename = "processorSrgb")]
    pub srgb: bool,
    #[serde(rename = "processorCompatibility")]
    pub compatibility: bool,
    #[serde(rename = "processorLzw")]
    pub lzw: bool,
    #[serde(rename = "processorAction")]
    pub run_action: bool,
    #[serde(rename = "processorIcc")]
    pub icc: bool,
    #[serde(rename = "processorRawSettings")]
    pub raw_settings: bool,
    #[serde(rename = "processorQuality")]
    pub quality: u8,
    #[serde(rename = "processorJpegWidth")]
    pub jpeg_width: u32,
    #[serde(rename = "processorJpegHeight")]
    pub jpeg_height: u32,
    #[serde(rename = "processorPsdWidth")]
    pub psd_width: u32,
    #[serde(rename = "processorPsdHeight")]
    pub psd_height: u32,
    #[serde(rename = "processorTiffWidth")]
    pub tiff_width: u32,
    #[serde(rename = "processorTiffHeight")]
    pub tiff_height: u32,
}

impl DialogSettings {
    pub fn from_json(json: &str) -> Result<Self, String> {
        let value: Self = serde_json::from_str(json).map_err(|error| error.to_string())?;
        if value.version != 1 || value.source > 1 || value.quality > 12 {
            return Err("Unsupported version, source, or JPEG quality".into());
        }
        for dimension in [
            value.jpeg_width,
            value.jpeg_height,
            value.psd_width,
            value.psd_height,
            value.tiff_width,
            value.tiff_height,
        ] {
            if !(1..=1_000_000).contains(&dimension) {
                return Err("Resize bounds must be between 1 and 1000000".into());
            }
        }
        if value.set.is_empty() && !value.action.is_empty() {
            return Err("An action must belong to a set".into());
        }
        Ok(value)
    }

    pub fn output_settings(&self) -> Result<ImageProcessorSettings, &'static str> {
        let output = |enabled: bool, resize: bool, width: u32, height: u32| OutputSettings {
            enabled,
            resize: resize.then_some(ResizeBounds { width, height }),
        };
        let settings = ImageProcessorSettings {
            jpeg: output(
                self.jpeg,
                self.jpeg_resize,
                self.jpeg_width,
                self.jpeg_height,
            ),
            psd: output(self.psd, self.psd_resize, self.psd_width, self.psd_height),
            tiff: output(
                self.tiff,
                self.tiff_resize,
                self.tiff_width,
                self.tiff_height,
            ),
            quality: self.quality,
            convert_srgb: self.srgb,
            maximize_compatibility: self.compatibility,
            tiff_lzw: self.lzw,
            copyright: self.copyright.clone(),
            include_icc: self.icc,
        };
        settings.validate()?;
        Ok(settings)
    }
}
