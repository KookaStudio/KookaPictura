#pragma once
#include <QStringList>

namespace pictura {

class PicturaMainWindow;
void showMergeToHdrDialog(PicturaMainWindow& frame, const QStringList& selected = {});

} // namespace pictura
