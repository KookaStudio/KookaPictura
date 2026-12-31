use super::*;

use super::super::export::ffi::{SaveControls, SaveFormatOptions};
use super::super::open_jobs::ExrSource;
use super::super::picture::picture_rgba;
use core::pin::Pin;
use cxx_qt::CxxQtType;
use cxx_qt_lib::QString;
use pictura_codec::{ColorReduction, Dither, PaletteOptions, SaveKind};

/// The typed Save As kind and options accepted by the dialogs.
#[derive(Clone, Debug, Default)]
pub(in crate::cxxqt_object) struct SaveSettings {
    pub kind: i32,
    pub options: pictura_codec::SaveOptions,
    pub copy_only: bool,
    pub save_once: bool,
    pub transient_embed_profile: Option<bool>,
}

fn save_settings(kind: i32, fields: &SaveFormatOptions, controls: &SaveControls) -> SaveSettings {
    let jpeg2000 = matches!(
        SaveKind::from_code(kind),
        Some(SaveKind::Jp2 | SaveKind::J2k)
    );
    let copy_only = jpeg2000 && controls.copy_only;
    let save_once = jpeg2000 && !copy_only && controls.save_once;
    SaveSettings {
        kind,
        options: fields.codec_options(),
        copy_only,
        save_once,
        transient_embed_profile: ((copy_only || save_once) && controls.has_embed_profile)
            .then_some(controls.embed_profile),
    }
}

pub fn clear_transient_save_options(mut view: Pin<&mut PictureView>) {
    view.as_mut().rust_mut().save.transient = None;
}

pub fn set_save_options(
    mut view: Pin<&mut PictureView>,
    kind: i32,
    options: &SaveFormatOptions,
    controls: &SaveControls,
) {
    view.as_mut().rust_mut().save.stage(kind, options, controls);
}

/// The options the Qt-boundary encoder honors for the next raster save. `-1`
/// means "use the format default".
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub(in crate::cxxqt_object) struct SaveRasterOptions {
    /// JPEG/TIFF quality on Qt's 0-100 scale, already mapped from CS6's 0-12.
    pub(in crate::cxxqt_object) quality: i32,
    /// PNG zlib level (0-9) or the Qt TIFF compression enum (0/1/5).
    pub(in crate::cxxqt_object) compression: i32,
    pub(in crate::cxxqt_object) optimized: bool,
    pub(in crate::cxxqt_object) progressive: bool,
    /// A matte colour as `0xRRGGBB`, or -1 to keep alpha (and flatten JPEG/BMP
    /// onto opaque white).
    pub(in crate::cxxqt_object) matte: i32,
}

impl Default for SaveRasterOptions {
    fn default() -> Self {
        Self {
            quality: -1,
            compression: -1,
            optimized: false,
            progressive: false,
            matte: -1,
        }
    }
}

/// The palette settings the engine GIF encoder uses for the next GIF save.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub(in crate::cxxqt_object) struct SaveGifOptions {
    /// 0 Exact, 1 Web, 2 Local Perceptual, 3 Local Selective, 4 Local Adaptive.
    pub(in crate::cxxqt_object) palette: i32,
    pub(in crate::cxxqt_object) colors: i32,
    /// 0 None, 1 Diffusion, 2 Pattern, 3 Noise.
    pub(in crate::cxxqt_object) dither: i32,
    pub(in crate::cxxqt_object) amount: i32,
    pub(in crate::cxxqt_object) interlaced: bool,
}

impl Default for SaveGifOptions {
    fn default() -> Self {
        Self {
            palette: 2,
            colors: 256,
            dither: 1,
            amount: 75,
            interlaced: false,
        }
    }
}

impl SaveGifOptions {
    /// The engine palette options for these dialog values. The GIF save and
    /// the GIF save preview both use this mapping so they cannot drift.
    pub(in crate::cxxqt_object) fn palette_options(self) -> PaletteOptions {
        let reduction = match self.palette {
            0 => ColorReduction::Adaptive,
            1 => ColorReduction::Restrictive,
            2 => ColorReduction::Perceptual,
            3 => ColorReduction::Selective,
            _ => ColorReduction::Adaptive,
        };
        let colors = match self.palette {
            0 => 256,
            1 => 216,
            _ => self.colors,
        };
        let dither = match (self.palette, self.dither) {
            (0, _) => Dither::None,
            (_, 1) => Dither::Diffusion,
            (_, 2) => Dither::Pattern,
            (_, 3) => Dither::Noise,
            _ => Dither::None,
        };
        PaletteOptions {
            reduction,
            colors: colors.clamp(2, 256) as u16,
            dither,
            amount: self.amount.clamp(0, 100) as u8,
            transparency: false,
            mapped_transparency: false,
            matte: [255, 255, 255],
        }
    }
}

