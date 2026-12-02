#pragma once

// CS6's Blur Gallery workspace as the Field Blur, Iris Blur, Tilt-Shift, and
// (post-CS6) Path Blur and Spin Blur entries open it: the picture with its
// on-image pins, paths, or spins beside a Blur Tools panel and the Effects /
// Motion Effects / Noise tabbed panel. Each of the five effects keeps its own
// pin list here and can
// be switched on with its row's checkbox; the selected effect (its row's
// name, or checking it) is the one the canvas edits, and its arrow opens its
// controls, closing the row that was open. The command's kind opens with
// that effect on and selected. The preview re-renders the
// document through `filter_proxy_composite`, with the active layer filtered;
// the document is untouched until OK.

#include <QtCore/QPointer>
#include <QtCore/QByteArray>
#include <QtCore/QList>
#include <QtCore/QPointer>
#include <QtGui/QImage>
#include <QtWidgets/QDialog>

#include "blur_gallery_canvas.h"
#include "filter_commands.h"

class QTimer;
class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QSlider;
class QTabWidget;
class QToolButton;
class QVBoxLayout;

namespace pictura {

class LightRangeSlider;
class PictureView;

class BlurGalleryDialog : public QDialog {
    Q_OBJECT

public:
    BlurGalleryDialog(PictureView* view, const FilterCommandSpec& spec,
                      QWidget* parent = nullptr);
    ~BlurGalleryDialog() override;

    // The kind OK commits: the one effect switched on (`field-blur`,
    // `iris-blur`, `tilt-shift`, `path-blur`, `spin-blur`), `blur-gallery`
    // for several, or empty for none.
    QString kind() const;
    // `kind()`'s slots. A single effect: the count, then per pin `(x, y,
    // blur)` for Field, `(x, y, radius x, radius y, angle, squareness,
    // feather, blur)` for Iris, `(x, y, angle, focus above, focus below,
    // fade above, fade below, distortion, symmetric, blur)` for Tilt-Shift,
    // or per path `(point count, (x, y)×point count, start speed, end
    // speed)` then the motion section `(speed, taper, centered, rear sync,
    // strobe strength, strobe flashes)` for Path Blur, or per spin `(x, y,
    // radius x, radius y, angle, feather, blur angle, pivot x, pivot y)` then
    // `(strobe strength, strobe flashes, flash duration)` for Spin Blur.
    // `blur-gallery`: each effect's count and records in that order (0 for
    // one switched off), then the motion section and the flash duration.
    // Then the effects tail (bokeh
    // enabled/light/color/range, noise
    // enabled/amount/size/roughness/color/highlights/kind/seed).
    QList<double> values() const;
    // Slots in the opening command's layout; ignored unless whole, so empty
    // or malformed input keeps the defaults.
    void setValues(const QList<double>& values);

    BlurGalleryCanvas* canvas() const { return canvas_; }
    BlurGalleryMode selectedEffect() const { return active_; }
    bool effectEnabled(BlurGalleryMode mode) const { return effects_[int(mode)].enabled; }

    // Run the workspace modally; on OK `*kind` and `*out` are what to commit.
    // False for Cancel, or OK with every effect off.
    static bool get(PictureView* view, const FilterCommandSpec& spec,
                    const QList<double>& initial, QList<double>* out, QString* kind,
                    QWidget* parent);

private:
    struct Field {
        QLabel* label = nullptr;
        QDoubleSpinBox* spin = nullptr;
        QSlider* slider = nullptr;
        void setValue(double value);
        void setEnabled(bool on);
    };

    QWidget* buildOptionsBar();
    QWidget* buildBlurToolsPanel();
    QWidget* buildEffectsPanel();
    QWidget* buildBokehTab();
    QWidget* buildMotionTab();
    QWidget* buildNoiseTab();
    // One Blur Tools row: arrow, name, checkbox. `effect` is null for the
    // unimplemented rows, which list disabled.
    struct Effect;
    QWidget* effectRow(QWidget* parent, const QString& label, const QString& name,
                       Effect* effect);
    QWidget* buildEffectControls(QWidget* parent, BlurGalleryMode mode, const QString& name);
    // Path Blur's row and Motion Effects tab (blur_gallery_path.cpp).
    void buildPathControls(QWidget* box, QVBoxLayout* controls);
    // Spin Blur's records and strobe slots (blur_gallery_spin.cpp).
    void appendSpins(QList<double>* out) const;
    bool readSpins(const QList<double>& values, int* at, QList<BlurGalleryPin>* spins) const;
    void appendSpinStrobe(QList<double>* out) const;
    void readSpinStrobe(const QList<double>& values, int at);
    void setStrobeDuration(double degrees);
    // The Motion Effects tab fits Path and Spin Blur; Strobe Flash Duration
    // shows only for Spin Blur.
    void syncMotionTab();
    Field addField(QVBoxLayout* layout, QWidget* parent, const QString& label, const QString& name,
                   double minimum, double maximum, double value, int decimals,
                   const QString& suffix);
    QDoubleSpinBox* makeValueBox(QWidget* parent, const QString& name, double minimum,
                                 double maximum, double value);

