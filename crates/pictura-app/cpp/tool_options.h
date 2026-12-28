#pragma once

#include <QtCore/QByteArray>
#include <QtCore/QPoint>
#include <QtCore/QPointF>
#include <QtCore/QPointer>
#include <QtCore/QString>
#include <QtCore/QStringList>
#include <QtGui/QColor>
#include <QtGui/QImage>

#include <algorithm>
#include <array>
#include <functional>
#include <utility>

namespace pictura {

class PictureView;

// How a selection edit combines with the existing selection (and the shape
// tools' mode buttons).
enum class SelectionMode { New, Add, Subtract, Intersect };

// The rectangular/elliptical marquee's constraint.
enum class MarqueeStyle { Normal, FixedRatio, FixedSize };

// The option groups a tool family owns. The concrete group is one of the
// classes below; `ToolController::optionsFor<T>` resolves it through the
// active handler's port.
class ToolOptions {
public:
    virtual ~ToolOptions() = default;
};

// The Color Replacement options bar: Mode 0 Normal … 24 Luminosity (23 Color,
// the engine's CS6 paint list), Sampling 0 Continuous / 1 Once / 2 Background
// Swatch, Limits 0 Discontiguous / 1 Contiguous / 2 Find Edges, Tolerance
// 0-100 %.
struct ColorReplaceOptions {
    int mode = 23;
    int sampling = 0;
    int limits = 1;
    int tolerance = 30;
    bool antialias = true;
};

// The Mixer Brush options bar (all 0-100 %) and its after-stroke toggles.
// Defaults are photorust's "Dry" preset; the spec leaves CS6's open. The
// reservoir is the paint on the brush (alpha 0: clean); it outlives strokes.
struct SliceOptions {
    int style = int(MarqueeStyle::Normal);
    double ratioWidth = 1.0;
    double ratioHeight = 1.0;
    int width = 100;
    int height = 100;
};

inline SliceOptions clampOptions(SliceOptions options)
{
    options.style = std::clamp(options.style, 0, 2);
    options.ratioWidth = std::clamp(options.ratioWidth, 0.1, 1000.0);
    options.ratioHeight = std::clamp(options.ratioHeight, 0.1, 1000.0);
    options.width = std::clamp(options.width, 1, 300000);
    options.height = std::clamp(options.height, 1, 300000);
    return options;
}

struct MixerOptions {
    int wet = 0;
    int load = 50;
    int mix = 0;
    int flow = 100;
    bool sampleAllLayers = false;
    bool solidLoad = false;
    QImage sampledLoad;
    bool loadAfterStroke = false;
    bool cleanAfterStroke = false;
    QColor reservoir = Qt::black;
};

// The Clone Stamp and Pattern Stamp options bars. Sample 0 Current Layer /
// 1 Current And Below / 2 All Layers; Ignore Adjustment Layers applies to All
// Layers only. `pattern` indexes the built-in patterns (stamp_pattern_name).
// The History Brush keeps its Airbrush here too; each tool has its own.
struct StampOptions {
    bool cloneAligned = true;
    int cloneSample = 0;
    bool ignoreAdjustments = false;
    int pattern = 0;
    QByteArray patternPreset;
    bool patternAligned = true;
    bool cloneAirbrush = false;
    bool patternAirbrush = false;
    bool historyAirbrush = false;
};

// The Eraser options bar: Mode 0 Brush / 1 Pencil / 2 Block, and Erase To
// History (Alt held while pressing does the same for one stroke).
struct EraserOptions {
    int mode = 0;
    bool toHistory = false;
};

// The Background Eraser options bar: Sampling 0 Continuous / 1 Once /
// 2 Background Swatch, Limits 0 Discontiguous / 1 Contiguous / 2 Find Edges,
// Tolerance 0-100 %, Protect Foreground Color.
struct BackgroundEraseOptions {
    int sampling = 0;
    int limits = 1;
    int tolerance = 50;
    bool protectForeground = false;
    int sizeControl = 0;
    int toleranceControl = 0;
};

// The Magic Eraser options bar: Tolerance 0-255 per channel (the Magic Wand's
// scale), Anti-alias, Contiguous, Sample All Layers, Opacity 0-100 %.
struct MagicEraseOptions {
    int tolerance = 32;
    bool antialias = true;
    bool contiguous = true;
    bool sampleAllLayers = false;
    int opacity = 100;
};

// The Art History Brush options bar: Style 0 Tight Short … 9 Loose Curl Long
// (art_history_style_name), Area in pixels, Tolerance 0-100 %. Tolerance
// starts at 0 (paint anywhere); the spec's unverified 100 would paint almost
// nowhere.
struct ArtHistoryOptions {
    int style = 0;
    int area = 50;
    int tolerance = 0;
};

// The Blur, Sharpen, and Smudge options bars (each tool keeps its own):
// Strength 1-100 %, Mode 0 Normal / 1 Darken / 2 Lighten / 3 Hue /
// 4 Saturation / 5 Color / 6 Luminosity, Sample All Layers, Sharpen's Protect
// Detail, and Smudge's Finger Painting.
struct RetouchOptions {
    int strength = 50;
    int mode = 0;
    bool sampleAllLayers = false;
    bool protectDetail = true;
    bool fingerPainting = false;
};

// The Dodge, Burn, and Sponge options bars (each tool keeps its own):
// `amount` 1-100 % is Dodge and Burn's Exposure and the Sponge's Flow. Dodge
// and Burn: Range 0 Shadows / 1 Midtones / 2 Highlights, Protect Tones, and
// Airbrush. Sponge: Mode 0 Desaturate / 1 Saturate, Vibrance.
struct ToneOptions {
    int amount = 50;
    int range = 1;
    bool protectTones = true;
    int spongeMode = 0;
    bool vibrance = true;
    bool airbrush = false;
};

// The Eyedropper options bar: Sample Size in pixels (odd, 1..101; 1 is the
// point sample), the Sample scope 0 Current Layer / 1 Current & Below /
// 2 All Layers / 3 All Layers No Adjustments / 4 Current & Below No
// Adjustments, and Show Sampling Ring.
struct EyedropperOptions {
    int sampleSize = 1;
    int scope = 2;
    bool ring = false;
};

struct NoteOptions {
    QString author;
    QColor color{0xe8, 0xc0, 0x3a};
};

inline NoteOptions clampOptions(NoteOptions options)
{
    if (!options.color.isValid()) options.color = NoteOptions{}.color;
    options.color.setAlpha(255);
    return options;
}

// The Gradient options bar: `preset` indexes the built-in gradients
// (gradient_preset_name), Style 0 Linear / 1 Radial / 2 Angle / 3 Reflected /
// 4 Diamond, Mode a Brush mode, Opacity 0-100 %.
struct GradientOptions {
    int preset = 0;
    // A Gradient Editor spec in JSON; when non-empty it replaces `preset`.
    QString gradient;
    int style = 0;
    QString mode = QStringLiteral("normal");
    int opacity = 100;
    bool reverse = false;
    bool dither = false;
    bool transparency = true;
};

// The Paint Bucket options bar: Fill 0 Foreground / 1 Pattern (`pattern`
// indexes the built-in patterns), Mode a Brush mode, Opacity 0-100 %,
// Tolerance 0-255 per channel, Anti-alias, Contiguous, All Layers. The default
// Tolerance is below the Magic Wand's 32 so an outline in a similar colour
// still stops the fill (#2039).
struct BucketOptions {
    int fill = 0;
    int pattern = 0;
    QByteArray patternPreset;
    QString mode = QStringLiteral("normal");
    int opacity = 100;
    int tolerance = 16;
    bool antialias = true;
    bool contiguous = true;
    bool allLayers = false;
};

// The Pen tool group's options: Mode 0 Shape / 1 Path / 2 Pixels (Pen and
// Freeform Pen), the Pen's Auto Add/Delete and Rubber Band, and the Freeform
// Pen's Curve Fit (0.5-10 px; Douglas-Peucker tolerance). Path Selection's Show
// Bounding Box rides along.
struct PenOptions {
    bool autoAddDelete = true;
    bool rubberBand = false;
    double curveFit = 2.0;
    bool showBoundingBox = false;
    bool pathAllLayers = false;
    bool constrainPathDragging = false;
    QColor pathLineColor{0x2c, 0x6f, 0xd6};
    double pathLineWidth = 1.1;
    int mode = 0;
    bool magnetic = false;
    int magneticWidth = 10;
    int magneticContrast = 20;
    int magneticFrequency = 60;
    bool magneticPressure = false;
    // The live mirror (#691), a Kooka extension: 0 Off, 1 Vertical,
    // 2 Horizontal; the axis at this fraction of the document's width or height.
    int mirrorAxis = 0;
    double mirrorPosition = 0.5;
    // The style preset applied to each new shape layer; empty for No Style.
    QByteArray stylePreset;
};

// The shape tools' options bar, shared by the six tools: Mode 0 Shape /
// 1 Path / 2 Pixels, the Rounded Rectangle's corner Radius in pixels (0-1000),
// the Polygon's Sides (3-100), the Line's Weight (1-1000 px) and arrowheads
// (Start / End, Width 10-1000 % and Length 10-5000 % of the weight, Concavity
// -50-50 %), and the Custom Shape's index (-1 with no preset). Fill (an invalid
// `fillColor` follows the foreground colour) and Stroke (colour, width px,
// Align 0 Inside / 1 Center / 2 Outside). The geometry gear: 0 Unconstrained /
// 1 Square, Circle, or Defined Proportions / 2 Fixed Size / 3 Proportional /
// 4 Defined Size for Custom Shapes, and From Center;
// the Polygon's star and smoothing. Align Edges. `activeWidth` /
// `activeHeight` mirror the active shape layer's size (0 without one); the
// W / H fields edit it, `linkSize` keeping its proportions.
struct ShapeOptions {
    int mode = 0;
    double radius = 10.0;
    int sides = 5;
    double weight = 1.0;
    bool arrowStart = false;
    bool arrowEnd = false;
    double arrowWidth = 500.0;
    double arrowLength = 1000.0;
    double arrowConcavity = 0.0;
    int custom = 0;
    QByteArray customPreset;
    bool fillEnabled = true;
    // 1 Solid, 2 Gradient, 3 Pattern.
    int fillKind = 1;
    QColor fillColor;
    QString fillGradient;
    QString fillPattern;
    bool strokeEnabled = false;
    // 1 Solid, 2 Gradient, 3 Pattern.
    int strokeKind = 1;
    QColor strokeColor = Qt::black;
    QString strokeGradient;
    QString strokePattern;
    double strokeWidth = 3.0;
    int strokeAlign = 1;
    // 0 Solid, 1 Dashed, 2 Dotted.
    int strokeLine = 0;
    // 0 New Shape, 1 Combine, 2 Subtract, 3 Intersect, 4 Exclude.
    int pathOperation = 0;
    int geometry = 0;
    double fixedWidth = 100.0;
    double fixedHeight = 100.0;
    double proportionWidth = 1.0;
    double proportionHeight = 1.0;
    bool fromCenter = false;
    bool snapToPixels = false;
    bool star = false;
    double indent = 50.0;
    bool smoothCorners = false;
    bool smoothIndents = false;
    bool alignEdges = true;
    // Fill Pixels mode: 0 Normal, 1 Dissolve, 2 Behind, 3 Clear, 4 Multiply.
    int paintMode = 0;
    int paintOpacity = 100;
    bool paintAntialias = true;
    double activeWidth = 0.0;
    double activeHeight = 0.0;
    bool linkSize = false;
    // The live mirror (#691), as on PenOptions.
    int mirrorAxis = 0;
    double mirrorPosition = 0.5;
    // The style preset applied to each new shape layer; empty for No Style.
    QByteArray stylePreset;
};

// The Type tools' options bar, shared by all four (the tool is the
// orientation): the font family, its size in pixels, Anti-alias (None / Sharp /
// Crisp / Strong / Smooth, as the combo index), and the alignment 0 left / top,
// 1 right / bottom, 2 centre. The text colour is the foreground colour.
// The type sizes that can be entered, in pixels.
inline constexpr double kMinTypeSize = 1.0;
inline constexpr double kMaxTypeSize = 1296.0;

struct TypeOptions {
    QString family = QStringLiteral("Liberation Sans");
    double size = 24.0;
    int antialias = 1;
    int justification = 0;
    // The text colour: the foreground colour, or a reopened layer's colour.
    QColor color = Qt::black;
    // The selected text holds several values of a field, which then shows
    // blank; the value above is the first one's. Setting a field clears its
    // mark. Never saved.
    bool familyMixed = false;
    bool sizeMixed = false;
    bool colorMixed = false;
};

// One Clone Source panel slot: the Alt-clicked source point; the offset the
// first stroke measured (source minus destination) and the destination point
// it was measured at; and the source transform (W / H %, rotation in degrees
// counter-clockwise, flips).
struct CloneSource {
    bool hasSource = false;
    bool healingSourceValid = false;
    QPointer<PictureView> sourceView;
    quint64 sourceGeneration = 0;
    QPoint source;
    bool hasOffset = false;
    QPoint offset;
    QPoint anchor;
    double width = 100.0;
    double height = 100.0;
    double angle = 0.0;
    bool flipH = false;
    bool flipV = false;
    bool overlayShow = true;
    bool overlayAutoHide = true;
    bool overlayClipped = true;
    int overlayOpacity = 100;
    int overlayMode = 0;
    bool overlayInvert = false;

