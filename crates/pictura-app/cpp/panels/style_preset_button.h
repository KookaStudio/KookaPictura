#pragma once

#include <QtCore/QByteArray>
#include <QtWidgets/QToolButton>

#include <functional>

class QListWidget;
class QMenu;

namespace pictura {

// The options-bar style picker: a button showing the chosen Styles preset's
// thumbnail that opens a grid of No Style plus the shared Styles preset list.
// Choosing a row hands its native bytes (empty for No Style) to `choose`.
class StylePresetButton : public QToolButton {
public:
    StylePresetButton(const QString& objectName, const QByteArray& current,
                      std::function<void(const QByteArray&)> choose,
                      QWidget* parent = nullptr);

    void setStyle(const QByteArray& native);
    QByteArray style() const { return style_; }
    QListWidget* listForTest() const { return list_; }

private:
    void rebuild();
    void applyRow(int row);
    void syncSelection();
    void updateIcon();

    QByteArray style_;
    std::function<void(const QByteArray&)> choose_;
    QMenu* menu_ = nullptr;
    QListWidget* list_ = nullptr;
    bool rebuilding_ = false;
};

} // namespace pictura
