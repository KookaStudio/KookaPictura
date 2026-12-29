#include "accessibility.h"

#include "image_view.h"
#include "preferences.h"
#include "theme.h"

#include <QtCore/QRegularExpression>
#include <QtGui/QAccessible>
#include <QtGui/QAction>
#include <QtGui/QTextDocument>
#include <QtGui/QTextDocumentFragment>
#include <QtGui/QKeyEvent>
#include <QtWidgets/QStyle>
#include <QtCore/QPointer>
#include <QtGui/QPainter>
#include <QtCore/QTimer>
#include <QtWidgets/QAccessibleWidget>
#include <QtWidgets/QApplication>
#include <QtWidgets/QDialog>
#include <QtWidgets/QDockWidget>
#include <QtWidgets/QLabel>
#include <QtWidgets/QLayout>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QStatusBar>
#include <QtWidgets/QToolButton>

namespace pictura::accessibility {
namespace {

bool contrast = false;
bool cues = false;
bool motion = false;
bool keyboard = false;
bool toolTips = true;

QString plain(QString text)
{
    if (Qt::mightBeRichText(text))
        text = QTextDocumentFragment::fromHtml(text).toPlainText();
    static const QRegularExpression mnemonic(QStringLiteral("(?<!&)&(?!&)"));
    return text.remove(mnemonic).replace(QStringLiteral("&&"), QStringLiteral("&")).simplified();
}

QString words(QString identifier)
{
    static const QRegularExpression boundary(QStringLiteral("([a-z0-9])([A-Z])"));
    return identifier.section(QStringLiteral("::"), -1)
        .replace(boundary, QStringLiteral("\\1 \\2")).replace(QLatin1Char('_'), QLatin1Char(' ')).simplified();
}

QString labelFor(QWidget* widget)
{
    if (qobject_cast<QAbstractButton*>(widget) && !widget->toolTip().isEmpty())
        return plain(widget->toolTip());
    if (auto* parent = widget->parentWidget()) {
        for (auto* label : parent->findChildren<QLabel*>(QString(), Qt::FindDirectChildrenOnly)) {
            if (label->buddy() == widget)
                return plain(label->text());
        }
        if (!qobject_cast<QAbstractButton*>(widget)) {
            auto* layout = parent->layout();
            const int index = layout ? layout->indexOf(widget) : -1;
            if (index > 0) {
                auto* label = qobject_cast<QLabel*>(layout->itemAt(index - 1)->widget());
                if (label && !label->buddy() && !label->text().isEmpty())
                    return plain(label->text());
            }
        }
    }
    if (auto* edit = qobject_cast<QLineEdit*>(widget)) {
        if (!edit->placeholderText().isEmpty())
            return edit->placeholderText();
    }
    if (!widget->toolTip().isEmpty())
        return plain(widget->toolTip());
    if (!widget->objectName().isEmpty() && !widget->objectName().startsWith(QStringLiteral("qt_")))
        return words(widget->objectName());
    return words(QString::fromLatin1(widget->metaObject()->className()));
}

constexpr auto generatedLabel = "picturaGeneratedLabel";

void describe(QWidget* widget)
{
    if (!widget->accessibleName().isEmpty()
        && widget->accessibleName() != widget->property(generatedLabel).toString())
        return;
    if (auto* button = qobject_cast<QAbstractButton*>(widget)) {
        if (!button->text().isEmpty())
            return;
        if (auto* tool = qobject_cast<QToolButton*>(widget)) {
            if (tool->defaultAction() && !tool->defaultAction()->text().isEmpty()) {
                widget->setAccessibleName(plain(tool->defaultAction()->text()));
                return;
            }
        }
    } else if (widget->isWindow() || qobject_cast<QDockWidget*>(widget)) {
        // Qt exposes the current title, including document and dirty-state changes.
        return;
    } else if (qobject_cast<QLabel*>(widget) || (widget->focusPolicy() == Qt::NoFocus
               && !QString::fromLatin1(widget->metaObject()->className()).startsWith(QStringLiteral("pictura::")))) {
        return;
    }
    const QString name = labelFor(widget);
    widget->setProperty(generatedLabel, name);
    widget->setAccessibleName(name);
}

// A child outline remains visible on custom painters which cover their QSS
// border. The transparent overlay follows focus and does not change geometry.
class FocusOutline final : public QWidget {
public:
    explicit FocusOutline(QWidget* target) : QWidget(target)
    {
        setAttribute(Qt::WA_TransparentForMouseEvents);
        setObjectName(QStringLiteral("accessibleFocusOutline"));
        setGeometry(target->rect());
        show();
        raise();
    }