    PictureView* healingView() const;
};

// The Move tool options: Auto-Select on/off and 0 Group / 1 Layer, Show
// Transform Controls (on by default by owner decision; CS6 ships it off),
// Align To 0 Selection / 1 Canvas.
struct MoveOptions {
    bool autoSelectOn = false;
    int autoSelect = 0;
    bool showTransformControls = true;
    int alignTo = 0;
};

// The Spot Healing Brush Type (0 Proximity Match, 1 Create Texture,
// 2 Content-Aware) and Healing Brush Aligned (keep the sample offset across
// strokes).
struct HealingOptions {
    int spotType = 0;
    int spotMode = 0;
    bool spotSampleAll = false;
    bool spotUseLegacy = true;
    int mode = 0;
    int source = 0;
    int pattern = 0;
    QByteArray patternPreset;
    int sample = 0;
    bool ignoreAdjustments = false;
    bool aligned = true;
    bool useLegacy = true;
    int diffusion = 5;
    enum SizeInput { Off, PenPressure, StylusWheel, Dial };
    int sizeInput = Off;
};

// The Patch tool: Content-Aware rebuilds the selection in place and ignores
// the drag; Destination applies the selection where it is dragged;
// Transparent transfers texture only.
struct PatchOptions {
    bool contentAware = false;
    bool destination = false;
    bool transparent = false;
};

// The Content-Aware Move tool: Extend copies instead of moving; Adaptation is
// 0 Very Strict … 4 Very Loose (2 Medium, the default).
struct ContentAwareMoveOptions {
    bool extend = false;
    int adaptation = 2;
};

// The Red Eye tool: Pupil Size and Darken Amount, 0-100 % (CS6 defaults
// 50 / 50).
struct RedEyeOptions {
    int pupil = 50;
    int darken = 50;
};

// The Hand tool: Scroll All Windows pans every other visible document window
// with the dragged one.
struct HandOptions {
    bool scrollAll = false;
};

// The Zoom tool: Resize Windows To Fit resizes a floating window to the
// zoomed image; Zoom All Windows zooms every other window by the same factor.
struct ZoomOptions {
    bool scrubby = true;
    bool resizeToFit = false;
    bool zoomAll = false;
};

// The clamping every `ToolOption<T>::set` applies. The generic template is the
// identity; the overloads below are the families whose fields have ranges.
template <typename T> T clampOptions(T value) { return value; }

inline BackgroundEraseOptions clampOptions(BackgroundEraseOptions options)
{
    if (options.sampling < 0 || options.sampling > 2) {
        options.sampling = BackgroundEraseOptions{}.sampling;
    }
    options.sizeControl = std::clamp(options.sizeControl, 0, 2);
    options.toleranceControl = std::clamp(options.toleranceControl, 0, 2);
    return options;
}

inline PenOptions clampOptions(PenOptions options)
{
    options.curveFit = std::clamp(options.curveFit, 0.5, 10.0);
    options.pathLineWidth = std::clamp(options.pathLineWidth, 0.5, 3.0);
    if (!options.pathLineColor.isValid()) {
        options.pathLineColor = PenOptions{}.pathLineColor;
    }
    options.magneticWidth = std::clamp(options.magneticWidth, 1, 256);
    options.magneticContrast = std::clamp(options.magneticContrast, 1, 100);
    options.magneticFrequency = std::clamp(options.magneticFrequency, 0, 100);
    options.mode = std::clamp(options.mode, 0, 2);
    options.mirrorAxis = std::clamp(options.mirrorAxis, 0, 2);
    options.mirrorPosition = std::clamp(options.mirrorPosition, 0.0, 1.0);
    return options;
}

inline TypeOptions clampOptions(TypeOptions options)
{
    // The size may be a transformed layer's, measured on the canvas, so this
    // only refuses nonsense; the size fields and new type hold what is entered
    // to `kMinTypeSize`..`kMaxTypeSize`.
    options.size = std::clamp(options.size, 0.01, 1e6);
    options.justification = std::clamp(options.justification, 0, 2);
    return options;
}

inline ShapeOptions clampOptions(ShapeOptions options)
{
    options.mode = std::clamp(options.mode, 0, 2);
    options.radius = std::clamp(options.radius, 0.0, 1000.0);
    options.sides = std::clamp(options.sides, 3, 100);
    options.weight = std::clamp(options.weight, 1.0, 1000.0);
    options.arrowWidth = std::clamp(options.arrowWidth, 10.0, 1000.0);
    options.arrowLength = std::clamp(options.arrowLength, 10.0, 5000.0);
    options.arrowConcavity = std::clamp(options.arrowConcavity, -50.0, 50.0);
    options.custom = std::max(options.custom, -1);
    options.strokeWidth = std::clamp(options.strokeWidth, 1.0, 250.0);
    options.strokeAlign = std::clamp(options.strokeAlign, 0, 2);
    options.fillKind = std::clamp(options.fillKind, 1, 3);
    options.strokeKind = std::clamp(options.strokeKind, 1, 3);
    options.strokeLine = std::clamp(options.strokeLine, 0, 2);
    options.pathOperation = std::clamp(options.pathOperation, 0, 4);
    options.mirrorAxis = std::clamp(options.mirrorAxis, 0, 2);
    options.mirrorPosition = std::clamp(options.mirrorPosition, 0.0, 1.0);
    options.geometry = std::clamp(options.geometry, 0, 4);
    options.fixedWidth = std::max(options.fixedWidth, 0.01);
    options.fixedHeight = std::max(options.fixedHeight, 0.01);
    options.proportionWidth = std::max(options.proportionWidth, 0.01);
    options.proportionHeight = std::max(options.proportionHeight, 0.01);
    options.paintMode = std::clamp(options.paintMode, 0, 4);
    options.paintOpacity = std::clamp(options.paintOpacity, 0, 100);
    options.indent = std::clamp(options.indent, 1.0, 99.0);
    return options;
}

inline EyedropperOptions clampOptions(EyedropperOptions options)
{
    const int size = std::clamp(options.sampleSize, 1, 101);
    options.sampleSize = size % 2 == 1 ? size : size + 1;
    options.scope = std::clamp(options.scope, 0, 4);
    return options;
}

inline RedEyeOptions clampOptions(RedEyeOptions options)
{
    options.pupil = std::clamp(options.pupil, 0, 100);
    options.darken = std::clamp(options.darken, 0, 100);
    return options;
}

inline HealingOptions clampOptions(HealingOptions options)
{
    options.spotType = std::clamp(options.spotType, 0, 2);
    options.spotMode = std::clamp(options.spotMode, 0, 7);
    options.mode = std::clamp(options.mode, 0, 7);
    options.source = std::clamp(options.source, 0, 1);
    options.pattern = std::max(options.pattern, -1);
    options.sample = std::clamp(options.sample, 0, 2);
    options.diffusion = std::clamp(options.diffusion, 1, 7);
    options.sizeInput = std::clamp(options.sizeInput, int(HealingOptions::Off), int(HealingOptions::Dial));
    return options;
}

inline ContentAwareMoveOptions clampOptions(ContentAwareMoveOptions options)
{
    options.adaptation = std::clamp(options.adaptation, 0, 4);
    return options;
}

inline MoveOptions clampOptions(MoveOptions options)
{
    options.autoSelect = options.autoSelect == 1 ? 1 : 0;
    options.alignTo = options.alignTo == 1 ? 1 : 0;
    return options;
}

// One family option value: `set` clamps, stores, and notifies. `update` stores
// without notifying (the restore and the control-server patch), and `defaults`
// / `reset` supply the value a missing group restores to.
template <typename T>
class ToolOption : public ToolOptions {
public:
    const T& get() const { return value_; }

