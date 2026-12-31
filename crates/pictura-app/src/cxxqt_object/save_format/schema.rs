use super::super::export::ffi::{Jpeg2000Options, SaveFormatOptions};
use super::SaveGifOptions;
use pictura_codec::SaveOptions;

pub fn default_save_options() -> SaveFormatOptions {
    let o = SaveOptions::default();
    let gif = SaveGifOptions::default();
    SaveFormatOptions {
        jpeg_quality: 10,
        jpeg_format: 0,
        jpeg_scans: 3,
        jpeg_matte: -1,
        jpeg_preview: true,
        jpeg2000: Jpeg2000Options {
            lossless: o.jpeg2000_lossless,
            quality: i32::from(o.jpeg2000_quality),
            target_kib: o.jpeg2000_target_kib as i32,
            wavelet: i32::from(o.jpeg2000_wavelet),
            tile_size: o.jpeg2000_tile_size as i32,
            progression: i32::from(o.jpeg2000_progression),
            xmp: o.jpeg2000_xmp,
            exif: o.jpeg2000_exif,
            transparency: o.jpeg2000_transparency,
        },
        png_compression: i32::from(o.png_compression) * 100 / 9,
        png_interlace: i32::from(o.png_interlace),
        bmp_format: i32::from(o.bmp_os2),
        bmp_depth: i32::from(o.bmp_depth),
        bmp_rle: o.bmp_rle,
        bmp_flip: o.bmp_flip,
        bmp_advanced: i32::from(o.bmp_advanced),
        tiff_compression: i32::from(o.tiff_compression),
        tiff_jpeg_quality: i32::from(o.tiff_jpeg_quality),
        tiff_pixel_order: i32::from(o.tiff_pixel_order),
        tiff_byte_order: i32::from(o.tiff_byte_order_mac),
        tiff_layer_compression: i32::from(o.tiff_layer_compression),
        tiff_pyramid: o.tiff_pyramid,
        tiff_transparency: o.tiff_transparency,
        gif_row_order: i32::from(gif.interlaced),
        gif_palette: gif.palette,
        gif_colors: gif.colors,
        gif_dither: gif.dither,
        gif_amount: gif.amount,
        eps_preview: i32::from(o.eps_preview),
        eps_encoding: i32::from(o.eps_encoding),
        eps_jpeg_quality: i32::from(o.eps_jpeg_quality),
        eps_halftone: o.eps_halftone,
        eps_transfer: o.eps_transfer,
        eps_transparent_whites: o.eps_transparent_whites,
        eps_ps_color_management: o.eps_ps_color_management,
        eps_vector_data: o.eps_vector_data,
        eps_interpolation: o.eps_interpolation,
        dcs_version: i32::from(o.dcs_version),
        dcs_preview: i32::from(o.dcs_preview),
        raw_header: o.raw_header as i32,
        raw_interleave: i32::from(!o.raw_interleaved),
        tga_depth: i32::from(o.tga_depth),
        tga_rle: o.tga_rle,
        cineon_bits: i32::from(o.cineon_bits),
        pict_resolution: i32::from(o.pict_resolution),
        pict_compression: i32::from(o.pict_compression),
        avif_quality: i32::from(o.avif.quality),
        avif_speed: i32::from(o.avif.speed),
        avif_lossless: o.avif.lossless,
        avif_chroma444: o.avif.chroma444,
        exr_half: o.exr.half,
        exr_compression: i32::from(o.exr.compression),
    }
}

