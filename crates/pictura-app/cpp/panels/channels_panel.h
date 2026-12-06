#pragma once

#include <QtGui/QCursor>

#include <QtCore/QList>
#include <QtCore/QPoint>
#include <QtCore/QString>
#include <QtCore/QSet>
#include <QtCore/QStringList>
#include <QtGui/QColor>
#include <QtGui/QPixmap>
#include <QtWidgets/QWidget>

#include <optional>

class QLabel;
class QListWidget;
class QMimeData;
class QToolButton;

namespace pictura {

class PictureView;

// Window > Channels (PAN-007): the composite and colour channels of the
// document's mode (RGB, Gray, CMYK, Lab, Multichannel, Indexed, Bitmap,
// Duotone) with greyscale thumbnails and CS6's Ctrl+number labels, then the
// alpha channels (saved selections). The eyes of the working RGB channels hide
// a channel on the canvas live (`channelMaskChanged`); the composite eye shows
// them all, and the last visible channel cannot be hidden. The footer loads an
// alpha channel as a selection, saves the selection as a channel, and makes or
// deletes alpha channels. Ported from photorust's ChannelsPanel.
// ponytail: a CMYK / Lab / other source mode lists its channels with
// thumbnails derived from the RGB working data, and their eyes are disabled;
// channel targeting for edits is not modelled; Lab thumbnails show lightness.
class ChannelsPanel : public QWidget {
    Q_OBJECT

public:
    explicit ChannelsPanel(QWidget* parent = nullptr);

    void setView(PictureView* view);
    void refresh();

    int channelCountForTest() const;
    QString channelNameForTest(int index) const;
    QString channelShortcutForTest(int index) const;
    QPixmap channelThumbnailForTest(int index) const;
    bool channelVisibleForTest(int index) const;
    bool channelEyeEnabledForTest(int index) const;
    // Row index of the active layer's mask channel, or -1 when it has none.
    int maskRowIndexForTest() const;
    void toggleChannelForTest(int index);
    // Toggle the row whose published shortcut is `label` (`Ctrl+2`, `Ctrl+~`).
    // Returns whether a row matched; a non-working row is consumed but inert.
    bool toggleChannelForShortcut(const QString& label);
    // Use Legacy Channel Shortcuts: relabel the rows with CS3's keys.
    void setLegacyChannelShortcuts(bool legacy);
    void selectChannelForTest(int index);
    // Hover the row at `index` with `mods` held and return the viewport cursor's
    // shape; also drives the Ctrl select-all overlay.
    QCursor hoverChannelForTest(int index, Qt::KeyboardModifiers mods);
    // Press the row at `index` with `mods`; a Ctrl press loads it as a selection.
    void clickChannelForTest(int index, Qt::KeyboardModifiers mods);
    int currentChannelForTest() const;
    bool ctrlOverlayVisibleForTest() const;
    // The current row and the data the Duplicate Channel path needs.
    int currentRow() const;
    int alphaIndexAt(int row) const;
    QString nameAt(int row) const;
    bool canDuplicateRow(int row) const;
    bool canDuplicateCurrent() const;
    int channelMask() const;
    bool isCompositeChannelActive(PictureView* view) const;
    // The alpha channels currently shown on the canvas; empty for the composite.
    QList<int> shownAlphas() const;
    // The drag payload for a row, for the frame's drop tests.
    QMimeData* channelDragMime(int row) const;
    QToolButton* eyeForTest(int row) const;
    QWidget* rowWidgetForTest(int row) const;
    // The row widget's surface colour, for the Layers-style restyle check.
    QColor rowSurfaceForTest(int index) const;
    // The row widget's text colour, for the family-restyle check.
    QColor rowTextColorForTest(int index) const;

signals:
    // The visible working colour channels: bit 0 red, 1 green, 2 blue (0x7 all).
    void channelMaskChanged(int mask);
    void channelTargetChanged();
    void compositeChannelChanged();
    // Alt-clicking Save Selection asks the frame for the Save dialog.
    void saveOptionsRequested();
    // An alpha channel eye changed: the frame re-syncs the canvas view.
    void alphaVisibilityChanged();
    // An alpha row was double-clicked: the frame opens Channel Options.
    void channelOptionsRequested();

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;
    void changeEvent(QEvent* event) override;

private:
    enum class RowKind { Color, Alpha, LayerMask, QuickMask };
    struct Row {
        QString name;
        QString shortcut;
        RowKind kind=RowKind::Color;
        int alpha = -1;          // the alpha channel's index, or -1 for a colour row
        QToolButton* eye = nullptr;
        QLabel* thumbnail = nullptr;
        QWidget* widget = nullptr;  // the row's own widget (for its surface)
    };

    void rebuild(const QString& mode, const QStringList& alphaNames, bool storedPlates);
    void addRow(const QString& name, const QString& shortcut, int alpha, RowKind kind=RowKind::Color);
    void refreshThumbnails();
    void selectRow(int index);
    void setRgbVisibility(int mask);
    void toggle(int index);
    void toggleAlpha(int alpha);
    void updateAlphaEyes();
    void notifyCompositeChannelChanged();
    void updateFooter();
    void styleRows();
    int selectedAlpha() const;
    // Show the mask channel's layer alone (solo) when `row` is the mask row,
    // else restore the composite; drives the view-only solo view.
    void applyChannelSolo(int row);
    void updateCtrlOverlay(int index, const QPoint& pos, Qt::KeyboardModifiers mods);
    // The list row under a viewport position, or -1 outside any row.
    int rowAt(const QPoint& viewportPos) const;
    // Load the row as a selection: an alpha row via `load_selection_target`, a
    // colour row (or the composite) via `load_channel_selection` under `mask_`.
    void loadRowSelection(int row, Qt::KeyboardModifiers mods);
    void startChannelDrag(int row);
    bool duplicateChannelFromMime(const QMimeData* mime);

    PictureView* view_ = nullptr;
    QMetaObject::Connection viewChanged_;
    std::optional<bool> compositeChannelActive_;
    QListWidget* list_ = nullptr;
    QLabel* ctrlOverlay_ = nullptr;
    QList<Row> rows_;
    QString mode_;
    bool legacyShortcuts_ = false;
    int alphaCount_ = -1;
    bool storedPlates_ = false;
    QStringList alphaNames_;
    int dragRow_ = -1;
    QPoint dragStart_;
    int mask_ = 0x7;
    QSet<int> shownAlphas_;
    // The active layer's mask channel row (`-1` when it has no raster mask) and
    // its name, so `refresh` rebuilds when the mask appears or disappears.
    int maskRowIndex_ = -1;
    int quickMaskRowIndex_ = -1;
    bool quickMask_ = false;
    QString maskName_;
    // Guards the panel's own row changes during `rebuild` from ending a solo.
    bool syncing_ = false;
    // The colour rows the eyes drive (composite first), 0 when they are disabled.
    int liveRows_ = 0;
    QToolButton* load_ = nullptr;
    QToolButton* save_ = nullptr;
    QToolButton* add_ = nullptr;
    QToolButton* remove_ = nullptr;
};

} // namespace pictura
