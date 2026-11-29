#pragma once

#include <QtCore/QString>

class QComboBox;
class QWidget;

namespace pictura {

// A combo of CS6's guide colour presets (each item's data is its QColor),
// closed by a "Custom…" item with no data. Preferences and the Navigator's
// Panel Options share it.
QComboBox* guideColorCombo(const QString& objectName, QWidget* parent);

} // namespace pictura