fn jpeg_raster_settings(o: &SaveFormatOptions) -> SaveRasterOptions {
    SaveRasterOptions {
        quality: save_jpeg_quality_percent(o.jpeg_quality),
        optimized: o.jpeg_format != 0,
        progressive: o.jpeg_format == 2,
        matte: o.jpeg_matte,
        ..Default::default()
    }
}

pub fn raster_preview_bytes(
    view: &PictureView,
    format: &QString,
    quality: i32,
    compression: i32,
    optimized: bool,
    progressive: bool,
    matte: i32,
) -> Vec<u8> {
    let rust = view.rust();
    let Some(doc) = rust.session.doc.as_ref() else {
        return Vec::new();
    };
    let rgba = picture_rgba(doc, rust, false);
    let format = format.to_string();
    super::super::export::ffi::encode_image_bytes(
        &rgba,
        doc.width as i32,
        doc.height as i32,
        &format,
        quality,
        100,
        compression,
        optimized,
        progressive,
        matte,
    )
}

pub fn save_format_count() -> i32 {
    pictura_codec::SaveFormat::ALL.len() as i32
}

pub fn save_format_name(id: i32) -> QString {
    pictura_codec::SaveFormat::from_id(id)
        .map_or_else(QString::default, |format| QString::from(format.name()))
}

/// The catalog ordinal a typed suffix names, or -1. Alias-only, so `.dcs` stays
/// unknown.
pub fn save_format_id_for_suffix(suffix: &str) -> i32 {
    pictura_codec::SaveFormat::from_suffix(suffix).map_or(-1, pictura_codec::SaveFormat::id)
}

/// The catalog ordinal a remembered source name or suffix names, or -1. Unlike
/// the suffix lookup, this accepts identity names, so `"dcs"` finds DCS.
pub fn save_format_id_for_source_name(name: &str) -> i32 {
    pictura_codec::SaveFormat::from_source_name(name).map_or(-1, pictura_codec::SaveFormat::id)
}

/// The policy flags for a catalog ordinal; 0 when the id is unknown.
pub fn save_format_flags(id: i32) -> u32 {
    pictura_codec::SaveFormat::from_id(id).map_or(0, pictura_codec::SaveFormat::flags)
}

/// The options wire code for a catalog ordinal; 0 when it opens no dialog.
pub fn save_format_code(id: i32) -> i32 {
    pictura_codec::SaveFormat::from_id(id).map_or(0, pictura_codec::SaveFormat::code)
}

/// The canonical extension for a catalog ordinal; empty when unknown.
pub fn save_format_canonical(id: i32) -> QString {
    pictura_codec::SaveFormat::from_id(id).map_or(QString::from(""), |format| {
        QString::from(format.canonical())
    })
}

/// The lowercase aliases for a catalog ordinal as one space-separated string.
pub fn save_format_aliases(id: i32) -> QString {
    pictura_codec::SaveFormat::from_id(id).map_or(QString::from(""), |format| {
        QString::from(format.aliases_text().as_str())
    })
}

/// Save `path` with a format the shell resolved. `format_id` is a catalog
/// ordinal; `-1` resolves from the path. `copy` skips the path and modified
/// bookkeeping.
pub fn save_document_format(
    mut view: Pin<&mut PictureView>,
    path: &QString,
    format_id: i32,
    copy: bool,
) -> bool {
    view.as_mut().save_as_format(path, format_id, copy)
}

pub fn source_save_options(
    view: &PictureView,
    path: &QString,
    options: &SaveFormatOptions,
) -> SaveFormatOptions {
    let mut options = *options;
    if let Some(source) = ExrSource::at(&view.rust().save.exr_source, &path.to_string()) {
        let own = source.options();
        options.exr_half = own.half;
        options.exr_compression = i32::from(own.compression);
    }
    options
}

