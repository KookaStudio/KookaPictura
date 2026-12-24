#pragma once

#include <QtCore/QtGlobal>

#include <functional>

namespace pictura {

class PicturaMainWindow;
class PictureView;
struct PackageJob;

bool publishPicturePackage(PicturaMainWindow& frame, PackageJob& job,
                           const std::function<bool(quint32, PictureView&)>& install);
void showPicturePackage(PicturaMainWindow& frame);

} // namespace pictura
