#pragma once

#include "panel_content.h"

#include <QtCore/QByteArray>
#include <QtCore/QString>
#include <QtCore/QStringList>
#include <QtGui/QColor>

#include "adjustment_target.h"
#include "api/layers_api.h"
#include "panels/properties_dynamic_text.h"

#include <functional>
#include <utility>

class QButtonGroup;
class QComboBox;
class QFormLayout;
class QLabel;
class QMenu;
class QPushButton;
class QSpinBox;
class QStackedWidget;
class QTimer;
class QToolButton;
class QVBoxLayout;

namespace pictura {

class AdjustmentControls;
class ToolController;
class NumericField;
class ToolController;
class PictureView;
class PresetCombo;
class PropertiesMaskPage;
class PropertiesPixelLayer;

// A persistent header and action bar frame one scrolling contextual editor.
// Adjustment changes coalesce into one history state per gesture. Layer and
// mask selection routes through Layers so a pending transform can veto it.
class CommandRegistry;

class PropertiesPanel : public PanelContent {
    Q_OBJECT

public:
    explicit PropertiesPanel(QWidget* parent = nullptr);

    void setView(PictureView* view) override;
    void updateLevelsClipping();
    void setTools(ToolController* tools);
    void thumbnailActivated(const QString& path, AdjustmentTarget target);
    void scheduleThresholdSelectionRefresh();
    // Commit a pending live edit before a footer command changes the layer.
    void flushPending() { commit(); }
    void setCommandRegistry(CommandRegistry* registry);
    void setGuideOptions(int rulerUnit, bool dashed);
    QString currentPath() const { return path_; }
    bool targetsLayerMask(const PictureView* view, const QString& path) const
    {
        return view_ == view && path_ == path && adjustmentTarget_ == AdjustmentTarget::LayerMask;
    }

    // The header: the adjustment's name, "Layer Properties", "Document", or
    // "No Properties".
    QString messageForTest() const;
    // The control editing `key`, for the Qt Test.
    QWidget* controlForTest(const QString& key) const;
    QString pathForTest() const { return path_; }
    // Commit any pending live edit now (as the commit timer would).
    void commitForTest() { commit(); }
    // The Canvas section's controls, for the Qt Test.
    QSpinBox* canvasWidthForTest() const { return width_; }
    QSpinBox* canvasHeightForTest() const { return height_; }
    QToolButton* canvasLinkForTest() const { return link_; }
    QComboBox* modeForTest() const { return mode_; }
    QComboBox* depthForTest() const { return depth_; }
    QString resolutionForTest() const;
    // Whether the layer page's Mask section is currently shown.
    bool maskSectionVisibleForTest() const;
    // Whether the layer page's Vector Mask section is currently shown.
    bool vectorMaskSectionVisibleForTest() const;
    // The pixel-layer content page and the header's content / mask tabs.
    PropertiesPixelLayer* pixelLayerForTest() const { return pixelContent_; }
    QToolButton* pictureTabForTest() const { return pictureTab_; }
    QToolButton* maskTabForTest() const { return maskTab_; }
    DynamicTextSection* dynamicTextForTest() const { return dynamicText_; }
    // The Preset menu, for the Qt Test.
    PresetCombo* presetComboForTest() const { return preset_; }
    bool canSavePresetForTest() const;
    bool canAutoCorrect() const;
    // Run a Properties panel-menu entry (`savePreset`, `loadPreset`).
    void performPanelMenuAction(const QString& id);
    // Enable / disable the panel-menu entries as the active layer changes.
    void updatePanelMenu(QMenu* menu);
    // Replace the modal name / pick prompts in a test.
    void setPresetNameProviderForTest(std::function<QString()> provider)
    {
        presetNameProvider_ = std::move(provider);
    }
    void setPresetPickProviderForTest(std::function<QString(const QStringList&)> provider)
    {
        presetPickProvider_ = std::move(provider);
    }

signals:
    void maskColorRangeRequested();
    void adjustmentTargetRequested(const QString& path, AdjustmentTarget target);
    // The Canvas section's Mode / Bits per Channel menus; the window runs the
    // Image ▸ Mode conversion (with its dialogs) and refreshes.
    void modeRequested(const QString& mode);
    void depthRequested(int bits);
    void rulerUnitRequested(int unit);
    void guideStyleRequested(bool dashed);
    // The pixel layer page's Align / Distribute buttons; the window reuses the
    // Move tool's handlers.
    void alignRequested(int edge);
    void distributeRequested(int edge);

private:
    void refreshContent() override;
    // The selected layer's path and its Layers-panel row, or empty / -1.
    QString activePath() const;
    void finishAdjustment();
    void showNothing();
    void showLayer(const pictura::layers_api::LayerRow& row);
    void showAdjustment(const QStringList& page);
    void refreshCurvesContext();
    // Apply a preset block as one "Modify … Layer" state.
    void applyPresetBlock(const QByteArray& block);
    QPushButton* makeAutoButton(QWidget* parent);
    void placeAutoButton();
    void setClippingPreview(bool enabled);
    void applyAuto(bool showOptions);
    void savePreset();
    void loadPreset();
    // Shrink the hidden pages so the stack sizes to the current one.
    void setPage(int index);
    void requestTarget(AdjustmentTarget target);
    void buildCanvas(QVBoxLayout* layout);
    void refreshCanvas();
    // W or H was edited: resize the canvas about its centre.
    void applyCanvasSize();
    // Write one parameter live, then (re)arm the commit.
    void push(const QString& key, double value);
    // Apply the coalesced preview (latest value or curve) and re-arm the commit.
    void applyPendingPreview();
    // Apply a pending preview immediately, before a commit.
    void flushPendingPreview();
    void edited();
    void commit();

