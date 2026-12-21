#pragma once

#include <QtCore/QHash>
#include <QtCore/QPoint>
#include <QtGui/QIcon>
#include <QtWidgets/QWidget>

#include "preset_store.h"

class QListWidget;
class QMenu;
class QToolButton;

namespace pictura {

class PictureView;

/// MIME type of a style dragged out of the Styles panel: the preset's native
/// bytes. The Layers panel and the canvas apply it to the layer it lands on.
inline constexpr char kStylePresetMimeType[] = "application/x-pictura-style-preset";

/// Apply the style preset `native` to `paths` in `view` as one history state;
/// `append` adds its effects instead of replacing the style. Returns how many
/// layers changed.
int applyStylePreset(PictureView& view, const QStringList& paths, const QByteArray& native,
                     bool append);

// The CS6 Styles panel: thumbnails of the shared Styles preset list. Clicking
// applies a style to the selected layers (Shift adds, Alt deletes), dragging
// one applies it where it is dropped, and the footer and menu create, clear,
// rename and delete styles and manage style libraries.
class StylesPanel : public QWidget {
    Q_OBJECT

public:
    enum class DisplayMode { TextOnly, SmallThumbnail, LargeThumbnail, SmallList, LargeList };

    explicit StylesPanel(QWidget* parent = nullptr);

    void attachPresetStore(PresetStore& store);
    void setView(PictureView* view);
    // Re-read the active layer, for the footer's enabled state.
    void refresh();

    void applyRow(int row, bool append);
    bool createStyle(const QString& name, bool includeEffects = true, bool includeBlending = true);
    void clearStyle();
    void renameCurrent(const QString& name);
    void deleteRow(int row);
    void setDisplayMode(DisplayMode mode);
    DisplayMode displayMode() const { return displayMode_; }
    bool canCreateStyle() const;

    void runPresetCommand(const QString& action);
    void updatePanelMenu(QMenu* menu);

    QListWidget* listForTest() const { return list_; }
    QToolButton* newButtonForTest() const { return newButton_; }
    QToolButton* clearButtonForTest() const { return clearButton_; }
    QToolButton* deleteButtonForTest() const { return deleteButton_; }

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    void rebuild();
    void updatePresentation();
    void updateButtons();
    void createInteractive();
    void renameInteractive();
    void startDrag(int row);
    QIcon thumbnail(const PresetRow& row);
    QString uniqueName(const QString& base) const;
    const PresetRow* rowAt(int row) const;

    PresetStore* presets_ = nullptr;
    PictureView* view_ = nullptr;
    QListWidget* list_ = nullptr;
    QToolButton* clearButton_ = nullptr;
    QToolButton* newButton_ = nullptr;
    QToolButton* deleteButton_ = nullptr;
    DisplayMode displayMode_ = DisplayMode::SmallThumbnail;
    QHash<quint64, QIcon> thumbnails_;
    QPoint pressPos_;
    int pressRow_ = -1;
    Qt::KeyboardModifiers pressModifiers_;
    bool updating_ = false;
};

} // namespace pictura