    void set(const T& value)
    {
        value_ = clampOptions(value);
        if (changed) {
            changed();
        }
    }

    void update(const T& value) { value_ = value; }

    // The value a missing group or field restores to (startup).
    static T defaults() { return clampOptions(T{}); }
    void reset() { value_ = defaults(); }

    std::function<void()> changed;

private:
    T value_{};
};

// The named groups the options UI resolves through `optionsFor<T>`.
using PenGroup = ToolOption<PenOptions>;
using ShapeGroup = ToolOption<ShapeOptions>;
using TypeGroup = ToolOption<TypeOptions>;
using MoveGroup = ToolOption<MoveOptions>;
using HealingGroup = ToolOption<HealingOptions>;
using PatchGroup = ToolOption<PatchOptions>;
using ContentAwareMoveGroup = ToolOption<ContentAwareMoveOptions>;
using RedEyeGroup = ToolOption<RedEyeOptions>;
using NoteGroup = ToolOption<NoteOptions>;
using EyedropperGroup = ToolOption<EyedropperOptions>;
using GradientGroup = ToolOption<GradientOptions>;
using BucketGroup = ToolOption<BucketOptions>;
using StampGroup = ToolOption<StampOptions>;
using EraserGroup = ToolOption<EraserOptions>;
using BackgroundEraseGroup = ToolOption<BackgroundEraseOptions>;
using MagicEraseGroup = ToolOption<MagicEraseOptions>;
using ArtHistoryGroup = ToolOption<ArtHistoryOptions>;
using RetouchGroup = ToolOption<RetouchOptions>;
using ToneGroup = ToolOption<ToneOptions>;
using ColorReplaceGroup = ToolOption<ColorReplaceOptions>;
using MixerGroup = ToolOption<MixerOptions>;
using SliceGroup = ToolOption<SliceOptions>;
using HandGroup = ToolOption<HandOptions>;
using ZoomGroup = ToolOption<ZoomOptions>;

// The paint family's shared brush: tip shape, dynamics, and paint stroke. The
// size has its own notification (the hover ring and the size readouts); every
// other tip field shares `tipChanged`; Opacity, Flow, Mode, and Airbrush share
// `paintSettingsChanged` so the options bar and the Brush panel follow a preset
// or the `Shift+Alt+P` key.
// The selection tools' options: combine mode, marquee constraint, tolerance,
// wand settings, and the magnetic lasso's detection fields. Quick Selection
// owns a second instance so its New-to-Add switch stays local to that tool.
class SelectionOptions : public ToolOptions {
public:
    SelectionMode combineMode() const { return combineMode_; }
    void setCombineMode(SelectionMode mode)
    {
        if (combineMode_ == mode) {
            return;
        }
        combineMode_ = mode;
        if (combineModeChanged) {
            combineModeChanged(mode);
        }
    }