    PictureView* view_ = nullptr;
    ToolController* tools_ = nullptr;
    bool levelsClipping_ = false;
    bool levelsPicking_ = false;
    bool autoSelectCurves_ = false;
    bool autoSelectParameter_ = false;
    bool focusNextAdjustment_ = false;
    QString curveContextPath_;
    QString curveContextMode_;
    bool curveGestureActive_ = false;
    QString path_;
    QString title_;
    QString kind_;
    bool dirty_ = false;
    bool thresholdSelectionRefreshPending_ = false;
    bool autoDialogOpen_ = false;
    std::function<QString()> presetNameProvider_;
    std::function<QString(const QStringList&)> presetPickProvider_;

    QLabel* header_ = nullptr;
    QToolButton* pictureTab_ = nullptr;
    QToolButton* maskTab_ = nullptr;
    QWidget* presetRow_ = nullptr;
    quint64 layerIdentity_ = 0;
    AdjustmentTarget adjustmentTarget_ = AdjustmentTarget::Content;
    QButtonGroup* layerTabs_ = nullptr;
    QStackedWidget* stack_ = nullptr;
    QTimer* commitTimer_ = nullptr;
    QTimer* previewTimer_ = nullptr;
    QString pendingKey_;
    double pendingValue_ = 0.0;
    bool pendingValueValid_ = false;
    int pendingCurveChannel_ = -1;
    QString pendingCurvePoints_;
    bool pendingCurveValid_ = false;

    AdjustmentControls* controls_ = nullptr;
    PresetCombo* preset_ = nullptr;
    QPushButton* autoButton_ = nullptr;
    QWidget* footer_ = nullptr;
    QToolButton* clip_ = nullptr;
    QToolButton* visible_ = nullptr;
    QToolButton* remove_ = nullptr;

    // Layer page.
    QFormLayout* info_ = nullptr;
    QWidget* layerPage_ = nullptr;
    QStackedWidget* layerBody_ = nullptr;
    QWidget* contentPage_ = nullptr;
    QWidget* summaryPage_ = nullptr;
    PropertiesPixelLayer* pixelContent_ = nullptr;
    PropertiesMaskPage* maskPage_ = nullptr;
    // Dynamic Text section, shown only for a type layer.
    DynamicTextSection* dynamicText_ = nullptr;

    // Canvas section.
    QWidget* canvas_ = nullptr;
    QSpinBox* width_ = nullptr;
    QSpinBox* height_ = nullptr;
    QToolButton* link_ = nullptr;
    QToolButton* portrait_ = nullptr;
    QToolButton* landscape_ = nullptr;
    QComboBox* rulerUnits_ = nullptr;
    QComboBox* guideStyle_ = nullptr;
    QPushButton* crop_ = nullptr;
    QLabel* resolution_ = nullptr;
    QComboBox* mode_ = nullptr;
    QComboBox* depth_ = nullptr;
    CommandRegistry* registry_ = nullptr;
};

} // namespace pictura