    void paintEvent(QPaintEvent*) override
    {
        QPainter painter(this);
        painter.setPen(QPen(Qt::black, 4));
        painter.drawRect(rect().adjusted(2, 2, -2, -2));
        painter.setPen(QPen(Qt::yellow, 2));
        painter.drawRect(rect().adjusted(2, 2, -2, -2));
    }
};

void updateTabFocus(QWidget* widget)
{
    auto* button = qobject_cast<QAbstractButton*>(widget);
    if (!button)
        return;
    constexpr auto marker = "picturaAddedTabFocus";
    if (!(keyboard || contrast || QAccessible::isActive())) {
        if (button->property(marker).toBool()) {
            if (button->focusPolicy() == Qt::TabFocus)
                button->setFocusPolicy(Qt::NoFocus);
            button->setProperty(marker, QVariant());
        }
        return;
    }
    if (button->focusPolicy() != Qt::NoFocus
        || button->objectName().startsWith(QStringLiteral("qt_"))
        || button->objectName() == QStringLiteral("hudPickerMode")
        || (button->parentWidget() && button->parentWidget()->objectName()
            == QStringLiteral("controlApprovalBar")))
        return;
    button->setProperty(marker, true);
    button->setFocusPolicy(Qt::TabFocus);
}

class ShellEvents final : public QObject {
public:
    explicit ShellEvents(QObject* app) : QObject(app)
    {
        connect(qApp, &QApplication::focusChanged, this, [this](QWidget*, QWidget* target) {
            showFocus(target);
        });
    }

    void showFocus(QWidget* target)
    {
        if (outline_) {
            outline_->hide();
            outline_->deleteLater();
            outline_.clear();
        }
        if (target && contrast)
            outline_ = new FocusOutline(target);
    }

    bool eventFilter(QObject* object, QEvent* event) override
    {
        if (event->type() == QEvent::Resize && outline_ && object == outline_->parentWidget())
            outline_->setGeometry(outline_->parentWidget()->rect());
        if (event->type() == QEvent::ShortcutOverride && object->isWidgetType()) {
            auto* key = static_cast<QKeyEvent*>(event);
            if ((key->key() == Qt::Key_Tab || key->key() == Qt::Key_Backtab)
                && !(key->modifiers() & (Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier))
                && (keyboard || contrast || QAccessible::isActive())) {
                // In keyboard navigation mode let QWidget traverse instead of
                // triggering the frame's Show/Hide Panels shortcut.
                key->accept();
                return true;
            }
        }
        if (event->type() == QEvent::ToolTip && !toolTips)
            return true;
        if (event->type() == QEvent::ToolTipChange && object->isWidgetType()
            && object->property(generatedLabel).isValid())
            describe(static_cast<QWidget*>(object));
        if (event->type() != QEvent::Show || !object->isWidgetType())
            return false;
        auto* widget = static_cast<QWidget*>(object);
        updateTabFocus(widget);
        describe(widget);
        if (auto* status = qobject_cast<QStatusBar*>(widget)) {
            if (!status->property("accessibilityConnected").toBool()) {
                status->setProperty("accessibilityConnected", true);
                connect(status, &QStatusBar::messageChanged, status, [status](const QString& text) {
                    status->setAccessibleDescription(text);
                    if (QAccessible::isActive() && !text.isEmpty()) {
                        QAccessibleEvent alert(status, QAccessible::Alert);
                        QAccessible::updateAccessibility(&alert);
                    }
                });
            }
        }
        return false;
    }
private:
    QPointer<FocusOutline> outline_;
};

QPointer<ShellEvents> events;

class AccessibleDocument final : public QAccessibleWidget {
public:
    explicit AccessibleDocument(ImageView* view) : QAccessibleWidget(view, QAccessible::Document) {}