    MarqueeStyle marqueeStyle() const { return marqueeStyle_; }
    void setMarqueeStyle(MarqueeStyle style) { marqueeStyle_ = style; }

    double feather() const { return feather_; }
    void setFeather(double feather)
    {
        feather_ = feather > 0.0 ? std::min(feather, 250.0) : 0.0;
    }

    double fixedRatioWidth() const { return fixedRatioW_; }
    double fixedRatioHeight() const { return fixedRatioH_; }
    void setFixedRatio(double width, double height)
    {
        fixedRatioW_ = width > 0.0 ? width : 1.0;
        fixedRatioH_ = height > 0.0 ? height : 1.0;
    }

    int fixedSizeWidth() const { return fixedSizeW_; }
    int fixedSizeHeight() const { return fixedSizeH_; }
    void setFixedSize(int width, int height)
    {
        fixedSizeW_ = std::max(width, 1);
        fixedSizeH_ = std::max(height, 1);
    }

    int tolerance() const { return tolerance_; }
    void setTolerance(int tolerance) { tolerance_ = std::clamp(tolerance, 0, 255); }

    bool contiguous() const { return contiguous_; }
    void setContiguous(bool on) { contiguous_ = on; }

    bool antiAlias() const { return antiAlias_; }
    void setAntiAlias(bool on) { antiAlias_ = on; }
    bool sampleAllLayers() const { return sampleAllLayers_; }

