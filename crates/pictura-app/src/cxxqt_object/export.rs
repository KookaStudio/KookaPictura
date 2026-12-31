//! The raster-export bridge: flatten the document composite and write it through
//! Qt's image writers, except WebP, which the engine encodes because Qt's WebP
//! writer is an optional plugin. Free functions over a [`PictureView`] (their own
//! bridge, so the `PictureView` declaration list does not grow).
//!
//! [`PictureView`]: super::qobject::PictureView

mod imp;

use super::export_tools::*;
use super::qobject::PictureView;
use super::save_format::*;
pub use imp::*;

#[cxx_qt::bridge]
pub mod ffi {
    #[namespace = "pictura"]
    #[derive(Clone, Copy)]
    struct Jpeg2000Options {
        lossless: bool,
        quality: i32,
        #[cxx_name = "targetKiB"]
        target_kib: i32,
        /// 0 automatic, 1 reversible 5/3, 2 irreversible 9/7.
        wavelet: i32,
        /// 0 automatic, 1 whole image, otherwise the tile edge in pixels.
        #[cxx_name = "tileSize"]
        tile_size: i32,
        /// 0 automatic, 1 RLCP, 2 RPCL, 3 PCRL, 4 CPRL, 5 LRCP.
        progression: i32,
        xmp: bool,
        exif: bool,
        transparency: bool,
    }

    #[namespace = "pictura"]
    #[derive(Clone, Copy)]
    struct SaveFormatOptions {
        /// Save As quality from 0 to 12.
        #[cxx_name = "jpegQuality"]
        jpeg_quality: i32,
        /// 0 baseline, 1 optimized baseline, 2 progressive.
        #[cxx_name = "jpegFormat"]
        jpeg_format: i32,
        #[cxx_name = "jpegScans"]
        jpeg_scans: i32,
        /// Packed 0xRRGGBB, or -1 for no matte.
        #[cxx_name = "jpegMatte"]
        jpeg_matte: i32,
        #[cxx_name = "jpegPreview"]
        jpeg_preview: bool,
        jpeg2000: Jpeg2000Options,
        /// 0 fastest through 100 smallest.
        #[cxx_name = "pngCompression"]
        png_compression: i32,
        #[cxx_name = "pngInterlace"]
        png_interlace: i32,
        #[cxx_name = "bmpFormat"]
        bmp_format: i32,
        #[cxx_name = "bmpDepth"]
        bmp_depth: i32,
        #[cxx_name = "bmpRle"]
        bmp_rle: bool,
        #[cxx_name = "bmpFlip"]
        bmp_flip: bool,
        /// 0 X1R5G5B5, 1 A1R5G5B5, 2 R5G6B5.
        #[cxx_name = "bmpAdvanced"]
        bmp_advanced: i32,
        /// 0 none, 1 RLE, 2 LZW, 3 ZIP, 4 JPEG.
        #[cxx_name = "tiffCompression"]
        tiff_compression: i32,
        #[cxx_name = "tiffJpegQuality"]
        tiff_jpeg_quality: i32,
        /// 0 interleaved, 1 per channel.
        #[cxx_name = "tiffPixelOrder"]
        tiff_pixel_order: i32,
        /// 0 IBM PC, 1 Macintosh.
        #[cxx_name = "tiffByteOrder"]
        tiff_byte_order: i32,
        /// 0 RLE, 1 ZIP, 2 discard.
        #[cxx_name = "tiffLayerCompression"]
        tiff_layer_compression: i32,
        #[cxx_name = "tiffPyramid"]
        tiff_pyramid: bool,
        #[cxx_name = "tiffTransparency"]
        tiff_transparency: bool,
        #[cxx_name = "gifRowOrder"]
        gif_row_order: i32,
        /// 0 exact, 1 web, 2 local perceptual, 3 local selective, 4 local adaptive.
        #[cxx_name = "gifPalette"]
        gif_palette: i32,
        #[cxx_name = "gifColors"]
        gif_colors: i32,
        /// 0 none, 1 diffusion, 2 pattern, 3 noise.
        #[cxx_name = "gifDither"]
        gif_dither: i32,
        #[cxx_name = "gifAmount"]
        gif_amount: i32,
        /// 0 none, 1 TIFF 1-bit, 2 TIFF 8-bit.
        #[cxx_name = "epsPreview"]
        eps_preview: i32,
        /// 0 ASCII, 1 ASCII85, 2 binary, 3 JPEG.
        #[cxx_name = "epsEncoding"]
        eps_encoding: i32,
        #[cxx_name = "epsJpegQuality"]
        eps_jpeg_quality: i32,
        #[cxx_name = "epsHalftone"]
        eps_halftone: bool,
        #[cxx_name = "epsTransfer"]
        eps_transfer: bool,
        #[cxx_name = "epsTransparentWhites"]
        eps_transparent_whites: bool,
        #[cxx_name = "epsPsColorManagement"]
        eps_ps_color_management: bool,
        #[cxx_name = "epsVectorData"]
        eps_vector_data: bool,
        #[cxx_name = "epsInterpolation"]
        eps_interpolation: bool,
        #[cxx_name = "dcsVersion"]
        dcs_version: i32,
        #[cxx_name = "dcsPreview"]
        dcs_preview: i32,
        #[cxx_name = "rawHeader"]
        raw_header: i32,
        /// 0 interleaved, 1 non-interleaved.
        #[cxx_name = "rawInterleave"]
        raw_interleave: i32,
        #[cxx_name = "tgaDepth"]
        tga_depth: i32,
        #[cxx_name = "tgaRle"]
        tga_rle: bool,
        #[cxx_name = "cineonBits"]
        cineon_bits: i32,
        #[cxx_name = "pictResolution"]
        pict_resolution: i32,
        /// 0 none, 1 low, 2 medium, 3 high, 4 maximum JPEG quality.
        #[cxx_name = "pictCompression"]
        pict_compression: i32,
        #[cxx_name = "avifQuality"]
        avif_quality: i32,
        #[cxx_name = "avifSpeed"]
        avif_speed: i32,
        #[cxx_name = "avifLossless"]
        avif_lossless: bool,
        #[cxx_name = "avifChroma444"]
        avif_chroma444: bool,
        /// OpenEXR: 16-bit half floats instead of 32-bit floats.
        #[cxx_name = "exrHalf"]
        exr_half: bool,
        /// The OpenEXR compression code (`pictura_codec::ExrOptions`).
        #[cxx_name = "exrCompression"]
        exr_compression: i32,
    }

