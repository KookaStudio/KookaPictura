#pragma once

// The start screen (#1804): the branded card that fills the empty document
// area while no document is open, with New, Open, and the recent files. It is
// not a CS6 surface; the owner asked for it.

#include <QtCore/QFutureWatcher>
#include <QtCore/QList>
#include <QtCore/QStringList>
#include <QtGui/QPixmap>
#include <QtGui/QRawFont>
#include <QtWidgets/QWidget>

class QPushButton;

namespace pictura {

class CommandRegistry;
class DocumentRegistry;
class ImportSaveCoordinator;

class StartScreen : public QWidget {
    Q_OBJECT

public:
    static constexpr int kRecentShown = 10;

    // Covers `area` and follows its size; the caller decides when it shows.
    explicit StartScreen(QWidget* area);

    // Shows the first `kRecentShown` paths that still exist, in order. The
    // existence checks run off the GUI thread, since a path on an offline
    // network share can block each stat for a long time, so the rows follow
    // once they finish.
    void setRecentFiles(const QStringList& files);
    QStringList shownRecentFiles() const { return shown_; }
    QString recentTitle() const { return recentTitle_; }
    QRectF cardRect() const;

    // Whether `widget` is part of a start screen, which then owns Tab and
    // Shift+Tab to move between its controls.
    static bool ownsFocus(const QWidget* widget);

    // The brand faces at `pixelSize`: Cantarell Light for "Kooka Studio" and
    // the heading, Cinzel Black for "Pictura". They load from the bundled
    // files without registering, so they do not join the Type font lists.
    static QRawFont studioFace(qreal pixelSize);
    static QRawFont titleFace(qreal pixelSize);

Q_SIGNALS:
    void newRequested();
    void openRequested();
    void recentRequested(const QString& path);

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;
    bool focusNextPrevChild(bool next) override;
    void paintEvent(QPaintEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void mouseDoubleClickEvent(QMouseEvent* event) override;
    void changeEvent(QEvent* event) override;

private:
    void retranslate();
    void relayout();
    void updateRecentRows();
    QList<QWidget*> focusChain() const;

    QPushButton* newButton_ = nullptr;
    QPushButton* openButton_ = nullptr;
    QList<QPushButton*> recentRows_;
    QString recentTitle_;
    QStringList shown_;
    QPixmap logo_;
    QFutureWatcher<QStringList>* existing_ = nullptr;
};

// Creates the start screen over `documents`' area and shows it while no
// document exists and no open is running.
StartScreen* installStartScreen(DocumentRegistry& documents, ImportSaveCoordinator& importSave,
                                CommandRegistry& commands);

} // namespace pictura