    int magneticWidth() const { return magneticWidth_; }
    void setMagneticWidth(int width)
    {
        const int clamped = std::clamp(width, 1, 256);
        if (clamped != magneticWidth_) {
            magneticWidth_ = clamped;
            if (magneticWidthChanged) {
                magneticWidthChanged(clamped);
            }
        }
    }

    int magneticContrast() const { return magneticContrast_; }
    void setMagneticContrast(int contrast) { magneticContrast_ = std::clamp(contrast, 1, 100); }

    int magneticFrequency() const { return magneticFrequency_; }
    void setMagneticFrequency(int frequency)
    {
        magneticFrequency_ = std::clamp(frequency, 0, 100);
    }

    // Restore persisted values without notifying (startup). The callbacks stay
    // this object's; only the data members are replaced.
    void apply(const SelectionOptions& other)
    {
        combineMode_ = other.combineMode_;
        marqueeStyle_ = other.marqueeStyle_;
        feather_ = other.feather_ > 0.0 ? std::min(other.feather_, 250.0) : 0.0;
        fixedRatioW_ = other.fixedRatioW_ > 0.0 ? other.fixedRatioW_ : 1.0;
        fixedRatioH_ = other.fixedRatioH_ > 0.0 ? other.fixedRatioH_ : 1.0;
        fixedSizeW_ = std::max(other.fixedSizeW_, 1);
        fixedSizeH_ = std::max(other.fixedSizeH_, 1);
        tolerance_ = std::clamp(other.tolerance_, 0, 255);
        contiguous_ = other.contiguous_;
        antiAlias_ = other.antiAlias_;
        magneticWidth_ = std::clamp(other.magneticWidth_, 1, 256);
        magneticContrast_ = std::clamp(other.magneticContrast_, 1, 100);
        magneticFrequency_ = std::clamp(other.magneticFrequency_, 0, 100);
    }