    #[namespace = "pictura"]
    #[derive(Default)]
    struct SaveControls {
        copy_only: bool,
        save_once: bool,
        has_embed_profile: bool,
        embed_profile: bool,
    }

    unsafe extern "C++" {
        include!("cxx-qt-lib/qstring.h");
        type QString = cxx_qt_lib::QString;

        include!("encode_image.h");
        /// Encode packed RGBA8888 to `path` with the named Qt image writer; false without writing on any failure.
        fn encode_image_rgba(
            rgba: &[u8],
            width: i32,
            height: i32,
            path: &str,
            format: &str,
            quality: i32,
            scale: i32,
            compression: i32,
            optimized: bool,
            progressive: bool,
            matte: i32,
        ) -> bool;

        /// Rescale packed RGBA8888 by `scale` percent with a smooth filter and report the new size in `out_width`/`out_height`.
        fn scale_rgba(
            rgba: &[u8],
            width: i32,
            height: i32,
            scale: i32,
            out_width: &mut i32,
            out_height: &mut i32,
        ) -> Vec<u8>;

        /// Encode packed RGBA8888 to memory with the named Qt image writer and
        /// return the bytes; empty on any refusal.
        fn encode_image_bytes(
            rgba: &[u8],
            width: i32,
            height: i32,
            format: &str,
            quality: i32,
            scale: i32,
            compression: i32,
            optimized: bool,
            progressive: bool,
            matte: i32,
        ) -> Vec<u8>;
    }

    unsafe extern "C++" {
        include!("pictura_app/src/cxxqt_object.cxxqt.h");
        #[namespace = "pictura"]
        type PictureView = super::PictureView;
    }

