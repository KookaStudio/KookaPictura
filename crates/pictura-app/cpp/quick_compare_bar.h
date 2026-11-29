#pragma once

#include <QtCore/QPoint>
#include <QtWidgets/QFrame>

class QAction;
class QComboBox;
class QPushButton;
class QToolButton;

namespace pictura {

// The Quick Compare mode menu shared by the floating bar and the options bar.
QComboBox* makeQuickCompareModeCombo(QWidget* parent);

// The floating bar a comparing canvas shows near its bottom edge (#1515): a
// grip that moves it, "Compare", the mode menu, "…" (Show After / Show
// Before), and Done.
class QuickCompareBar : public QFrame {
    Q_OBJECT

public:
    explicit QuickCompareBar(QWidget* canvas);

    void sync(int mode, bool showingAfter);
    // Centre near the canvas bottom unless the user moved the bar; always
    // keep it inside the canvas.
    void place();
    QComboBox* modeCombo() const { return mode_; }
    QAction* showToggle() const { return showToggle_; }
    QPushButton* doneButton() const { return done_; }
    QWidget* grip() const { return grip_; }

signals:
    void modeChosen(int mode);
    void showToggleRequested();
    void doneRequested();

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    void clampToCanvas();

    QWidget* grip_ = nullptr;
    QComboBox* mode_ = nullptr;
    QToolButton* more_ = nullptr;
    QAction* showToggle_ = nullptr;
    QPushButton* done_ = nullptr;
    QPoint grabOffset_;
    bool grabbing_ = false;
    bool moved_ = false;
};

// The options-bar page shown while the active canvas compares: the Quick
// Compare icon, the mode menu, Zoom and Hand (what a canvas drag does), and ✓.
class QuickCompareOptionsPage : public QWidget {
    Q_OBJECT

public:
    explicit QuickCompareOptionsPage(QWidget* parent = nullptr);

    void sync(int mode, bool zoomNavigation);
    QComboBox* modeCombo() const { return mode_; }
    QToolButton* zoomButton() const { return zoom_; }
    QToolButton* handButton() const { return hand_; }
    QToolButton* commitButton() const { return commit_; }

signals:
    void modeChosen(int mode);
    void zoomNavigationChosen(bool zoom);
    void doneRequested();

private:
    QComboBox* mode_ = nullptr;
    QToolButton* zoom_ = nullptr;
    QToolButton* hand_ = nullptr;
    QToolButton* commit_ = nullptr;
};

} // namespace pictura