pub fn save_overwrite_loses(view: &PictureView, path: &QString) -> QString {
    ExrSource::at(&view.rust().save.exr_source, &path.to_string())
        .and_then(ExrSource::overwrite_loses)
        .map(QString::from)
        .unwrap_or_default()
}

#[derive(Default)]
pub(in crate::cxxqt_object) struct SaveState {
    /// The OpenEXR file the document was opened from or last saved to.
    pub(in crate::cxxqt_object) exr_source: Option<ExrSource>,
    /// The last Embed Color Profile choice accepted for this document.
    embed_profile: Option<bool>,
    /// Whether the next native save writes a thumbnail; `None` keeps what the
    /// file had.
    image_preview: Option<bool>,
    /// The raster format options the next save of this document uses, set by the
    /// per-format options dialog (`save_format.rs`); `None` uses the defaults.
    raster: Option<SaveRasterOptions>,
    /// Typed Save As kind and options for the engine writers.
    options: Option<SaveSettings>,
    transient: Option<SaveSettings>,
    /// The GIF palette settings the next GIF save of this document uses.
    gif: Option<SaveGifOptions>,
}

impl SaveState {
    pub(in crate::cxxqt_object) fn reset_for_document(&mut self) {
        *self = Self::default();
    }
    pub(in crate::cxxqt_object) fn stage(
        &mut self,
        kind: i32,
        options: &SaveFormatOptions,
        controls: &SaveControls,
    ) {
        let o = normalize_save_options(*options);
        let settings = save_settings(kind, &o, controls);
        if settings.copy_only || settings.save_once {
            self.transient = Some(settings);
            return;
        }
        self.transient = None;
        self.options = Some(settings);
        let raster = match SaveKind::from_code(kind) {
            Some(SaveKind::Jpeg) => jpeg_raster_settings(&o),
            Some(SaveKind::Gif) => {
                self.gif = Some(SaveGifOptions {
                    palette: o.gif_palette,
                    colors: o.gif_colors,
                    dither: o.gif_dither,
                    amount: o.gif_amount,
                    interlaced: o.gif_row_order == 1,
                });
                return;
            }
            Some(SaveKind::Png) => SaveRasterOptions {
                compression: o.png_compression,
                ..Default::default()
            },
            Some(SaveKind::Bmp) => SaveRasterOptions::default(),
            Some(SaveKind::Tiff) => SaveRasterOptions {
                quality: if o.tiff_compression == 4 {
                    save_jpeg_quality_percent(o.tiff_jpeg_quality)
                } else {
                    -1
                },
                compression: o.tiff_compression,
                matte: if o.tiff_transparency { -1 } else { 0xFFFFFF },
                ..Default::default()
            },
            _ => return,
        };
        self.raster = Some(raster);
    }
    pub(in crate::cxxqt_object) fn take_matching(
        &mut self,
        kind: pictura_codec::SaveKind,
        commit: bool,
    ) -> Option<SaveSettings> {
        self.transient.take_if(|settings| {
            settings.kind == kind.code()
                && if commit {
                    settings.save_once
                } else {
                    settings.copy_only
                }
        })
    }
    pub(in crate::cxxqt_object) fn options(&self) -> &Option<SaveSettings> {
        &self.options
    }
    pub(in crate::cxxqt_object) fn embed_profile(&self) -> Option<bool> {
        self.embed_profile
    }
    pub(in crate::cxxqt_object) fn set_embed_profile(&mut self, value: bool) {
        self.embed_profile = Some(value);
    }
    pub(in crate::cxxqt_object) fn image_preview(&self) -> Option<bool> {
        self.image_preview
    }
    pub(in crate::cxxqt_object) fn set_image_preview(&mut self, value: bool) {
        self.image_preview = Some(value);
    }
    pub(in crate::cxxqt_object) fn raster(&self) -> Option<SaveRasterOptions> {
        self.raster
    }
    pub(in crate::cxxqt_object) fn gif(&self) -> Option<SaveGifOptions> {
        self.gif
    }
    #[cfg(test)]
    pub(in crate::cxxqt_object) fn has_transient(&self) -> bool {
        self.transient.is_some()
    }
}

