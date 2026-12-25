#pragma once

#include <QtCore/QByteArray>
#include <QtCore/QString>
#include <QtCore/QStringList>
#include <QtGui/QColor>
#include <QtWidgets/QWidget>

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

// Window > Properties (PAN-006). For an adjustment layer it builds the
// adjustment's controls from the engine's per-kind descriptor
// (`adjustment_page`), edits live on the canvas, and records one "Modify …
// Layer" state per gesture (a slider release, a field or toggle change, or a
// pause in a curve drag); the footer carries Clip to Layer, Reset, Toggle
// Visibility, and Delete. A pixel or background layer gets the CC-style
// pixel-layer page (header tabs, Transform, Align and distribute); any other
// non-adjustment layer gets a read-only summary (kind, size, position, blend,
// opacity, fill, mask, locks) — a post-CS6 page photorust has, ported on
// request (#70). A masked layer's controls live on the header's Mask tab.
// Below the page, or with no active layer a "Document" header, sits the
// post-CS6 Canvas section: W/H (a centred Canvas Size, proportions optionally
// linked), the resolution, and the Mode / Bits per Channel menus, which route
// through Image ▸ Mode. With no document it reads No Properties.
// Ported from photorust's PropertiesPanel; Kooka's panel column hosts it.
// ponytail: no Previous State toggle or Auto-Select menu items; the controls an
// engine descriptor omits are absent.
// The Canvas section has no X/Y, orientation toggle, or Fill menu, and the
// resolution is read-only.
class CommandRegistry;

class PropertiesPanel : public QWidget {
    Q_OBJECT

public:
    explicit PropertiesPanel(QWidget* parent = nullptr);

    void setView(PictureView* view);
    void updateLevelsClipping();
    void setTools(ToolController* tools);
    void refresh();
    void thumbnailActivated(const QString& path, AdjustmentTarget target);
    void scheduleThresholdSelectionRefresh();
    // Commit a pending live edit before a footer command changes the layer.
    void flushPending() { commit(); }
    void setCommandRegistry(CommandRegistry* registry) { registry_ = registry; }
    QString currentPath() const { return path_; }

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
    void adjustmentTargetRequested(const QString& path, AdjustmentTarget target);
    // The Canvas section's Mode / Bits per Channel menus; the window runs the
    // Image ▸ Mode conversion (with its dialogs) and refreshes.
    void modeRequested(const QString& mode);
    void depthRequested(int bits);
    // The pixel layer page's Align / Distribute buttons; the window reuses the
    // Move tool's handlers.
    void alignRequested(int edge);
    void distributeRequested(int edge);

private:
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
    // Show the layer page's content (0) or mask (1) tab.
    void setLayerTab(int index);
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
    QToolButton* vectorTab_ = nullptr;
    quint64 adjustmentContent_ = 0;
    bool adjustmentTabs_ = false;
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
    // True while the header's Mask tab is selected for a masked layer.
    bool showMaskTab_ = false;

    // Canvas section.
    QWidget* canvas_ = nullptr;
    QSpinBox* width_ = nullptr;
    QSpinBox* height_ = nullptr;
    QToolButton* link_ = nullptr;
    QLabel* resolution_ = nullptr;
    QComboBox* mode_ = nullptr;
    QComboBox* depth_ = nullptr;
    CommandRegistry* registry_ = nullptr;
};

} // namespace pictura
