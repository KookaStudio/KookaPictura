#pragma once

#include "automate_generators_dialog.h"

namespace pictura {
class PicturaMainWindow;

bool runPdfPresentation(PicturaMainWindow& frame, PictureView& colorContext,
                        const QList<PresentationSource>& sources, const QString& destination,
                        QString* error, const PdfPresentationConfig* config = nullptr);

void showPdfPresentation(PicturaMainWindow& frame);
}