    // Make `mode` the edited effect, switching it on (with a default pin
    // when it has none) and expanding its row.
    void selectEffect(BlurGalleryMode mode);
    void setEffectEnabled(BlurGalleryMode mode, bool on);
    void setExpanded(BlurGalleryMode mode, bool on);
    QList<BlurGalleryPin>& pins() { return effects_[int(active_)].pins; }
    // `values()` with every pin's amount multiplied by `scale`.
    QList<double> slotList(double scale) const;
    void appendPins(QList<double>* out, BlurGalleryMode mode, double scale) const;
    // Reads `count` pins of `mode` from `values` at `at`; false if short.
    bool readPins(const QList<double>& values, int* at, BlurGalleryMode mode,
                  QList<BlurGalleryPin>* pins) const;
    // Path Blur's records and motion section.
    void appendPaths(QList<double>* out, double scale) const;
    void appendMotion(QList<double>* out) const;
    bool readPaths(const QList<double>& values, int* at, QList<BlurGalleryPin>* paths) const;
    void readMotion(const QList<double>& values, int at);
    // The preset dropdown reads Custom while the strobe is on.
    void syncPreset();
    void syncPathControls();
    void setSelectedEndSpeed(double speed);
    void deleteSelectedPathPart();
    void readTail(const QList<double>& values, int tail);
    BlurGalleryPin defaultPin(BlurGalleryMode mode) const;
    void selectPin(int index);
    void pinsEdited();
    void deleteSelectedPin();
    void setSelectedBlur(double blur);
    void setSelectedDistortion(double distortion, bool symmetric);
    void syncControls();
    void effectsEdited();
    void scheduleRender();
    // The zoom field shows the canvas's live percentage, unless it is being
    // edited.
    void updateZoomLabel();
    // A drag or held slider: preview the draft size.
    bool interacting() const;
    void render();
    void pollRender();
    void cancelRender();

    bool hasOriginalDocument() const;
    QPointer<PictureView> view_;
    quint64 documentGeneration_ = 0;
    const FilterCommandSpec spec_;
    struct Effect {
        QList<BlurGalleryPin> pins;
        int selected = 0;
        bool enabled = false;
        QCheckBox* check = nullptr;
        QToolButton* arrow = nullptr;
        QToolButton* title = nullptr;
        QWidget* controls = nullptr;
        QDoubleSpinBox* blurSpin = nullptr;
        QSlider* blurSlider = nullptr;
    };
    static constexpr int kEffects = 5;
    Effect effects_[kEffects];
    BlurGalleryMode active_ = BlurGalleryMode::Field;
    BlurGalleryCanvas* canvas_ = nullptr;
    QLabel* hint_ = nullptr;
    // The bottom-left zoom field: an editable percentage box with CS6's
    // presets and the named views.
    QComboBox* zoomCombo_ = nullptr;

    // Tilt-Shift's row.
    QDoubleSpinBox* distortionSpin_ = nullptr;
    QSlider* distortionSlider_ = nullptr;
    QCheckBox* symmetric_ = nullptr;

    // Path Blur's row and the Motion Effects tab; shared by every path.
    QComboBox* pathPreset_ = nullptr;
    Field pathSpeed_;
    Field pathTaper_;
    QCheckBox* pathCentered_ = nullptr;
    Field pathEndSpeed_;
    QCheckBox* pathEditShapes_ = nullptr;
    Field strobeStrength_;
    Field strobeFlashes_;
    Field strobeDuration_;
    bool rearSync_ = false;

    QCheckBox* bokehEnabled_ = nullptr;
    Field bokehLight_;
    Field bokehColor_;
    LightRangeSlider* bokehRange_ = nullptr;
    QDoubleSpinBox* bokehRangeLow_ = nullptr;
    QDoubleSpinBox* bokehRangeHigh_ = nullptr;

    QTabWidget* effectsTabs_ = nullptr;
    QCheckBox* noiseEnabled_ = nullptr;
    QComboBox* noiseKind_ = nullptr;
    Field noiseAmount_;
    Field noiseSize_;
    Field noiseRoughness_;
    Field noiseColor_;
    Field noiseHighlights_;
    double noiseSeed_ = 1.0;

    QCheckBox* preview_ = nullptr;
    // The document as shown with Preview off.
    QImage proxy_;
    // The document with the active layer hidden, at the full and the draft
    // edge; the preview draws the filtered layer over one of them, so the
    // other layers are never blurred with it (the commit filters only the
    // active layer). The draft is null when the full proxy is already small.
    int proxyEdge_ = 0;
    int draftEdge_ = 0;
    bool renderPending_ = false;
    QTimer* renderWorkerPoll_ = nullptr;
};

} // namespace pictura
