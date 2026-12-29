#pragma once

#include <QtCore/QPointer>
#include <QtWidgets/QToolBar>

#include <functional>
#include <utility>
#include <vector>

#include "tools.h"

class QAction;
class QButtonGroup;
class QComboBox;
class QEvent;
class QStackedWidget;
class QHBoxLayout;
class QIcon;
class QLabel;
class QMenu;
class QResizeEvent;
class QToolButton;

namespace pictura {

QIcon shapePathMenuIcon(int glyph);

class ToolController;
class BrushPresetPicker;
class NumericField;
struct NumericFieldConfig;

// Context-sensitive options bar: one stacked page per tool, switched by the
// frame when the active tool changes.
class OptionsBar : public QToolBar {
    Q_OBJECT

public:
    explicit OptionsBar(ToolController* controller, QWidget* parent = nullptr);

    void showTool(ToolId id);
    // Re-read the active document's bit depth and filter the Color Replacement
    // Mode menu for a 32-bit document.
    void refreshDocumentFacts();
    void retranslateUi();
    // Show the Free Transform page (appended after the per-tool pages); the
    // frame's `transformChanged` handler switches between the two.
    void showTransform();
    void showPuppetWarp();
    // The page the controller's state calls for: Puppet Warp, Free Transform,
    // or the active tool's.
    void showActivePage();
    // Show a page the frame owns (Quick Compare), adding it to the stack once.
    void showPage(QWidget* page);
    void refreshRulerReadout();
    // Enable the Move tool's Align and Distribute buttons (the frame decides
    // from the selected layers and the selection).
    void setAlignEnabled(bool align, bool distribute);
    // Enable the selection tools' `Select and Mask…` buttons (the frame decides
    // from Refine Edge's availability, matching the menu row).
    void setRefineEdgeEnabled(bool enabled);
    // Enable the type tools' Warp Text buttons (the frame decides: the current
    // layer is a type layer).
    void setWarpTextEnabled(bool enabled);
    // The type tools' Dynamic Text menu buttons: enabled for a type layer, On
    // Path only for on-path type, `shape` (0 None … 4 On Path) checked.
    void setDynamicTextState(bool enabled, bool onPath, bool horizontal, int shape);
    // The right-aligned workspace switcher: shows the active workspace and opens
    // the `Window > Workspace` menu.
    void setWorkspaceMenu(QMenu* menu);
    void setActiveWorkspace(const QString& name);
    QToolButton* workspaceSwitcherForTest() const { return workspaceSwitcher_; }
    // A widget pinned left of the workspace switcher: the theme and link
    // buttons where the platform menu bar has no corner (macOS).
    void setTrailingWidget(QWidget* widget);

signals:
    // The Type unit or the document resolution its fields convert at changed.
    void typeUnitChanged();
    // A panel toggle (Toggle the Brush panel, Toggle the Clone Source panel)
    // asks the frame to show or hide the panel with this object name.
    void panelToggleRequested(const QString& panel);
    void panelPresentationToggleRequested(const QString& panel);
    // The Move tool's Align / Distribute buttons; `edge` is 0 Top ... 5 Right.
    void alignRequested(int edge);
    void distributeRequested(int edge);
    // A selection tool's `Select and Mask…` button (opens Refine Edge).
    void refineEdgeRequested();
    // A type tool's Warp Text button (opens Type > Warp Text…).
    void warpTextRequested();
    // A type tool's Dynamic Text menu entry (0 None, 1 Circle, 2 Arch, 3 Bow,
    // 4 On Path).
    void dynamicTextRequested(int shape);
    void rulerStraightenRequested();

public:
    // Self-test hook: the controller the size field is wired to.
    ToolController* controllerForTest() const { return controller_; }
    // The session-command ports behind the crop, perspective, and type pages,
    // or null when the controller/handler does not provide them.
    CropBoxSession* cropBox() const { return controller_ ? controller_->cropBoxSession() : nullptr; }
    CropCommitSession* cropCommit() const
    {
        return controller_ ? controller_->cropCommitSession() : nullptr;
    }
    PerspectiveCropSession* perspectiveCrop() const
    {
        return controller_ ? controller_->perspectiveCropSession() : nullptr;
    }
    TextSession* textSession() const { return controller_ ? controller_->textSession() : nullptr; }
    // Test hook: the built options page for `id` (stack index = enum value).
    QWidget* pageForTest(ToolId id) const;
    // Test hooks: the Free Transform page and the stack's current page.
    QWidget* transformPageForTest() const { return transformPage_; }
    QWidget* currentPageForTest() const;
    // The Brush Preset picker behind every brush tip button, made on first use.
    BrushPresetPicker* brushPicker();

protected:
    void resizeEvent(QResizeEvent* event) override;
    void changeEvent(QEvent* event) override;

private:
    void layoutRightEdge();
    QWidget* buildPage(ToolId id);
    QWidget* buildPageBody(ToolId id);
    QWidget* buildCombinePage(ToolId id, bool withTolerance);
    QWidget* buildSelectionPage(ToolId id);
    QWidget* buildWandPage(ToolId id);
    // The `Select and Mask…` button the selection tools share.
    void addRefineEdgeButton(QHBoxLayout* layout, QWidget* page);
    QWidget* buildCropPage(ToolId id);
    QWidget* buildSlicePage(ToolId id);
    void refreshSliceAvailability();
    QWidget* buildPerspectiveCropPage(ToolId id);
    QWidget* buildAnnotationPage(ToolId id);
    QWidget* buildPaintPage(ToolId id);
    QWidget* buildHealingPage(ToolId id);
    QWidget* buildPatchPage(ToolId id);
    QWidget* buildContentAwareMovePage(ToolId id);
    QWidget* buildCountPage(ToolId id);
    // options_bar_paint.cpp: Red Eye, Color Replacement, and Mixer Brush, and
    // the brush tip button every brush bar shares.
    QWidget* buildRedEyePage(ToolId id);
    QWidget* buildColorReplacementPage(ToolId id);
    QWidget* buildMixerBrushPage(ToolId id);
    void addBrushTipFields(QHBoxLayout* layout, QWidget* page);
    // options_bar_stamp.cpp: Clone Stamp, Pattern Stamp, History Brush, Art
    // History Brush, and Eraser.
    QWidget* buildStampPage(ToolId id);
    QWidget* buildHistoryBrushPage(ToolId id);
    QWidget* buildArtHistoryBrushPage(ToolId id);
    QWidget* buildEraserPage(ToolId id);
    // options_bar_erase.cpp: Background Eraser and Magic Eraser.
    QWidget* buildBackgroundEraserPage(ToolId id);
    QWidget* buildMagicEraserPage(ToolId id);
    // options_bar_fill.cpp: Gradient and Paint Bucket.
    QWidget* buildGradientPage(ToolId id);
    QWidget* buildPaintBucketPage(ToolId id);
    // options_bar_retouch.cpp: Blur, Sharpen, Smudge, Dodge, Burn, and Sponge.
    QWidget* buildRetouchPage(ToolId id);
    QWidget* buildTonePage(ToolId id);
    // options_bar_pen.cpp: Pen and Freeform Pen.
    QWidget* buildPenPage(ToolId id);
    // The shape tools' page and its parts (options_bar_shape.cpp). An update
    // edits the shared ShapeOptions; the syncs re-read them into the page.
    using ShapeUpdate = std::function<void(const std::function<void(ShapeOptions&)>&)>;
    using ShapeSyncs = std::vector<std::function<void(const ShapeOptions&)>>;
    QWidget* buildShapePage(ToolId id);
    QWidget* buildRotateViewPage(ToolId id);
    // options_bar_navigate.cpp: the Hand and Zoom tools' multi-window options.
    QWidget* buildHandPage(ToolId id);
    QWidget* buildZoomPage(ToolId id);
    // options_bar_move.cpp: the Move tool's Align and Distribute buttons.
    QWidget* buildMovePage(ToolId id);
    // options_bar_eyedropper.cpp: the Eyedropper's Sample Size / Sample / ring.
    QWidget* buildEyedropperPage(ToolId id);
    void buildShapeAppearance(QWidget* page, QHBoxLayout* layout, const ShapeUpdate& update,
                              ShapeSyncs& syncs,
                              const std::function<ShapeOptions()>& read = {},
                              const std::function<bool()>& canEdit = {});
    void buildPathShapeControls(ToolId id, QWidget* page, QHBoxLayout* layout);
    void buildPenComponentCommands(ToolId id, QWidget* page, QHBoxLayout* layout);
    // The Path Operations drop-down (options_bar_shape.cpp): the five shape
    // path operations plus Merge Shape Components. `sync` updates the checked
    // operation and the button glyph.
    struct PathOperationsMenu {
        QToolButton* button = nullptr;
        QMenu* menu = nullptr;
        QAction* merge = nullptr;
        std::function<void(int)> sync;
    };
    PathOperationsMenu buildPathOperationsMenu(
        QWidget* page, const QString& buttonName, const QString& actionPrefix,
        const QString& mergeActionName, std::function<int()> current,
        std::function<void(int)> select, std::function<bool()> canMerge,
        std::function<void()> merge);
    QToolButton* buildShapeGeometryButton(ToolId id, QWidget* page, const ShapeUpdate& update,
                                          ShapeSyncs& syncs);
    static bool hasCustomShapeSize(const QByteArray& preset);
    QToolButton* buildShapePicker(QWidget* page, const ShapeUpdate& update, ShapeSyncs& syncs);
    QToolButton* buildArrowheadsButton(QWidget* page, const ShapeOptions& initial,
                                       const ShapeUpdate& update);
    // options_bar_type.cpp: the four Type tools.
    QWidget* buildTypePage(ToolId id);
    // options_bar_transform.cpp: the session-keyed Free Transform page and its
    // refresh from the live session.
    QWidget* buildTransformPage();
    QWidget* buildWarpFields(QWidget* page);
    void refreshTransformPage();
    void refreshWarpFields(PictureView* v, bool warping);
    // Apply the current page's size policy so only it sets the bar's minimum.
    void updateStackPolicies();
    void addStampPaintFields(QHBoxLayout* layout, QWidget* page);
    NumericField* addPercentField(QHBoxLayout* layout, QWidget* page, const QString& label,
                                  const QString& name, int value,
                                  std::function<void(int)> setter);
    // The Airbrush option: paint keeps building while the button is held still.
    QToolButton* addAirbrushToggle(QHBoxLayout* layout, QWidget* page, const QString& name,
                                   bool on, std::function<void(bool)> setter);
    static NumericFieldConfig numericConfig(double lo, double hi, double step, int decimals,
                                            const QString& suffix, bool popup,
                                            const QString& name, bool allowFractional = false);
    QButtonGroup* addModeButtons(QHBoxLayout* layout, QWidget* page, SelectionOptions* group,
                                 bool withIntersect);
    void addMagneticFields(QHBoxLayout* layout, QWidget* page, SelectionOptions* group);
    // The selection options group for `id` (Quick Selection has its own); the
    // shared family group is the fallback for handlers with no port.
    SelectionOptions* selectionGroupFor(ToolId id) const;
    QToolButton* toolButton(ToolId id, QWidget* parent);
    // Re-seed the Crop W/H fields from their mode (ratio values, or pixels in
    // `W x H x Resolution` mode).
    void syncCropFields();
    // Show/hide the Perspective Crop Apply/Cancel buttons from the quad state.
    void syncPerspectiveButtons();

