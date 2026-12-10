#pragma once

// The start screen (#1804): the branded card that fills the empty document
// area while no document is open, with New, Open, and the recent files. It is
// not a CS6 surface; the owner asked for it.

#include <QtCore/QList>
#include <QtCore/QStringList>
#include <QtGui/QFont>
#include <QtGui/QPixmap>
#include <QtWidgets/QWidget>

class QLabel;
class QPushButton;

namespace pictura {

class StartScreen : public QWidget {
    Q_OBJECT

public:
    static constexpr int kRecentShown = 10;

    // Covers `area` and follows its size; the caller decides when it shows.
    explicit StartScreen(QWidget* area);

    // Shows the first `kRecentShown` paths that still exist, in order.
    void setRecentFiles(const QStringList& files);
    QStringList shownRecentFiles() const { return shown_; }
    QRectF cardRect() const;

    // The bundled brand faces: Cantarell Light for "Kooka Studio" and Cinzel
    // Black for "Pictura".
    static QFont studioFont();
    static QFont titleFont();

Q_SIGNALS:
    void newRequested();
    void openRequested();
    void recentRequested(const QString& path);

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;
    void paintEvent(QPaintEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void mouseDoubleClickEvent(QMouseEvent* event) override;
    void changeEvent(QEvent* event) override;

private:
    void retranslate();
    void relayout();
    void updateRecentRows();

    QPushButton* newButton_ = nullptr;
    QPushButton* openButton_ = nullptr;
    QLabel* recentTitle_ = nullptr;
    QList<QPushButton*> recentRows_;
    QStringList shown_;
    QPixmap logo_;
};

} // namespace pictura
