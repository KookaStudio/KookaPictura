#pragma once

#include "automate_generators_dialog.h"
#include <functional>

namespace pictura {
class PicturaMainWindow;

// The admission callback runs on the GUI thread before each page is allocated.
bool runContactSheet(PicturaMainWindow& frame, PictureView& colorContext,
                     const ContactSheetOptions& options, const QStringList& paths,
                     const std::function<bool(int)>& admitPage, QString* error);

void showContactSheet(PicturaMainWindow& frame);
}
