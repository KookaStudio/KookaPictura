#pragma once

#include <QtGui/QColor>
#include <QtGui/QPixmap>

namespace pictura {

// CS6 sheet color for a label index (1..7); an invalid color for 0/unknown.
QColor layerLabelColor(int label);

QPixmap labelSwatch(int label);

} // namespace pictura