    #[namespace = "pictura"]
    extern "Rust" {
        /// The output format remembered from the import source (`"psd"` when native).
        fn output_format(view: &PictureView) -> QString;

        /// The active layer's opacity (0-255), or -1 for the Background or none.
        fn active_layer_opacity(view: &PictureView) -> i32;

        /// Flatten the document composite and write it to `path` through the Qt encode edge. Never changes the document, its path, dirty flag, or history; false without writing on refusal.
        fn export_image(
            view: &PictureView,
            path: &QString,
            format: &QString,
            quality: i32,
            scale: i32,
        ) -> bool;

        /// Encode packed RGBA8888 as a WebP container; `lossless` or a negative
        /// `quality` selects VP8L, otherwise lossy VP8 at `quality` (0-100).
        /// Empty on refusal.
        fn webp_encode(
            rgba: &[u8],
            width: i32,
            height: i32,
            quality: i32,
            lossless: bool,
        ) -> Vec<u8>;

        /// Flatten the document composite and write it as WebP. `lossless`
        /// selects VP8L, otherwise lossy VP8 at `quality` (0-100). Never
        /// changes the document, its path, dirty flag, or history; false
        /// without writing on refusal.
        fn export_webp(view: &PictureView, path: &QString, quality: i32, lossless: bool) -> bool;

        fn default_save_options() -> SaveFormatOptions;
        fn normalize_save_options(options: SaveFormatOptions) -> SaveFormatOptions;
        fn save_jpeg_quality_percent(quality: i32) -> i32;
        fn set_save_options(
            view: Pin<&mut PictureView>,
            kind: i32,
            options: &SaveFormatOptions,
            controls: &SaveControls,
        );
        fn clear_transient_save_options(view: Pin<&mut PictureView>);

        /// `options` with the encoding of the file at `path` when the document
        /// came from it, so a plain Save keeps the file's own.
        fn source_save_options(
            view: &PictureView,
            path: &QString,
            options: &SaveFormatOptions,
        ) -> SaveFormatOptions;

        /// What saving the document over the file at `path` would lose because
        /// it was not opened; empty when nothing is.
        fn save_overwrite_loses(view: &PictureView, path: &QString) -> QString;

        fn save_format_count() -> i32;
        fn save_format_name(id: i32) -> QString;

        /// The catalog ordinal a typed suffix names, or -1. Alias-only.
        fn save_format_id_for_suffix(suffix: &str) -> i32;

        /// The catalog ordinal a remembered source name or suffix names, or -1.
        fn save_format_id_for_source_name(name: &str) -> i32;

        /// The policy flags for a catalog ordinal; 0 when the id is unknown.
        fn save_format_flags(id: i32) -> u32;

        /// The options wire code for a catalog ordinal; 0 when it opens no dialog.
        fn save_format_code(id: i32) -> i32;

        /// The canonical extension for a catalog ordinal; empty when unknown.
        fn save_format_canonical(id: i32) -> QString;

        /// The lowercase aliases for a catalog ordinal as one space-separated string.
        fn save_format_aliases(id: i32) -> QString;

        /// Save `path` with a shell-resolved catalog ordinal; -1 resolves from the path.
        fn save_document_format(
            view: Pin<&mut PictureView>,
            path: &QString,
            format_id: i32,
            copy: bool,
        ) -> bool;

        /// The composite encoded at the given settings, for the JPEG dialog's
        /// size estimate and preview; empty when there is no document.
        fn raster_preview_bytes(
            view: &PictureView,
            format: &QString,
            quality: i32,
            compression: i32,
            optimized: bool,
            progressive: bool,
            matte: i32,
        ) -> Vec<u8>;

        /// The document's Work Path and saved paths as Illustrator-8 EPS bytes; empty without a document.
        fn illustrator_paths_eps(view: &PictureView) -> Vec<u8>;

        /// The document's Work Path and saved paths as PDF-based `.ai` bytes; empty without a document.
        fn illustrator_paths_pdf(view: &PictureView) -> Vec<u8>;

        /// Whether the document has at least one path to export.
        fn illustrator_has_paths(view: &PictureView) -> bool;

        /// The Zoomify plan flattened as `[base_w, base_h, tiers, tiles]`, then per tier `[level, w, h, tiles]`, then per tile `[x, y, left, top, w, h]`.
        fn zoomify_plan_flat(base_width: i32, base_height: i32) -> Vec<i32>;

        /// The `TileGroup` index for a tile ordinal.
        fn zoomify_group_for(ordinal: i32) -> i32;

        /// The `ImageProperties.xml` text for a base size; empty for a zero size.
        fn zoomify_properties(base_width: i32, base_height: i32) -> QString;

        /// The self-contained viewer HTML for a base size; empty for a zero size.
        fn zoomify_html(base_width: i32, base_height: i32) -> QString;

        /// One line per export target: `layer path<TAB>base file name` (no suffix). Empty without a document.
        fn export_layer_targets(
            view: &PictureView,
            visible_only: bool,
            prefix: &QString,
        ) -> QString;

        /// Write one layer to `path` as `format` (PSD/JPEG/TIFF/BMP/PDF), alone on a document-sized canvas; false without writing on any failure.
        fn export_layer_file(
            view: &PictureView,
            layer_path: &QString,
            format: &QString,
            include_icc: bool,
            path: &QString,
        ) -> bool;

        /// Hold each export unit for `micros` microseconds; the tests' deterministic cancel seam.
        fn export_tools_set_delay(view: &PictureView, micros: i32);
    }
}
