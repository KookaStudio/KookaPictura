#pragma once

#include <QtCore/QString>

#include <functional>

class QWidget;

namespace pictura {

class PictureView;

// Commit a filter whose work `start` put on a worker thread (#152): user input
// is limited to Cancel and Escape while a progress window is shown for long
// work. `name` is the filter's menu name. False when cancelled or refused.
bool runFilterCommit(QWidget* parent, PictureView* view, const QString& name,
                     const std::function<bool()>& start);

// The history label of a committed filter, e.g. "Filter: Crosshatch".
QString filterHistoryLabel(const QString& name);

} // namespace pictura
