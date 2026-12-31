// The per-format Save As options dialogs, chosen by save format.

#include "import_save_coordinator.h"

#include "avif_options_dialog.h"
#include "bmp_options_dialog.h"
#include "cineon_options_dialog.h"
#include "dcs_options_dialog.h"
#include "dialogs.h"
#include "document_registry.h"
#include "eps_options_dialog.h"
#include "exr_options_dialog.h"
#include "gif_options_dialog.h"
#include "jpeg_options_dialog.h"
#include "pict_options_dialog.h"
#include "png_options_dialog.h"
#include "raw_options_dialog.h"
#include "tga_options_dialog.h"
#include "tiff_options_dialog.h"

#include "api/document_api.h"
#include "api/document_bridge.h"
#include "api/engine_bridge.h"

#include <QtCore/QFileInfo>
#include <QtWidgets/QDialog>
#include <QtWidgets/QMessageBox>

namespace pictura {

bool ImportSaveCoordinator::runSaveFormatDialog(SaveFormatKind kind,
                                                SaveFormatOptions& options)
{
    if (saveFormatDialogForTest_) {
        return saveFormatDialogForTest_(kind, options);
    }
    PictureView* view = documents_.activeView();
    const QColor foreground = hooks_.foregroundColor ? hooks_.foregroundColor() : Qt::black;
    const QColor background = hooks_.backgroundColor ? hooks_.backgroundColor() : Qt::white;
    switch (kind) {
    case SaveFormatKind::Jpeg: {
        JpegOptionsDialog dialog(options, view, foreground, background, dialogParent_);
        if (runDialog(dialog, dialogParent_) != QDialog::Accepted) {
            return false;
        }
        options.jpegQuality = dialog.quality();
        options.jpegFormat = dialog.format();
        options.jpegScans = dialog.scans();
        options.jpegMatte = dialog.matte();
        options.jpegPreview = dialog.preview();
        return true;
    }
    case SaveFormatKind::Png: {
        PngOptionsDialog dialog(options, dialogParent_);
        if (runDialog(dialog, dialogParent_) != QDialog::Accepted) {
            return false;
        }
        options.pngCompression = dialog.compression();
        options.pngInterlace = dialog.interlace();
        return true;
    }
    case SaveFormatKind::Bmp: {
        BmpOptionsDialog dialog(options, dialogParent_);
        if (runDialog(dialog, dialogParent_) != QDialog::Accepted) {
            return false;
        }
        options.bmpFormat = dialog.format();
        options.bmpDepth = dialog.depth();
        options.bmpRle = dialog.rle();
        options.bmpFlip = dialog.flip();
        return true;
    }
    case SaveFormatKind::Tiff: {
        TiffOptionsDialog dialog(options, dialogParent_);
        if (runDialog(dialog, dialogParent_) != QDialog::Accepted) {
            return false;
        }
        options.tiffCompression = dialog.compression();
        options.tiffJpegQuality = dialog.jpegQuality();
        options.tiffPixelOrder = dialog.pixelOrder();
        options.tiffByteOrder = dialog.byteOrder();
        options.tiffLayerCompression = dialog.layerCompression();
        options.tiffPyramid = dialog.pyramid();
        options.tiffTransparency = dialog.transparency();
        return true;
    }
    case SaveFormatKind::Gif: {
        GifOptionsDialog dialog(options, dialogParent_);
        if (runDialog(dialog, dialogParent_) != QDialog::Accepted) {
            return false;
        }
        options.gifRowOrder = dialog.rowOrder();
        return true;
    }
    case SaveFormatKind::Eps: {
        EpsOptionsDialog dialog(options, dialogParent_);
        if (runDialog(dialog, dialogParent_) != QDialog::Accepted) {
            return false;
        }
        options.epsPreview = dialog.preview();
        options.epsEncoding = dialog.encoding();
        options.epsJpegQuality = dialog.jpegQuality();
        options.epsHalftone = dialog.halftone();
        options.epsTransfer = dialog.transfer();
        options.epsTransparentWhites = dialog.transparentWhites();
        options.epsPsColorManagement = dialog.psColorManagement();
        options.epsVectorData = dialog.vectorData();
        options.epsInterpolation = dialog.interpolation();
        return true;
    }
    case SaveFormatKind::Dcs: {
        DcsOptionsDialog dialog(options, dialogParent_);
        if (runDialog(dialog, dialogParent_) != QDialog::Accepted) {
            return false;
        }
        options.dcsVersion = dialog.version();
        options.dcsPreview = dialog.preview();
        return true;
    }
    case SaveFormatKind::Raw: {
        RawOptionsDialog dialog(options, dialogParent_);
        if (runDialog(dialog, dialogParent_) != QDialog::Accepted) {
            return false;
        }
        options.rawHeader = dialog.header();
        options.rawInterleave = dialog.interleave();
        return true;
    }
    case SaveFormatKind::Tga: {
        TgaOptionsDialog dialog(options, dialogParent_);
        if (runDialog(dialog, dialogParent_) != QDialog::Accepted) {
            return false;
        }
        options.tgaDepth = dialog.depth();
        options.tgaRle = dialog.rle();
        return true;
    }
    case SaveFormatKind::Cineon: {
        CineonOptionsDialog dialog(options, dialogParent_);
        if (runDialog(dialog, dialogParent_) != QDialog::Accepted) {
            return false;
        }
        options.cineonBits = dialog.bits();
        return true;
    }
    case SaveFormatKind::Pict: {
        PictOptionsDialog dialog(options, dialogParent_);
        if (runDialog(dialog, dialogParent_) != QDialog::Accepted) {
            return false;
        }
        options.pictResolution = dialog.resolution();
        options.pictCompression = dialog.compression();
        return true;
    }
    case SaveFormatKind::Avif: {
        AvifOptionsDialog dialog(options, dialogParent_);
        if (runDialog(dialog, dialogParent_) != QDialog::Accepted) {
            return false;
        }
        options.avifQuality = dialog.quality();
        options.avifSpeed = dialog.speed();
        options.avifLossless = dialog.lossless();
        options.avifChroma444 = dialog.chroma444();
        return true;
    }
    case SaveFormatKind::Exr: {
        ExrOptionsDialog dialog(options, dialogParent_);
        if (runDialog(dialog, dialogParent_) != QDialog::Accepted) {
            return false;
        }
        options.exrHalf = dialog.half();
        options.exrCompression = dialog.compression();
        return true;
    }
    default:
        return true;
    }
}

bool ImportSaveCoordinator::refuseExrDepth(const QString& path, PictureView& view, bool interactive)
{
    const QString mode = pictura::image_mode(view);
    if (saveFormatKindForSuffix(QFileInfo(path).suffix()) != SaveFormatKind::Exr
        || (view.document_depth_bits() == 32
            && (mode == QStringLiteral("rgb") || mode == QStringLiteral("grayscale")))) {
        return false;
    }
    const QString text = tr("OpenEXR holds 32-bit RGB and Grayscale images. Convert the document "
                            "with Image > Mode > 32 Bits/Channel, then save it again.");
    if (!interactive) {
        if (hooks_.showStatus) {
            hooks_.showStatus(text, 0);
        }
    } else if (warningDriverForTest_) {
        warningDriverForTest_(tr("OpenEXR"), text);
    } else {
        QMessageBox box(QMessageBox::Warning, tr("OpenEXR"), text, QMessageBox::Ok, dialogParent_);
        box.setTextFormat(Qt::PlainText);
        box.exec();
    }
    return true;
}

bool ImportSaveCoordinator::confirmOverwriteLoss(const QString& path, PictureView& view,
                                                 bool interactive)
{
    const QString lost = pictura::save_overwrite_loses(view, path);
    if (lost.isEmpty()) {
        return true;
    }
    const QString title = tr("Save");
    const QString text = tr("Saving replaces %1 with the flattened image and removes what else the "
                            "file holds: %2. To keep the file, use File > Save As.")
                             .arg(QFileInfo(path).fileName(), lost);
    if (!interactive) {
        if (hooks_.showStatus) {
            hooks_.showStatus(tr("%1 was not saved. %2").arg(QFileInfo(path).fileName(), text), 0);
        }
        return false;
    }
    if (warningDriverForTest_) {
        return warningDriverForTest_(title, text);
    }
    QMessageBox box(QMessageBox::Warning, title, text, QMessageBox::Save | QMessageBox::Cancel,
                    dialogParent_);
    box.setTextFormat(Qt::PlainText);
    box.setDefaultButton(QMessageBox::Cancel);
    return box.exec() == QMessageBox::Save;
}

} // namespace pictura