    // A mode button or the Quick Selection New-to-Add switch changed the mode;
    // the Quick Selection options page re-checks its buttons.
    std::function<void(SelectionMode)> combineModeChanged;
    std::function<void(int)> magneticWidthChanged;

private:
    SelectionMode combineMode_ = SelectionMode::New;
    MarqueeStyle marqueeStyle_ = MarqueeStyle::Normal;
    double feather_ = 0.0;
    double fixedRatioW_ = 1.0;
    double fixedRatioH_ = 1.0;
    int fixedSizeW_ = 100;
    int fixedSizeH_ = 100;
    int tolerance_ = 32;
    bool contiguous_ = true;
    bool antiAlias_ = true;
    bool sampleAllLayers_ = true;
    int magneticWidth_ = 10;
    int magneticContrast_ = 10;
    int magneticFrequency_ = 57;
};

// The Crop tool's `W x H x Resolution` output target. `width`/`height` above
// zero arm the mode: the commit resamples the cropped canvas to that pixel size
// and writes `ppi` with its `perCm` unit.
struct CropResampleTarget {
    int width = 0;
    int height = 0;
    double ppi = 72.0;
    bool perCm = false;
};

// The Crop and Perspective Crop tools' options. `angle` has its own
// notification (the straighten preview) and `straightenMode` its own (the
// spirit-level arming); every other field shares `optionsChanged`.
// The Crop tool's Settings menu (everything but Classic mode, which keeps its
// own session key). Show Cropped Area and Auto Center Preview are Modern-mode
// features: they read as off while Classic mode is on, and leaving Classic
// turns both on. The grid menu's overlay show mode and orientation live here
// too, so they persist with the rest.
struct CropSettings {
    enum OverlayShow { AutoShow = 0, AlwaysShow = 1, NeverShow = 2 };
    bool showCroppedArea = true;
    bool autoCenterPreview = true;
    bool shieldEnabled = true;
    bool shieldCustomColor = false;  // false = Match Canvas
    QColor shieldColor{Qt::black};
    int shieldOpacity = 75;          // percent
    bool autoAdjustOpacity = true;
    int overlayShow = AutoShow;
    int overlayOrientation = 0;  // 0-3: bit 0 mirrors left-right, bit 1 top-bottom
};

class CropOptions : public ToolOptions {
public:
    double ratio() const { return ratio_; }
    void setRatio(double ratio)
    {
        ratio_ = ratio > 0.0 ? ratio : 0.0;
        if (optionsChanged) {
            optionsChanged();
        }
    }

