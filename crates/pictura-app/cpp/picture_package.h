#pragma once

#include <QtCore/QtGlobal>

#include <functional>

class PicturaMainWindow;

namespace pictura {

class PictureView;
struct PackageJob;

bool publishPicturePackage(PicturaMainWindow& frame, PackageJob& job,
                           const std::function<bool(quint32, PictureView&)>& install);
void showPicturePackage(PicturaMainWindow& frame);

} // namespace pictura