#[cfg(test)]
mod tests {
    use super::super::super::export::ffi::Jpeg2000Options;
    use super::*;
    use pictura_codec::{SaveFormat, FLAG_KEEPS_LAYERS};

    #[test]
    fn save_format_queries_match_the_catalog() {
        assert_eq!(save_format_count() as usize, SaveFormat::ALL.len());
        assert_eq!(save_format_name(SaveFormat::Dcs.id()).to_string(), "dcs");
        assert_eq!(save_format_name(-1).to_string(), "");
        assert_eq!(save_format_id_for_suffix("PNG"), SaveFormat::Png.id());
        assert_eq!(save_format_id_for_suffix("dcs"), -1);
        assert_eq!(save_format_id_for_source_name("dcs"), SaveFormat::Dcs.id());
        assert_eq!(
            save_format_flags(SaveFormat::Tiff.id()) & FLAG_KEEPS_LAYERS,
            FLAG_KEEPS_LAYERS
        );
        assert_eq!(save_format_code(SaveFormat::Jpeg.id()), 1);
        assert_eq!(
            save_format_canonical(SaveFormat::Tiff.id()).to_string(),
            ".tif"
        );
        assert_eq!(
            save_format_aliases(SaveFormat::Jpeg.id()).to_string(),
            "jpg jpeg jpe"
        );
        assert_eq!(save_format_id_for_suffix("xyz"), -1);
        assert_eq!(save_format_id_for_source_name("xyz"), -1);
        assert_eq!(save_format_flags(-1), 0);
        assert_eq!(save_format_code(-1), 0);
    }

    #[test]
    fn default_options_are_unset() {
        let options = SaveRasterOptions::default();
        assert_eq!(options.quality, -1);
        assert_eq!(options.compression, -1);
        assert!(!options.optimized);
        assert!(!options.progressive);
        assert_eq!(options.matte, -1);
    }

    #[test]
    fn avif_save_options_from_dialog() {
        let kind = pictura_codec::SaveKind::Avif.code();
        let mut fields = default_save_options();
        let settings = |fields: &SaveFormatOptions| {
            save_settings(
                kind,
                &normalize_save_options(*fields),
                &SaveControls::default(),
            )
            .options
            .avif
        };
        assert_eq!(settings(&fields), pictura_codec::AvifOptions::default());
        fields.avif_quality = 37;
        fields.avif_speed = 9;
        fields.avif_lossless = true;
        fields.avif_chroma444 = false;
        let o = settings(&fields);
        assert_eq!(
            (o.quality, o.speed, o.lossless, o.chroma444),
            (37, 9, true, false)
        );
        fields.avif_quality = 400;
        fields.avif_speed = -3;
        let o = settings(&fields);
        assert_eq!((o.quality, o.speed), (100, 0));
    }

    #[test]
    fn exr_save_options_from_dialog() {
        let kind = pictura_codec::SaveKind::Exr.code();
        let mut fields = default_save_options();
        let settings = |fields: &SaveFormatOptions| {
            save_settings(
                kind,
                &normalize_save_options(*fields),
                &SaveControls::default(),
            )
            .options
            .exr
        };
        assert_eq!(settings(&fields), pictura_codec::ExrOptions::default());
        fields.exr_half = true;
        fields.exr_compression = 4;
        let o = settings(&fields);
        assert_eq!((o.half, o.compression), (true, 4));
        for (given, used) in [(400, 9), (-3, 0)] {
            fields.exr_compression = given;
            assert_eq!(settings(&fields).compression, used);
        }
    }

    #[test]
    fn jpeg_raster_options() {
        for (jpeg_format, optimized, progressive) in
            [(0, false, false), (1, true, false), (2, true, true)]
        {
            let fields = SaveFormatOptions {
                jpeg_format,
                jpeg_matte: 0xCC3300,
                jpeg_quality: 6,
                ..default_save_options()
            };
            let raster = jpeg_raster_settings(&fields);
            assert_eq!(raster.optimized, optimized);
            assert_eq!(raster.progressive, progressive);
            assert_eq!(raster.matte, 0xCC3300);
            assert_eq!(raster.quality, 81);
        }
        assert_eq!(jpeg_raster_settings(&default_save_options()).matte, -1);
    }