    bool deletePixels() const { return deletePixels_; }
    void setDeletePixels(bool on)
    {
        deletePixels_ = on;
        if (optionsChanged) {
            optionsChanged();
        }
    }

    const CropResampleTarget& resampleTarget() const { return resampleTarget_; }
    bool resampleActive() const
    {
        return resampleTarget_.width > 0 && resampleTarget_.height > 0;
    }
    // The output-size mode's target; does not notify (the ratio setter does).
    void setResampleTarget(CropResampleTarget target)
    {
        resampleTarget_ = target;
    }
    void clearResampleTarget()
    {
        resampleTarget_ = CropResampleTarget{};
    }

    double angle() const { return angle_; }
    void setAngle(double degrees)
    {
        double a = degrees;
        while (a > 180.0) {
            a -= 360.0;
        }
        while (a < -180.0) {
            a += 360.0;
        }
        angle_ = a;
        if (angleChanged) {
            angleChanged();
        }
    }

    // The pivot the straighten preview rotates about (image space); computed
    // when the angle is set and held fixed afterwards.
    QPointF pivot() const { return pivot_; }
    void setPivot(const QPointF& pivot) { pivot_ = pivot; }

    bool classicMode() const { return classicMode_; }
    void setClassicMode(bool on)
    {
        if (classicMode_ == on) {
            return;
        }
        classicMode_ = on;
        if (!on) {
            settings_.showCroppedArea = true;
            settings_.autoCenterPreview = true;
        }
        if (optionsChanged) {
            optionsChanged();
        }
    }