    ToolController* controller_ = nullptr;
    QLabel* rulerReadout_ = nullptr;
    QToolButton* rulerStraighten_ = nullptr;
    // The family option groups, resolved once from the handlers' ports; the
    // pages write these directly (the group setters clamp and notify).
    PaintOptions* paint_ = nullptr;
    SelectionOptions* selection_ = nullptr;
    CropOptions* crop_ = nullptr;
    MoveGroup* move_ = nullptr;
    QComboBox* moveAutoSelect_ = nullptr;
    EyedropperGroup* eyedropper_ = nullptr;
    HealingGroup* healing_ = nullptr;
    PatchGroup* patch_ = nullptr;
    ContentAwareMoveGroup* contentAware_ = nullptr;
    RedEyeGroup* redEye_ = nullptr;
    ColorReplaceGroup* colorReplace_ = nullptr;
    QComboBox* colorReplaceMode_ = nullptr;
    int colorReplaceDepth_ = 0;
    double typePixelsPerUnit() const;
    double shownTypePixelsPerUnit_ = 1.0;
    QString shownTypeUnit_ = QStringLiteral("px");
    MixerGroup* mixer_ = nullptr;
    StampGroup* stamp_ = nullptr;
    EraserGroup* eraser_ = nullptr;
    BackgroundEraseGroup* backgroundErase_ = nullptr;
    int backgroundEraserSizeBeforePressure_ = 0;
    MagicEraseGroup* magicErase_ = nullptr;
    ArtHistoryGroup* artHistory_ = nullptr;
    GradientGroup* gradient_ = nullptr;
    BucketGroup* bucket_ = nullptr;
    PenGroup* pen_ = nullptr;
    ShapeGroup* shape_ = nullptr;
    TypeGroup* type_ = nullptr;
    HandGroup* hand_ = nullptr;
    ZoomGroup* zoom_ = nullptr;
    QStackedWidget* stack_ = nullptr;
    QToolButton* workspaceSwitcher_ = nullptr;
    QPointer<QWidget> trailing_;
    BrushPresetPicker* brushPicker_ = nullptr;
    // The Free Transform page, appended after the per-tool pages.
    QWidget* transformPage_ = nullptr;
    QWidget* puppetWarpPage_ = nullptr;
    // Transform page state: relative X/Y display and the W/H aspect link.
    bool transformRelative_ = false;
    bool transformLink_ = true;
    // True while Ctrl is held: the Move bar shows Auto-Select flipped.
    bool moveCtrlFlip_ = false;
    std::vector<QToolButton*> alignButtons_;
    std::vector<QToolButton*> distributeButtons_;
    // The brush tip buttons on every paint page, redrawn when the family changes.
    std::vector<std::function<void()>> brushTipRefreshers_;
    // The selection tools' `Select and Mask…` buttons, enabled together.
    std::vector<QToolButton*> refineEdgeButtons_;
    // The type tools' Warp Text buttons, enabled together.
    std::vector<QToolButton*> warpTextButtons_;
    // The type tools' Dynamic Text menu buttons, updated together.
    std::vector<QToolButton*> dynamicTextButtons_;
    // The Crop tool's user aspect-ratio presets (label, width:height pair).
    std::vector<std::pair<QString, QPointF>> cropPresets_;
    NumericField* cropWidthField_ = nullptr;
    NumericField* cropHeightField_ = nullptr;
    // The Perspective Crop Apply/Cancel buttons (visible only when the quad is
    // complete).
    QToolButton* perspectiveReset_ = nullptr;
    QToolButton* perspectiveApply_ = nullptr;
    QToolButton* perspectiveCancel_ = nullptr;
    // True while the `W x H x Resolution` entry drives the W/H fields as pixels.
    bool cropResolutionMode_ = false;
    // The W/H ratio values shown in ratio mode (1,1 for the free `Ratio` entry).
    double cropRatioW_ = 0.0;
    double cropRatioH_ = 0.0;
};

// Built-in pattern `index` as an icon, for the pattern pickers.
QIcon patternIcon(int index);

// options_bar_type.cpp, shared with the Character and Paragraph panels: the
// Type tools' size menu (px; any value 1-1296 can be typed), the paragraph
// alignment glyph (`justification` 0 left, 1 right, 2 centre; top / bottom /
// centre for vertical type), and the text colour swatch.
QList<int> typeSizes();
QIcon typeAlignIcon(int justification, bool vertical, const QColor& color);
QIcon typeSwatchIcon(const QColor& color);

} // namespace pictura