pub fn normalize_save_options(mut o: SaveFormatOptions) -> SaveFormatOptions {
    o.jpeg_quality = o.jpeg_quality.clamp(0, 12);
    o.jpeg_format = o.jpeg_format.clamp(0, 2);
    o.jpeg_scans = o.jpeg_scans.clamp(1, 100);
    o.jpeg2000.quality = o.jpeg2000.quality.clamp(0, 100);
    o.jpeg2000.target_kib = o.jpeg2000.target_kib.clamp(0, 1048576);
    o.jpeg2000.wavelet = o.jpeg2000.wavelet.clamp(0, 2);
    o.jpeg2000.progression = o.jpeg2000.progression.clamp(0, 5);
    o.png_compression = o.png_compression.clamp(0, 100);
    o.png_interlace = o.png_interlace.clamp(0, 1);
    o.bmp_format = o.bmp_format.clamp(0, 1);
    o.bmp_depth = o.bmp_depth.clamp(1, 32);
    o.bmp_advanced = o.bmp_advanced.clamp(0, 2);
    o.tiff_compression = o.tiff_compression.clamp(0, 4);
    o.tiff_jpeg_quality = o.tiff_jpeg_quality.clamp(0, 12);
    o.tiff_pixel_order = o.tiff_pixel_order.clamp(0, 1);
    o.tiff_byte_order = o.tiff_byte_order.clamp(0, 1);
    o.tiff_layer_compression = o.tiff_layer_compression.clamp(0, 2);
    o.gif_row_order = o.gif_row_order.clamp(0, 1);
    o.gif_palette = o.gif_palette.clamp(0, 4);
    o.gif_colors = o.gif_colors.clamp(2, 256);
    o.gif_dither = o.gif_dither.clamp(0, 3);
    o.gif_amount = o.gif_amount.clamp(0, 100);
    o.eps_preview = o.eps_preview.clamp(0, 2);
    o.eps_encoding = o.eps_encoding.clamp(0, 3);
    o.eps_jpeg_quality = o.eps_jpeg_quality.clamp(0, 12);
    o.dcs_version = o.dcs_version.clamp(1, 2);
    o.dcs_preview = o.dcs_preview.clamp(0, 2);
    o.raw_interleave = o.raw_interleave.clamp(0, 1);
    o.tga_depth = o.tga_depth.clamp(16, 32);
    o.cineon_bits = o.cineon_bits.clamp(1, 16);
    o.pict_compression = o.pict_compression.clamp(0, 4);
    o.avif_quality = o.avif_quality.clamp(0, 100);
    o.avif_speed = o.avif_speed.clamp(0, 10);
    o.exr_compression = o
        .exr_compression
        .clamp(0, i32::from(pictura_codec::ExrOptions::MAX_COMPRESSION));
    o.jpeg2000.tile_size = o.jpeg2000.tile_size.clamp(0, 32768);
    o.raw_header = o.raw_header.max(0);
    o.pict_resolution = if o.pict_resolution <= 16 { 16 } else { 32 };
    o
}

pub fn save_jpeg_quality_percent(quality: i32) -> i32 {
    i32::from(pictura_codec::jpeg_quality_percent(
        quality.clamp(0, 12) as u8
    ))
}

impl SaveFormatOptions {
    pub(super) fn codec_options(&self) -> SaveOptions {
        let j = self.jpeg2000;
        SaveOptions {
            jpeg2000_explicit: true,
            jpeg2000_lossless: j.lossless,
            jpeg2000_quality: j.quality as u8,
            jpeg2000_target_kib: j.target_kib as u32,
            jpeg2000_wavelet: j.wavelet as u8,
            jpeg2000_tile_size: j.tile_size as u32,
            jpeg2000_progression: j.progression as u8,
            jpeg2000_xmp: j.xmp,
            jpeg2000_exif: j.exif,
            jpeg2000_transparency: j.transparency,
            png_compression: (self.png_compression * 9 / 100) as u8,
            png_interlace: self.png_interlace != 0,
            bmp_os2: self.bmp_format == 1,
            bmp_depth: self.bmp_depth as u8,
            bmp_rle: self.bmp_rle,
            bmp_flip: self.bmp_flip,
            bmp_advanced: self.bmp_advanced as u8,
            tiff_compression: self.tiff_compression as u8,
            tiff_jpeg_quality: self.tiff_jpeg_quality as u8,
            tiff_pixel_order: self.tiff_pixel_order != 0,
            tiff_byte_order_mac: self.tiff_byte_order != 0,
            tiff_layer_compression: self.tiff_layer_compression as u8,
            tiff_pyramid: self.tiff_pyramid,
            tiff_transparency: self.tiff_transparency,
            gif_interlaced: self.gif_row_order != 0,
            tga_depth: self.tga_depth as u8,
            tga_rle: self.tga_rle,
            raw_header: self.raw_header as u32,
            raw_interleaved: self.raw_interleave == 0,
            cineon_bits: self.cineon_bits as u8,
            pict_resolution: self.pict_resolution as u8,
            pict_compression: self.pict_compression as u8,
            eps_preview: self.eps_preview as u8,
            eps_encoding: self.eps_encoding as u8,
            eps_jpeg_quality: self.eps_jpeg_quality as u8,
            eps_halftone: self.eps_halftone,
            eps_transfer: self.eps_transfer,
            eps_transparent_whites: self.eps_transparent_whites,
            eps_ps_color_management: self.eps_ps_color_management,
            eps_vector_data: self.eps_vector_data,
            eps_interpolation: self.eps_interpolation,
            dcs_version: self.dcs_version as u8,
            dcs_preview: self.dcs_preview as u8,
            avif: pictura_codec::AvifOptions {
                quality: self.avif_quality as u8,
                speed: self.avif_speed as u8,
                lossless: self.avif_lossless,
                chroma444: self.avif_chroma444,
            },
            exr: pictura_codec::ExrOptions {
                half: self.exr_half,
                compression: self.exr_compression as u8,
            },
            icc: None,
        }
        .with_defaults()
    }
}
