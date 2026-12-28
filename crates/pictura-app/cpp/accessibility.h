#pragma once

#include <QtGui/QImage>
#include <QtGui/QAccessible>
#include <QtCore/QPointF>

class QKeyEvent;
class QWidget;

namespace pictura {
struct Preferences;
namespace accessibility {

void install();
void setPaintedRole(QWidget* widget, QAccessible::Role role);
QPointF arrowDelta(QKeyEvent* event);
bool resizeGrip(QWidget* grip, QKeyEvent* event);
void configure(const Preferences& preferences);
void apply(const Preferences& preferences);
bool highContrast();
bool colourBlindSafe();
bool reduceMotion();
bool motionDisabledByUser();
QImage patternedOverlay(const QImage& image, bool alphaChannels);

} // namespace accessibility
} // namespace pictura
