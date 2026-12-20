#pragma once

#include <QtCore/QString>
#include <QtWidgets/QFrame>

class QLabel;
class QToolButton;

namespace pictura {

// Non-modal warning strip for plug-in ABI, capability, format and name
// failures. The frame parents it; it never blocks input.
class PluginErrorBanner final : public QFrame {
    Q_OBJECT

public:
    explicit PluginErrorBanner(QWidget* parent = nullptr);

    void setMessage(const QString& message);
    QString messageForTest() const;

private:
    QLabel* label_ = nullptr;
    QToolButton* close_ = nullptr;
};

} // namespace pictura
