#pragma once

#include <QtCore/QList>
#include <QtCore/QStringList>

#include <QtCore/QPoint>
#include <QtCore/QSet>
#include <QtCore/QString>
#include <QtGui/QPixmap>
#include <QtWidgets/QWidget>

#include <optional>

#include "tool_options.h"

class QGridLayout;
class QLabel;
class QComboBox;
class QHideEvent;
class QLineEdit;
class QMenu;
class QShowEvent;
class QSlider;
class QPushButton;
class QSpinBox;
class QToolButton;

namespace pictura {

class BrushSectionGrid;
struct PresetRow;
class ToolController;
struct PaintTip;

// The Size slider's travel: the first half runs 1-100 px evenly, where most
// painting happens; the second climbs geometrically from 100 to 5000 px.
namespace brush_size_scale {
constexpr int kSteps = 1000;
int sizeAt(int position);
int positionOf(int size);
} // namespace brush_size_scale

// CS6's Brush Preset picker, the popup behind the options bar's brush tip
// button: a preview of the tip, Size and Hardness (a number and a slider each),
// the current preset's name, and the default brush set. Mixer Brush uses a
// compact layout with tip geometry and Size Control in place of the grid.
// A preset is a whole tip — size, hardness, roundness, angle, spacing, and the dynamics (scatter,
// count, jitters) — written into the controller every paint tool reads.
// Thumbnails are painted by the engine (`brush_dab_preview`), so they cannot
// drift from what the brush lays down.
// The cog menu offers New/Rename/Delete, display toggles, defaults, and
// library import/export; the + button opens CS6's New Brush dialog. Brushes are
// listed in groups, edited from the grid's context menu or by dragging.
// ponytail: the sampled-image tips (chalk, charcoal, spatter, grass) are
// scatter/jitter presets.
class BrushPresetPicker : public QWidget {
    Q_OBJECT

public:
    explicit BrushPresetPicker(ToolController* controller, QWidget* parent = nullptr);

    // Re-read the controller and show below `anchor`, kept on screen.
    void popUpUnder(QWidget* anchor);

    // Re-read the controller and show at `globalPos`, kept on screen (the
    // canvas right-click path).
    void popUpAt(const QPoint& globalPos);

    // The controller's current tip at `edge` px square, for the bar's button.
    static QPixmap tipIcon(const PaintTip& tip, int edge);

    int presetCount() const;
    void bindPanel(QWidget* panel);
    static QByteArray builtInBytes(int index, const QString& name);
    static QPixmap libraryIcon(const PresetRow& row, int edge);
    static QStringList builtInNames();
    // The four presets added for issue #731, for the options bar's quick list.
    static int additionalPresetCount();
    static QString additionalPresetName(int index);
    static QPixmap additionalPresetIcon(int index, int edge);
    void chooseAdditionalPreset(int index);
    // Self-test hook: pick preset `index` as a click on the grid would.
    void choosePresetForTest(int index);

signals:
    void presetChosen(int index);
    // The picker is shown or hidden, so the canvas can pin or clear the
    // brush-size preview ring.
    void opened();
    void closed();

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;
    void showEvent(QShowEvent* event) override;
    void hideEvent(QHideEvent* event) override;
    void changeEvent(QEvent* event) override;

private:
    void sync();
    void applyPreset(int index);
    void buildGrid();
    void applyLibraryRow(int index);
    void selectItemForIndex(int index);
    void toggleSection(const QString& name);
    int selectedRowIndex() const;
    void buildGroupEditing();
    void showGridMenu(const QPoint& pos);
    // Ask for a group name no other group has; empty when cancelled or refused.
    QString askGroupName(const QString& title, const QString& current);
    void newBrushGroup();
    void renameBrushGroup(const QString& group);
    void moveSelectedBrushes(const QList<int>& rows, const QString& group);
    void moveBrushGroup(const QString& group, const QString& onto);
    // Save the outcome of a group edit, keeping the current brush and the scroll.
    bool commitGroups(std::optional<QList<PresetRow>> rows);
    void newBrushPreset();
    void renameBrush(int index);
    void renameBrush() { renameBrush(selectedRowIndex()); }
    void deleteBrush() { deleteBrush(selectedRowIndex()); }
    void deleteBrush(int index);
    void appendDefaultBrushes();
    void updateSizePressureWarning();
    void buildHealingSizeInput(QGridLayout* layout);
    void syncHealingSizeInput(bool healing);
    // Place the overlay with its top-left at `globalTopLeft`, clamped to the
    // parent rect (the overlay is an in-window child, not a top-level window).
    void moveWithinParent(const QPoint& globalTopLeft);

    ToolController* controller_ = nullptr;
    PaintOptions* paint_ = nullptr;
    bool updating_ = false;
    QLabel* preview_ = nullptr;
    QPushButton* sampleSize_ = nullptr;
    QSpinBox* size_ = nullptr;
    QSlider* sizeSlider_ = nullptr;
    QSpinBox* hardness_ = nullptr;
    QSlider* hardnessSlider_ = nullptr;
    QWidget* tipControls_ = nullptr;
    QSpinBox* spacing_ = nullptr;
    QSpinBox* angle_ = nullptr;
    QSpinBox* roundness_ = nullptr;
    QComboBox* sizeControl_ = nullptr;
    QLabel* toleranceLabel_ = nullptr;
    QComboBox* toleranceControl_ = nullptr;
    QLabel* sizePressureWarning_ = nullptr;
    QLabel* sizeControlLabel_ = nullptr;
    QSlider* spacingSlider_ = nullptr;
    QLabel* pressureControlLabel_ = nullptr;
    QComboBox* pressureControl_ = nullptr;
    QLabel* pressureWarning_ = nullptr;
    QLabel* current_ = nullptr;
    BrushSectionGrid* grid_ = nullptr;
    QLineEdit* search_ = nullptr;
    QToolButton* menuButton_ = nullptr;
    QToolButton* addButton_ = nullptr;
    QMenu* menu_ = nullptr;
    bool showNames_ = false;
    bool showStroke_ = false;
    bool showTip_ = true;
    bool showAdditionalInfo_ = false;
    bool showRecent_ = false;
    bool showSearch_ = true;
    // ponytail: collapsed sections last for the session only.
    QSet<QString> collapsedSections_;
    int currentIndex_ = -1;
    QList<int> recentRows_;
};

} // namespace pictura