    QString text(QAccessible::Text field) const override
    {
        if (field == QAccessible::Description && isValid())
            return static_cast<ImageView*>(widget())->canvasDescription();
        return QAccessibleWidget::text(field);
    }
};

// These controls expose the same actions to AT clients and keyboard users.
// Dispatch to the widget directly to keep disabled-state and range logic local.
class PaintedControl final : public QAccessibleWidget {
public:
    PaintedControl(QWidget* widget, QAccessible::Role role) : QAccessibleWidget(widget, role) {}

    QStringList actionNames() const override
    {
        auto actions = QAccessibleWidget::actionNames();
        if (role() != QAccessible::Button)
            actions << increaseAction() << decreaseAction();
        if (role() != QAccessible::Slider && role() != QAccessible::Dial)
            actions << pressAction();
        return actions;
    }

    void doAction(const QString& name) override
    {
        if (!isValid() || !widget()->isEnabled())
            return;
        if (name != pressAction() && name != increaseAction() && name != decreaseAction())
            return QAccessibleWidget::doAction(name);
        if (!actionNames().contains(name))
            return;
        const int key = name == pressAction() ? Qt::Key_Space
            : name == increaseAction() ? Qt::Key_Right : Qt::Key_Left;
        QKeyEvent event(QEvent::KeyPress, key, Qt::NoModifier);
        QCoreApplication::sendEvent(widget(), &event);
    }
};

QAccessibleInterface* interfaceFor(const QString& name, QObject* object)
{
    if (name == QStringLiteral("pictura::ImageView"))
        return new AccessibleDocument(static_cast<ImageView*>(object));
    if (!object->isWidgetType())
        return nullptr;
    auto* widget = static_cast<QWidget*>(object);
    // Local classes without Q_OBJECT have only QWidget's meta-object.
    const auto custom = widget->property("picturaAccessibleRole");
    if (custom.isValid()) {
        const auto role = static_cast<QAccessible::Role>(custom.toInt());
        if (role == QAccessible::Slider)
            return new PaintedControl(widget, role);
        return new QAccessibleWidget(widget, role);
    }
    if (!name.startsWith(QStringLiteral("pictura::")))
        return nullptr;
    if (name.endsWith(QStringLiteral("AnchorSelector")) || name.endsWith(QStringLiteral("GradientStopBar"))
        || name.endsWith(QStringLiteral("AcrPreviewPane")) || name.endsWith(QStringLiteral("BrushTipPreview")))
        return new QAccessibleWidget(widget, QAccessible::Graphic);
    if (name.endsWith(QStringLiteral("TabSpinner")) || name.endsWith(QStringLiteral("ColorCompare"))
        || name.endsWith(QStringLiteral("GradientSwatch")))
        return new PaintedControl(widget, QAccessible::Button);
    if (name.endsWith(QStringLiteral("AngleDial")))
        return new PaintedControl(widget, QAccessible::Dial);
    if (name.endsWith(QStringLiteral("ChannelRangeSlider")) || name.endsWith(QStringLiteral("AcrRangeSlider"))
        || name.endsWith(QStringLiteral("BlendIfSlider")) || name.endsWith(QStringLiteral("ColorRangeBar")))
        return new PaintedControl(widget, QAccessible::Slider);
    if (name.endsWith(QStringLiteral("ForegroundBackgroundWidget")))
        return new PaintedControl(widget, QAccessible::Grouping);
    if (name.endsWith(QStringLiteral("SwatchGrid")))
        return new PaintedControl(widget, QAccessible::List);
    if (name.endsWith(QStringLiteral("HistogramView")) && widget->focusPolicy() != Qt::NoFocus)
        return new PaintedControl(widget, QAccessible::Chart);
    if (name.endsWith(QStringLiteral("Panel")))
        return new QAccessibleWidget(widget, QAccessible::Pane);
    if (name.endsWith(QStringLiteral("Canvas")))
        return new QAccessibleWidget(widget, QAccessible::Canvas);
    if (name.endsWith(QStringLiteral("HistogramView")) || name.endsWith(QStringLiteral("AcrHistogram"))
        || name.endsWith(QStringLiteral("CurveWidget")))
        return new QAccessibleWidget(widget, QAccessible::Chart);
    if (name.endsWith(QStringLiteral("Toolbox")) || name.endsWith(QStringLiteral("ToolOptions")))
        return new QAccessibleWidget(widget, QAccessible::ToolBar);
    if (name.endsWith(QStringLiteral("CanvasRuler")) || name.endsWith(QStringLiteral("ColorPlane"))
        || name.endsWith(QStringLiteral("ColorRamp")))
        return new QAccessibleWidget(widget, QAccessible::Graphic);
    return nullptr;
}

} // namespace

QPointF arrowDelta(QKeyEvent* event)
{
    const double step = event->modifiers().testFlag(Qt::ShiftModifier) ? 0.1 : 0.01;
    switch (event->key()) {
    case Qt::Key_Left: return {-step, 0};
    case Qt::Key_Right: return {step, 0};
    case Qt::Key_Up: return {0, -step};
    case Qt::Key_Down: return {0, step};
    default: return {};
    }
}

void install()
{
    if (events) return;
    events = new ShellEvents(qApp);
    qApp->installEventFilter(events);
    QAccessible::installFactory(interfaceFor);
}

void setPaintedRole(QWidget* widget, QAccessible::Role role)
{
    install();
    widget->setProperty("picturaAccessibleRole", int(role));
}

void configure(const Preferences& preferences)
{
    install();
    contrast = preferences.highContrast;
    cues = preferences.colourBlindSafe;
    motion = preferences.reduceMotion;
    keyboard = preferences.tabNavigation;
    toolTips = preferences.showToolTips;
}

void apply(const Preferences& preferences)
{
    configure(preferences);
    Theme::apply(Theme::currentFamily(), Theme::currentLevel());
    events->showFocus(QApplication::focusWidget());
    for (QWidget* widget : QApplication::allWidgets()) {
        updateTabFocus(widget);
        if (auto* canvas = qobject_cast<ImageView*>(widget))
            canvas->refreshAccessibility();
        if (widget->isVisible())
            widget->update();
    }
}

bool highContrast() { return contrast; }
bool colourBlindSafe() { return cues; }
bool motionDisabledByUser() { return motion; }
bool reduceMotion()
{
    return motion || (qApp && qApp->style()
        && qApp->style()->styleHint(QStyle::SH_Widget_Animation_Duration) == 0);
}

QImage patternedOverlay(const QImage& image, bool alphaChannels)
{
    QImage patterned = image.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    QPainter ink(&patterned);
    ink.setCompositionMode(QPainter::CompositionMode_SourceAtop);
    const auto hatch = alphaChannels ? Qt::BDiagPattern : Qt::FDiagPattern;
    ink.fillRect(patterned.rect(), QBrush(Qt::black, hatch));
    ink.setBrushOrigin(1, 0);
    ink.fillRect(patterned.rect(), QBrush(Qt::white, hatch));
    ink.end();
    return patterned;
}

} // namespace pictura::accessibility

namespace pictura {

QString ImageView::canvasDescription() const
{
    if (!hasDocument())
        return tr("No document");
    return tr("%1 by %2 pixels, zoom %3%").arg(docSize_.width()).arg(docSize_.height())
        .arg(qRound(zoom() * 100)) + (accessibleContext_ ? QStringLiteral(", ") + accessibleContext_() : QString());
}

void ImageView::notifyAccessibleContext()
{
    if (QAccessible::isActive()) {
        QAccessibleEvent changed(this, QAccessible::DescriptionChanged);
        QAccessible::updateAccessibility(&changed);
    }
}

void ImageView::refreshAccessibility()
{
    if (!accessibility::colourBlindSafe())
        patternedMaskOverlay_ = {};
    if (accessibility::reduceMotion()) {
        stopFlick();
        if (typeCaretBlink_)
            typeCaretBlink_->stop();
        typeCaretShown_ = true;
    } else if (typeCaretBlink_ && typeOverlay_.active) {
        typeCaretBlink_->start();
    }
    updateAntsTimer();
}

} // namespace pictura
