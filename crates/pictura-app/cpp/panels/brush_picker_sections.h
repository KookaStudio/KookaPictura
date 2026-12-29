#pragma once

#include <QtCore/QList>
#include <QtCore/QString>
#include <QtWidgets/QListWidget>

#include <functional>
#include <optional>

#include "../preset_store.h"

namespace pictura {

// The Brush Preset picker's grid: brush cells under full-width section headers.
// Dragging the selected brushes, or a header, onto a section reports a drop.
// A header carries -1 as its preset index and its section name in the role below.
class BrushSectionGrid : public QListWidget {
public:
    static constexpr int kSectionRole = Qt::UserRole + 1;

    explicit BrushSectionGrid(QWidget* parent = nullptr);

    // Library indices of the selected brushes.
    QList<int> selectedRows() const;

    // Called from the event loop after the drop, so a handler may rebuild the grid.
    std::function<void(const QList<int>& rows, const QString& section)> brushesDropped;
    std::function<void(const QString& group, const QString& section)> groupDropped;

    void addHeader(const QString& section, bool collapsed);

protected:
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void startDrag(Qt::DropActions supportedActions) override;
    void dragEnterEvent(QDragEnterEvent* event) override;
    void dragMoveEvent(QDragMoveEvent* event) override;
    void dragLeaveEvent(QDragLeaveEvent* event) override;
    void dropEvent(QDropEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;

private:
    QSize headerSize() const;
    QString sectionAt(const QPoint& pos) const;
    void markDropSection(const QString& section);

    QString pressedGroup_;
    QPoint pressedAt_;
};

struct BrushSection {
    QString name;
    QList<int> rows;
};

// The leading section of recently used brushes, which is not a group.
QString recentBrushSection();

// The section a library brush belongs to: its group when it has one, else a
// family for a built-in and My Brushes for the rest.
QString brushSectionName(const PresetRow& row);

// Library indices grouped by section, the default families first and the others
// in library order. `recent` rows form a leading section. `needle` keeps the
// brushes whose own or section name contains it.
QList<BrushSection> brushSections(const QList<PresetRow>& rows, const QList<int>& recent,
                                  const QString& needle);

// Every group in display order.
QStringList brushGroupNames(const PresetRows& rows);
// The groups a brush can move to: the current ones and the default sections.
QStringList brushGroupTargets(const PresetRows& rows);

// The library after a group edit; nothing when a brush record cannot be written.
// `moveBrushes` adds the brushes at the end of `group`, creating it if needed,
// and `moveGroup` gives `group` the place of the group `onto`.
std::optional<PresetRows> moveBrushes(PresetRows rows, const QList<int>& moved, const QString& group);
std::optional<PresetRows> renameGroup(PresetRows rows, const QString& group, const QString& name);
std::optional<PresetRows> moveGroup(PresetRows rows, const QString& group, const QString& onto);

} // namespace pictura