    const CropSettings& settings() const { return settings_; }
    void setSettings(CropSettings settings)
    {
        settings_ = clamped(settings);
        if (optionsChanged) {
            optionsChanged();
        }
    }

    // Restore persisted settings without notifying (startup).
    void applySettings(CropSettings settings) { settings_ = clamped(settings); }

    // The guide overlays, in grid-menu order; the index is gridOverlay().
    static const QStringList& overlayNames()
    {
        static const QStringList names = {
            QStringLiteral("Rule of Thirds"), QStringLiteral("Grid"),
            QStringLiteral("Diagonal"),       QStringLiteral("Triangle"),
            QStringLiteral("Golden Ratio"),   QStringLiteral("Golden Spiral")};
        return names;
    }

    // The icon id of overlay `index` (same order as overlayNames()).
    static QString overlayIcon(int index)
    {
        static const QStringList ids = {
            QStringLiteral("crop.overlay.ruleOfThirds"), QStringLiteral("crop.overlay.grid"),
            QStringLiteral("crop.overlay.diagonal"),     QStringLiteral("crop.overlay.triangle"),
            QStringLiteral("crop.overlay.goldenRatio"),  QStringLiteral("crop.overlay.goldenSpiral")};
        return ids.value(index, ids.first());
    }

    // Triangle and Golden Spiral are the overlays Shift+O turns.
    static bool overlayHasOrientation(int index) { return index == 3 || index == 5; }

    int gridOverlay() const { return gridOverlay_; }
    void setGridOverlay(int index)
    {
        if (gridOverlay_ == index) {
            return;
        }
        gridOverlay_ = index;
        if (optionsChanged) {
            optionsChanged();
        }
    }

    // `O`: the next overlay, wrapping.
    void cycleOverlay() { setGridOverlay((gridOverlay_ + 1) % int(overlayNames().size())); }
    // `Shift+O`: the next orientation of a Triangle or Golden Spiral overlay.
    void cycleOverlayOrientation()
    {
        if (!overlayHasOrientation(gridOverlay_)) {
            return;
        }
        CropSettings next = settings_;
        next.overlayOrientation = (next.overlayOrientation + 1) % 4;
        setSettings(next);
    }

    bool straightenMode() const { return straightenMode_; }
    void setStraightenMode(bool on)
    {
        straightenMode_ = on;
        if (straightenChanged) {
            straightenChanged();
        }
    }

    // Restore persisted values without notifying (startup).
    void apply(bool classic, bool deletePixels, double ratio, int grid)
    {
        classicMode_ = classic;
        deletePixels_ = deletePixels;
        ratio_ = ratio > 0.0 ? ratio : 0.0;
        gridOverlay_ = grid;
    }

    std::function<void()> optionsChanged;
    std::function<void()> angleChanged;
    std::function<void()> straightenChanged;

private:
    static CropSettings clamped(CropSettings settings)
    {
        settings.shieldOpacity = std::clamp(settings.shieldOpacity, 0, 100);
        settings.overlayShow = std::clamp(settings.overlayShow, 0, 2);
        settings.overlayOrientation = std::clamp(settings.overlayOrientation, 0, 3);
        return settings;
    }

    double ratio_ = 0.0;
    bool deletePixels_ = true;
    CropResampleTarget resampleTarget_;
    double angle_ = 0.0;
    QPointF pivot_;
    bool classicMode_ = false;
    CropSettings settings_;
    int gridOverlay_ = 0;
    bool straightenMode_ = false;
};

// The Clone Source panel's five slots; each keeps its own source.
class CloneSourceOptions : public ToolOptions {
public:
    const CloneSource& active() const { return slots_[slot_]; }
    void setActive(const CloneSource& source)
    {
        slots_[slot_] = source;
        if (changed) {
            changed();
        }
    }

    int slot() const { return slot_; }
    void setSlot(int slot)
    {
        const int clamped = std::clamp(slot, 0, int(slots_.size()) - 1);
        if (clamped != slot_) {
            slot_ = clamped;
            if (changed) {
                changed();
            }
        }
    }

    void setSlotSource(int slot, const CloneSource& source)
    {
        slots_[std::clamp(slot, 0, int(slots_.size()) - 1)] = source;
        if (changed) {
            changed();
        }
    }

    void setSample(PictureView& view, const QPoint& point);
    void invalidateHealingSources(const PictureView& view);

    std::function<void()> changed;

private:
    std::array<CloneSource, 5> slots_{};
    int slot_ = 0;
};

} // namespace pictura

#include "paint_options.h"
