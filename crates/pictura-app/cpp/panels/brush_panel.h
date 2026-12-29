#pragma once

#include <QtCore/QHash>
#include <QtGui/QImage>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QWidget>

#include "tool_options.h"

#include <functional>
#include <vector>

class QCheckBox;
class QComboBox;
class QVBoxLayout;
class QPushButton;
class QLabel;
class QListWidget;
class QListWidgetItem;
class QStackedWidget;
class QToolButton;

namespace pictura {

class BristlePreview;
class NumericField;
class ToolController;
class TipShapeView;

// Window > Brush (F5): the Brush Tip Shape page and the Shape Dynamics,
// Scattering, Texture, Dual Brush, Color Dynamics, Transfer, and Brush Pose
// pages, then the Noise, Wet Edges, Build-up, Smoothing, and Protect Texture
// toggles. A row of standard
// round tips, Size, Flip X / Flip Y, Angle, Roundness, Hardness, and Spacing,
// over the controller's brush fields that every painting tool shares, with the
// engine's stroke preview underneath. Each dynamics set has an enable checkbox
// and a padlock. The Build-up row is the Brush's Airbrush flag, shared with the
// options bar; Wet Edges is the presets' Wet Edges flag.
// ponytail: no docked Brush Presets panel; its button opens the picker, and
// Spacing is always on (no velocity spacing).
class BrushPanel : public QWidget {
    Q_OBJECT

public:
    explicit BrushPanel(QWidget* parent = nullptr);

    void setController(ToolController* controller);
    // Re-read the controller's tip into the fields and redraw the preview.
    void refresh();
    // The Brush Presets button, so the frame can anchor the shared picker.
    QWidget* presetsButton() const { return presetsButton_; }

    // Self-test hook: the preview's current pixels.
    QImage previewForTest() const;

signals:
    void brushPresetsRequested();

protected:
    void changeEvent(QEvent* event) override;

private:
    void refreshAirbrush();
    // Redraw the engine stroke preview in the active family's ink.
    void refreshPreview();
    void buildMediaTips(QWidget* page, QVBoxLayout* layout);
    void refreshMediaTips();
    // Rebuild the preset glyphs in the active family's icon ink.
    void updateTipIcons();
    void buildDynamicsPages();
    void refreshDynamics();
    void updateDynamics(const std::function<void(BrushDynamics&)>& edit);
    void setSelectedSetLock(bool locked);
    QListWidgetItem* selectedSetItem() const;

    ToolController* controller_ = nullptr;
    PaintOptions* paint_ = nullptr;
    NumericField* size_ = nullptr;
    NumericField* angle_ = nullptr;
    NumericField* roundness_ = nullptr;
    NumericField* hardness_ = nullptr;
    NumericField* spacing_ = nullptr;
    QCheckBox* flipX_ = nullptr;
    QCheckBox* flipY_ = nullptr;
    QCheckBox* bristleEnabled_ = nullptr;
    QComboBox* bristleShape_ = nullptr;
    NumericField* bristleDensity_ = nullptr;
    NumericField* bristleLength_ = nullptr;
    NumericField* bristleThickness_ = nullptr;
    NumericField* bristleStiffness_ = nullptr;
    BristlePreview* bristlePreview_ = nullptr;
    QWidget* mediaControls_ = nullptr;
    QWidget* erodibleControls_ = nullptr;
    QWidget* sprayControls_ = nullptr;
    QComboBox* tipFamily_ = nullptr;
    QComboBox* erodibleShape_ = nullptr;
    NumericField* erodibleSoftness_ = nullptr;
    NumericField* sprayDistortion_ = nullptr;
    NumericField* sprayGranularity_ = nullptr;
    NumericField* spraySpatterSize_ = nullptr;
    NumericField* spraySpatterAmount_ = nullptr;
    QPushButton* sampleSize_ = nullptr;
    TipShapeView* shape_ = nullptr;
    QLabel* preview_ = nullptr;
    QListWidgetItem* buildUp_ = nullptr;
    QPushButton* presetsButton_ = nullptr;
    QListWidget* sets_ = nullptr;
    QStackedWidget* pages_ = nullptr;
    QToolButton* lockButton_ = nullptr;
    std::vector<QToolButton*> tipButtons_;
    QHash<QString, QWidget*> dynWidgets_;
    std::vector<std::function<void(const BrushDynamics&)>> dynRefreshers_;
};

} // namespace pictura