    #[test]
    fn save_schema_bounds() {
        for (input, depth, resolution, tile, target) in [
            (i32::MIN, 16, 16, 0, 0),
            (16, 16, 16, 16, 16),
            (24, 24, 32, 24, 24),
            (i32::MAX, 32, 32, 32768, 1048576),
        ] {
            let mut fields = default_save_options();
            fields.tga_depth = input;
            fields.pict_resolution = input;
            fields.jpeg2000.tile_size = input;
            fields.jpeg2000.target_kib = input;
            fields.png_compression = input;
            let o =
                save_settings(1, &normalize_save_options(fields), &SaveControls::default()).options;
            assert_eq!((o.tga_depth, o.pict_resolution), (depth, resolution));
            assert_eq!(
                (o.jpeg2000_tile_size, o.jpeg2000_target_kib),
                (tile, target)
            );
            assert!(o.png_compression <= 9);
        }
    }

    #[test]
    fn jpeg2000_transient_controls() {
        let kind = pictura_codec::SaveKind::Jp2.code();
        let mut fields = default_save_options();
        let defaults = save_settings(kind, &fields, &SaveControls::default()).options;
        assert!(defaults.jpeg2000_lossless && defaults.jpeg2000_transparency);
        assert!(!defaults.jpeg2000_xmp && !defaults.jpeg2000_exif);
        assert!(!pictura_codec::SaveOptions::default().jpeg2000_explicit);
        fields.jpeg2000 = Jpeg2000Options {
            lossless: false,
            quality: 31,
            target_kib: 256,
            wavelet: 2,
            tile_size: 128,
            progression: 4,
            xmp: true,
            exif: true,
            transparency: false,
        };
        let mut controls = SaveControls {
            copy_only: true,
            save_once: false,
            has_embed_profile: true,
            embed_profile: false,
        };
        let copy = save_settings(kind, &fields, &controls);
        let o = copy.options;
        assert!(o.jpeg2000_explicit);
        assert!(!o.jpeg2000_lossless);
        assert_eq!((o.jpeg2000_quality, o.jpeg2000_target_kib), (31, 256));
        assert_eq!(
            (
                o.jpeg2000_wavelet,
                o.jpeg2000_tile_size,
                o.jpeg2000_progression
            ),
            (2, 128, 4)
        );
        assert!(o.jpeg2000_xmp && o.jpeg2000_exif);
        assert!(!o.jpeg2000_transparency);
        assert!(copy.copy_only);
        assert_eq!(copy.transient_embed_profile, Some(false));
        assert!(!save_settings(4, &fields, &controls).copy_only);
        controls.copy_only = false;
        controls.save_once = true;
        controls.embed_profile = true;
        let once = save_settings(pictura_codec::SaveKind::J2k.code(), &fields, &controls);
        assert!(once.save_once && !once.copy_only);
        assert_eq!(once.transient_embed_profile, Some(true));
        controls.save_once = false;
        let ordinary = save_settings(kind, &fields, &controls);
        assert!(!ordinary.copy_only);
        assert_eq!(ordinary.transient_embed_profile, None);
    }

    #[test]
    fn typed_save_options_from_dialog() {
        let fields = SaveFormatOptions {
            png_compression: 100,
            png_interlace: 1,
            bmp_depth: 8,
            bmp_rle: true,
            tiff_compression: 3,
            tiff_pixel_order: 1,
            gif_row_order: 1,
            eps_preview: 1,
            eps_encoding: 0,
            dcs_version: 1,
            raw_header: 16,
            raw_interleave: 1,
            tga_depth: 32,
            tga_rle: true,
            cineon_bits: 10,
            ..default_save_options()
        };
        let settings = save_settings(10, &fields, &SaveControls::default());
        assert_eq!(settings.options.png_compression, 9);
        assert!(settings.options.png_interlace);
        assert_eq!(settings.options.bmp_depth, 8);
        assert_eq!(settings.options.tiff_compression, 3);
        assert!(settings.options.gif_interlaced);
        assert_eq!(settings.options.eps_preview, 1);
        assert_eq!(settings.options.dcs_version, 1);
        assert_eq!(settings.options.raw_header, 16);
        assert_eq!(settings.options.tga_depth, 32);
    }
}
