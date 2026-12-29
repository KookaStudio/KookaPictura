#pragma once

#include <QtCore/QElapsedTimer>
#include <QtCore/QHash>
#include <QtCore/QLineF>
#include <QtCore/QList>
#include <QtCore/QPair>
#include <QtCore/QPointF>
#include <QtCore/QRect>
#include <QtCore/QRectF>
#include <QtCore/QSize>
#include <QtCore/QSizeF>
#include <QtCore/QString>
#include <QtGui/QColor>
#include <QtGui/QImage>
#include <QtGui/QPainterPath>
#include <QtGui/QPolygonF>
#include <QtGui/QRegion>
#include <QtGui/QTransform>
#include <QtWidgets/QWidget>

#include "api/transform_api.h"
#include "canvas_frame_metrics.h"
#include "image_view_clone_overlay.h"
#include "puppet_warp_overlay.h"
#include "smart_guides.h"
#include "theme.h"
#include "warped_transform_preview.h"

#include <algorithm>
#include <array>
#include <functional>
#include <optional>
#include <utility>

class QPainter;
class QMouseEvent;
class QKeyEvent;
class QContextMenuEvent;
class QPaintEvent;
class QResizeEvent;
class QWheelEvent;
class QShowEvent;
class QHideEvent;
class QTimer;
namespace pictura {
enum class RulerUnit;
class PictureView;
}
namespace pictura::selection_api {
struct SelectionContour;
}
namespace pictura {

class QuickCompare;
class RenderingIndicator;
enum class FlickPanningMode;
struct SnapSettings; struct SnapTargets; struct SnapQuery;

// The central document canvas: paints a QImage under a pan/zoom transform over
// a plain canvas colour. GPU compositing is out of scope (CPU image for now).
class ImageView : public QWidget {
    Q_OBJECT
    friend class QuickCompare;
    friend SnapTargets collectSnapTargets(const SnapSettings&, const ImageView&, PictureView*, const SnapQuery&);

public:
    QuickCompare* quickCompare() const { return quickCompare_; }
    explicit ImageView(QWidget* parent = nullptr);
    void setAccessibleContext(std::function<QString()> context) { accessibleContext_ = std::move(context); }
    QString canvasDescription() const;
    void notifyAccessibleContext();
    void refreshAccessibility();

    // Replace the image and reset the view: fit-and-centre when the image is
    // larger than the viewport, otherwise 100% centred.
    void setImage(const QImage& image);

    // Replace the image but keep the current zoom and pan.
    void replaceImage(const QImage& image);

    // Present a document of `size` from the level provider alone, holding no
    // full-resolution image: as setImage (fit-and-centre) and replaceImage
    // (keep the view) respectively.
    void setDocument(const QSize& size);
    void replaceDocument(const QSize& size);

    // Overwrite the canvas at document-space (x, y) with a region-sized image
    // under CompositionMode_Source (no blending), then invalidate the zoom
    // present cache so the next paint rebuilds it. A null/empty region and a
    // null canvas are no-ops.
    void blitRegion(const QImage& region, int x, int y);

    // A document region refresh: patch the present crop over `docRect` where
    // possible and repaint. No pixels are passed; the level provider already
    // holds them.
    void damageRegion(const QRect& docRect);
    void setHdrExposure(int offset);
    int hdrExposure() const { return hdrExposure_; }
    // A zoomed-out filter dialog's preview: `picture`, a reduced render of the
    // document rect `area`, drawn over the document there until cleared. The
    // document itself is untouched.
    void setFilterPreview(const QImage& picture, const QRect& area, bool replaceComposite = false);
    void clearFilterPreview();
    bool hasFilterPreview() const { return !filterPreview_.isNull(); }
    bool filterPreviewShownForTest() const { return hasFilterPreview(); }
    const QImage& filterPreviewImageForTest() const { return filterPreview_; }
    void setPuppetWarpPreview(QList<QPair<QRect, QImage>> patches, QImage maskOverlay = {});
    void setPuppetWarpOverlay(PuppetWarpOverlay overlay);
    void clearPuppetWarpPresentation();
    QImage puppetWarpPreviewForTest() const;
    QRect puppetWarpPreviewAreaForTest() const;
    void appendHealingPreview(const QRect& rect, const QImage& image);
    void clearHealingPreview();
    QImage healingPreviewForTest(QPoint point) const;
    qsizetype puppetWarpPinCountForTest() const { return puppetWarpOverlay_.pins.size(); }

    // The rubylith overlay of a layer mask: `overlay`, a reduced image of the
    // document rect `area`, drawn over the document until cleared. Display
    // only; the document is untouched.
    void setMaskOverlay(const QImage& overlay, const QRect& area, bool alphaChannels = false);
    void clearMaskOverlay();
    QImage maskOverlayForTest() const { return maskOverlay_; }

    // A dialog's transient refinement preview (Refine Edge): the refined-mask
    // outline and the Show Edge band, drawn over the document. Display only.
    void setRefinePreview(const QImage& overlay, const QRect& area);
    void clearRefinePreview();
    QImage refinePreviewForTest() const { return refinePreview_; }
    bool hasRefinePreviewForTest() const { return !refinePreview_.isNull(); }

    // Supplies document crops from the view pyramid so the present path never
    // scales the full-resolution `image()`. `crop` returns a premultiplied crop
    // of `level` at the level-space rect `(x, y, w, h)`; `levelCount`/`levelSize`
    // describe the pyramid; `canvasRevision` is a non-consuming revision of the
    // displayed pixels, so the present cache keys on it without draining the
    // damage account `image()` owns. Any member may be empty.
    struct LevelProvider {
        std::function<QImage(int level, int x, int y, int w, int h)> crop;
        std::function<int()> levelCount;
        std::function<QSize(int level)> levelSize;
        std::function<quint64()> canvasRevision;
        std::function<bool()> isPainting;
        // The view-pyramid level an in-progress large-brush preview patched;
        // 0 when no preview is running (the zoom picks the level as usual).
        std::function<int()> previewLevel;
        // Report the level and document rect about to be presented, so a Rust
        // render session can composite a preview for exactly that frame.
        std::function<void(int level, const QRect& docRect)> reportView;
        std::function<CanvasFrameCrop(int level, const QRect& rect)> frameCrop = {};
        // Whether display tiles are still on their way (#1608): the canvas
        // shows its "Rendering…" badge while they are.
        std::function<bool()> tilesPending = {};
    };
    void setLevelProvider(LevelProvider provider);

    // Smooth sampling below 200 % zoom, nearest at and above it.
    static bool smoothSamplingForZoom(double zoom);
    // The coarsest level whose scale is still at least as fine as the screen.
    static int presentLevelForZoom(double zoom, int levelCount);

    // The document as one image: the one set by setImage/replaceImage, or, for
    // a document presented from the level provider, level 0 cropped whole. That
    // crop is the full resolution, so size-only callers use documentSize().
    QImage image() const;
    QSize documentSize() const { return docSize_; }
    QSizeF displayDocumentSize() const;
    void setPixelAspectRatio(double ratio);
    void setPixelAspectCorrection(bool on);
    bool pixelAspectCorrection() const { return correctPixelAspect_; }
    bool hasDocument() const { return !docSize_.isEmpty(); }

    // Zoom about a cursor position so the point under the cursor stays put.
    void zoomAt(const QPointF& cursor, int angleDelta);
    void panBy(const QPointF& delta);

    void zoomIn();
    void zoomOut();
    void fitOnScreen();
    void actualPixels();

    // Set an absolute zoom about a widget-space anchor (clamped to 0.01x..32x).
    void setZoom(double zoom, const QPointF& anchor);
    // View > Print Size: one image inch per physical inch of the current screen.
    void printSize(double ppi);

    // Set the widget-space offset directly, clamped by the reveal margin. The
    // workspace scrollbars use this; every other path goes through clampOffset.
    void setOffset(const QPointF& offset);

    double zoom() const { return zoom_; }
    double horizontalZoom() const { return zoom_ * pixelAspectScale(); }
    QPointF offset() const { return offset_; }

    // The document-space rectangle currently visible in the viewport (empty
    // when no image). Used by dialogs that preview the current canvas section.
    QRectF visibleDocumentRect() const;

    using CloneOverlay = pictura::CloneOverlay;
    void setCloneOverlay(const CloneOverlay& overlay);
    void clearCloneOverlay();

    // Brush-size ring drawn in image space under the pan/zoom transform. The
    // diameter is in image pixels, so a zoomed canvas scales the ring for free.
    // The Eraser's Block mode draws a square of the same size instead, so the
    // two share one outline.
    void setBrushOutline(double diameter, const QPointF& imagePos, bool hotspot = false);
    void setBlockOutline(double side, const QPointF& imagePos);
    void clearBrushOutline();
    bool hasBrushOutline() const { return brushOutlineActive_; }
    // Where the outline is drawn, in image space.
    QPointF brushOutlineImagePos() const { return brushOutlineImagePos_; }
    double brushOutlineDiameterForTest() const { return brushOutlineDiameter_; }
    bool brushOutlineIsSquareForTest() const { return brushOutlineSquare_; }
    // Screen-pixel ring diameter for the current zoom (device pixels at a
    // device pixel ratio of 1; what a render shows).
    double brushOutlineScreenDiameterForTest() const { return brushOutlineDeviceDiameter(); }

    // Eyedropper sampling ring drawn in image space like the brush outline; the
    // diameter is the Sample Size in image pixels.
    void setSamplingRing(double diameter, const QPointF& imagePos);
    void clearSamplingRing();
    bool hasSamplingRingForTest() const { return samplingRingActive_; }
    double samplingRingDiameterForTest() const { return samplingRingDiameter_; }

    void setCanvasColor(const QColor& color);
    QColor canvasColor() const { return canvasColor_; }

    // Transparency checkerboard behind the document (the "Light" grid):
    // two tones in 8-screen-pixel cells, anchored to the document origin.
    static int transparencyCellSize();
    static QColor transparencyColorA();
    static QColor transparencyColorB();

    // When disabled, mouse presses are forwarded as tool events instead of
    // starting a pan. Default true.
    void setPanEnabled(bool enabled);
    // Start a left-button pan from `widgetPos`, as a pan-enabled press does.
    void beginPan(const QPointF& widgetPos);
    bool panEnabled() const { return panEnabled_; }

    // View > Free Pan: when true (default) the canvas may pan off-centre even
    // when the document fits the viewport; when false an axis the document fits
    // is pinned to centre. Changing the value re-clamps the current offset.
    void setFreePan(bool enabled);
    bool freePan() const { return freePan_; }

    // View > Snap Canvas To Workspace: when true and the whole scaled document
    // fits the viewport, the canvas is pinned to the workspace centre, panning
    // is refused, and the workspace scrollbars hide. Changing the value
    // re-clamps the current offset. Default false.
    void setSnapToWorkspace(bool enabled);
    bool snapToWorkspace() const { return snapToWorkspace_; }
    // True while Snap is on and the whole scaled document fits the viewport, so
    // the canvas is locked to the centre and offers no pan affordance.
    bool workspaceSnapLocked() const;

    // Transient Space-key pan: while on, a left drag pans and the hand cursors
    // are used regardless of the active tool, and the tool's mouse-press is not
    // emitted. The owner restores the pan/cursor state on release.
    void setSpacePan(bool on);
    bool spacePanForTest() const { return spacePan_; }
    bool armBirdsEye();
    bool releaseBirdsEyeKey();
    void cancelHandNavigation();
    void setFlickPanning(FlickPanningMode mode, bool gpuAvailable);
    // Whether a pan drag is in progress (middle-button, Hand, or Space).
    bool isPanning() const { return panning_; }
    bool panHidesBrush() const;

    void setOverlayPolygon(const QPolygonF& polygon);
    void clearOverlay();

    // Committed-selection marching ants from the typed adapter contour (see
    // selection_api::contour); an empty contour clears.
    void setSelectionContour(const selection_api::SelectionContour& contour);
    // The Channels panel's visible colour channels (image_view_channels.cpp):
    // bit 0 red, 1 green, 2 blue; 0x7 shows all. One visible channel draws as
    // greyscale, as CS6 does by default; two draw in their own colours.
    void setChannelMask(int mask);
    int channelMask() const { return channelMask_; }
    void clearSelectionContour();
    // A move-selection drag shifts the committed ants by the drag delta rather
    // than retracing the translated mask; setting or clearing the contour
    // resets it.
    void setSelectionContourOffset(const QPointF& offset);
    void setSelectionEdgesVisible(bool on);
    bool selectionEdgesVisible() const { return selectionEdgesVisible_; }
    bool hasSelectionContourForTest() const { return !selectionContours_.isEmpty(); }
    int selectionContourLoopCountForTest() const { return selectionContours_.size(); }
    const QList<QPolygonF>& selectionContours() const { return selectionContours_; }
    QPointF selectionContourOffsetForTest() const { return selectionContourOffset_; }
    quint64 selectionContourRevisionForTest() const { return selectionContourRevision_; }
    int selectionContourSetCountForTest() const { return selectionContourSetCount_; }
    int antsTicksForTest() const { return antsTicks_; }
    QRect lastPaintRectForTest() const { return lastPaintRect_; }

    // Live selection preview while a tool drags. `closed` false draws open
    // polylines (the Polygonal Lasso band has no phantom closing edge).
    void setSelectionPreview(const QList<QPolygonF>& loops, bool closed = true, bool solid = false,
                             bool adaptive = false);
    void setTransformedSelectionPreview(const QList<QPolygonF>& loops);
    // Live selection shape: the rubber band, closed and clipped to the canvas.
    void setSelectionShapePreview(const QList<QPolygonF>& loops);
    // Lasso previews choose their outline colours from the displayed image.
    void setLassoPreview(const QList<QPolygonF>& loops, bool closed = true, bool solid = false);
    void setLassoShapePreview(const QList<QPolygonF>& loops);
    static QPair<QColor, QColor> lassoOutlineColorsFor(const QColor& background);
    void setSelectionResultPreview(const QList<QPolygonF>& loops, const QRect& band);
    const QPolygonF& selectionBandGuide() const { return selectionBandGuide_; }
    bool nonLeftReleaseWhileLeftHeld() const { return nonLeftReleaseWhileLeftHeld_; }
    void clearSelectionPreview();
    // A click-driven lasso's origin marker, cleared with the preview.
    void setSelectionPreviewOrigin(const QPointF& imagePos);
    bool hasSelectionPreviewOriginForTest() const { return previewOriginActive_; }
    bool hasSelectionPreviewForTest() const { return !previewContours_.isEmpty(); }
    bool selectionPreviewVisible() const;
    bool selectionPreviewOpenForTest() const
    {
        return !previewContours_.isEmpty() && !selectionPreviewClosed_;
    }
    bool selectionPreviewSolidForTest() const { return selectionPreviewSolid_; }
    bool selectionPreviewAdaptiveForTest() const { return selectionPreviewAdaptive_; }
    int selectionPreviewLoopCountForTest() const { return previewContours_.size(); }
    int selectionPreviewPointCountForTest() const
    {
        return previewContours_.isEmpty() ? 0 : previewContours_.first().size();
    }
    const QList<QPolygonF>& selectionPreviewContours() const { return previewContours_; }

    // Move-tool live preview: a cached base plus the moved layer at a live
    // image-space offset; `above` restores the layers over the moving group.
    void beginMovePreview(const QImage& base, const QImage& layer, const QPointF& layerPos,
                          double opacity, std::optional<QPoint> basePos = std::nullopt,
                          int scale = 1, const QImage& above = QImage(),
                          std::optional<QPoint> abovePos = std::nullopt, int aboveScale = 1,
                          bool movesLayer = false, bool sourceComposition = false);
    // Replace the moving image mid-drag (a view preview that followed the drag).
    void setMovePreviewLayer(const QImage& layer, const QPointF& layerPos);
    void setMovePreviewDelta(const QPointF& delta);
    void endMovePreview();
    bool movePreviewActive() const { return movePreviewActive_; }

    // Free Transform preview: same cached base/layer as the Move preview, but the
    // layer is drawn under a live similarity transform (scale/rotate/translate
    // about the layer centre) and the quad with its eight handles is overlaid.
    // In both previews, a `basePos` makes `base` a patch at that document position,
    // drawn over the live canvas in place of a whole-document base. `scale` is
    // document pixels per pixel of `base` and `layer` (a reduced preview).
    void beginTransformPreview(const QImage& base, const QImage& layer, const QPointF& layerPos,
                               double opacity, std::optional<QPoint> basePos = std::nullopt,
                               int scale = 1, const QImage& above = QImage(),
                               std::optional<QPoint> abovePos = std::nullopt, int aboveScale = 1);
    // Begin a transform overlay with no moving image: the box, handles, pivot,
    // and a caller-fed selection preview (Transform Selection).
    void beginTransformOverlay();
    void setTransformPreview(double scaleX, double scaleY, double angleRadians, double dx,
                             double dy);
    // Projective layer preview: nine `QTransform(m11..m33)` coefficients
    // mapping source document space onto the target quad; an empty source
    // rectangle samples the whole preview layer.
    void setTransformPreviewProjective(const std::array<double, 9>& coefficients,
                                       const QRectF& sourceRect);
    void setTransformQuad(const QPolygonF& corners);
    // The Free Transform reference point (image space) and its marker
    // visibility; drawn as a target glyph with the transform overlay.
    void setTransformPivot(const QPointF& pivot, bool visible);
    // Replace the previewed layer image and its document-space origin (a warped
    // preview recomputes the whole layer, so its rect may move).
    void updateTransformPreviewLayer(const QImage& layer, const QPointF& layerPos);
    // Warp mode's grid and control points (document space), drawn instead of
    // the box; an empty overlay brings the box back.
    void setTransformWarp(const transform_api::WarpOverlay& overlay);
    const transform_api::WarpOverlay& transformWarpForTest() const { return transformWarp_; }
    QImage transformPreviewLayerForTest() const { return moveLayer_; }
    QPointF transformPivotForTest() const { return transformPivot_; }
    bool transformPivotVisibleForTest() const { return transformPivotVisible_; }
    // The document-space map the moving layer is drawn under.
    QTransform transformLayerMapForTest() const { return transformLayerMap(); }
    void setTransformShapeLayer(const QString& path) { transformShapeLayer_ = path; }
    // Drop the transform overlay/handles but keep the transformed image until
    // `endMovePreview`, so a deferred commit can land behind it.
    void endTransformOverlay();
    void clearTransformPreview();
    bool transformPreviewActive() const { return transformActive_; }

    // The document-space matrix the live preview applies to the cached layer
    // (`c + R·S·(u − c) + d`). paintEvent draws through the same matrix, so a
    // gesture's preview mapping can be checked against the committed mapping
    // without rendering.
    QTransform transformPreviewMatrix() const;

    // Crop box (image space): shades outside it and draws rule-of-thirds
    // guides, its frame, and eight handles.
    void setCropBox(const QRectF& box);
    void clearCropBox();
    // A preview crop box (the box the tool starts with): its frame and handles
    // but no guides. Stays set until the next setCropPreview.
    void setCropPreview(bool preview);
    bool cropPreviewForTest() const { return cropPreview_; }
    // While the box is being rotated a dense grid replaces the guide overlay.
    void setCropRotating(bool rotating);
    bool cropRotatingForTest() const { return cropRotating_; }
    double cropStraightenForTest() const { return cropStraighten_; }
    // The active crop guide overlay: 0 Rule of Thirds, 1 Grid, 2 Diagonal,
    // 3 Triangle, 4 Golden Ratio, 5 Golden Spiral; -1 hides it (the show
    // mode). `orientation` mirrors it: bit 0 left-right, bit 1 top-bottom.
    // Drawn only on an active box.
    void setCropOverlay(int overlay, int orientation = 0);
    int cropOverlayOrientationForTest() const { return cropOverlayOrientation_; }
    // How the area outside the box is drawn. `color` is the shield tint (an
    // invalid colour matches the canvas); `showOutside` off hides the outside
    // area entirely; `dragging` thins the shield under Auto Adjust Opacity.
    struct CropShield {
        bool enabled = true;
        bool showOutside = true;
        QColor color;
        int opacity = 75;
        bool autoAdjust = true;
        bool dragging = false;
    };
    void setCropShield(const CropShield& shield);
    // Classic mode: the straighten angle turns the box over the fixed image
    // instead of turning the content behind a fixed box.
    void setCropBoxRotates(bool rotates);
    // The alpha (0-255) the shield paints with; test hook for the dim level.
    int cropShieldAlpha() const;
    // Pan so the image-space `area` is centred in the viewport.
    void centerOnImageRect(const QRectF& area);
    int cropOverlayForTest() const { return cropOverlay_; }
    // The Modern crop content offset (image space): the composite is drawn
    // shifted by this while the crop box overlay stays fixed, so an inside drag
    // pans the content under the box. Commit maps the box by `box - offset`.
    void setCropContentOffset(const QPointF& offset);
    QPointF cropContentOffset() const { return cropContentOffset_; }
    // The crop straighten angle: the content is previewed rotated about `pivot`
    // (image space, fixed for the session so moving the box does not move the
    // content) while the box stays axis-aligned. The canvas grows to the rotated
    // content's bounding box.
    void setCropStraighten(double degrees, const QPointF& pivot);
    void setCropPivot(bool visible);
    // The straighten line tool's live horizon line (image space); drawn until
    // the gesture ends.
    void setCropStraightenLine(const QLineF& line);
    void clearCropStraightenLine();
    // The axis-aligned canvas rect (image space) the preview shows: the image
    // rect when straight, else the bounding box of the rotated canvas.
    QRectF cropCanvasImageRect() const;
    bool hasCropBoxForTest() const { return !cropBox_.isNull(); }
    // The crop box's four corners in widget space, as the overlay draws them
    // (independent of the content-rotation preview).
    QPolygonF cropBoxWidgetForTest() const;

    // Perspective Crop quad (TL, TR, BR, BL, image space): shades outside it and
    // draws its edges, a perspective-following 3x3 grid, and corner handles.
    void setPerspectiveCropQuad(const QPolygonF& quad, double gridSpacing);
    void clearPerspectiveCropQuad();
    bool hasPerspectiveCropQuadForTest() const { return perspectiveQuad_.size() == 4; }
    QPolygonF perspectiveCropQuadForTest() const { return perspectiveQuad_; }

    // Slice overlay (image space): user slices solid blue with a numbered
    // badge, auto slices dotted grey, the selected slice with orange handles,
    // plus the slice being dragged out.
    struct SliceOverlay {
        QRectF rect;
        int number = 0;
        bool user = false;
        bool selected = false, noImage = false;
    };
    void setSliceOverlay(const QList<SliceOverlay>& slices, const QRectF& dragging = QRectF());
    void setDocumentSliceOverlay(const PictureView& view, int selected = -1,
                                 const QRectF& dragging = {}, const QRectF& preview = {});
    void clearSliceOverlay();
    int sliceOverlayCountForTest() const { return int(sliceOverlay_.size()); }
    bool sliceDragVisibleForTest() const { return !sliceDrag_.isEmpty(); }
    bool sliceOverlayHasSelectionForTest() const
    {
        return std::any_of(sliceOverlay_.cbegin(), sliceOverlay_.cend(),
                           [](const SliceOverlay& s) { return s.selected; });
    }

    // Annotation overlay (image space): numbered color-sampler crosshairs,
    // note glyphs (the `currentNote` index outlined), and numbered Count marks,
    // shown with any tool, plus the Ruler's measuring line while that tool is
    // active.
    void setAnnotationOverlay(const QList<QPointF>& samplers, const QList<QPointF>& notes,
                              int currentNote);
    // One Count group's visible mark: its position, 1-based number, and the
    // group's colour/marker/label sizes.
    struct CountOverlayMark {
        QPointF pos;
        int number = 1;
        QColor color;
        int markerSize = 2;
        int labelSize = 12;
    };
    void setCountOverlay(const QList<CountOverlayMark>& marks);
    void setRulerLine(const QLineF& line);
    void clearRulerLine();
    void setRulerProtractor(const QLineF& line);
    int samplerOverlayCountForTest() const { return int(samplerOverlay_.size()); }
    int noteOverlayCountForTest() const { return int(noteOverlay_.size()); }
    int countOverlayCountForTest() const { return int(countOverlay_.size()); }
    bool hasRulerLineForTest() const { return rulerShown_; }

    // Guides (image_view_guides.cpp): full-length one-pixel lines across the
    // view at document columns (vertical) or rows (horizontal), drawn in the
    // guide colour, solid or dashed, plus the guide a ruler drag is placing.
    struct GuideLine {
        bool vertical = false;
        double position = 0.0;
        bool operator==(const GuideLine& other) const
        {
            return vertical == other.vertical && position == other.position;
        }
    };
    void setGuides(const QList<GuideLine>& guides);
    void setGuidesVisible(bool on);
    bool guidesVisible() const { return guidesVisible_; }
    void setGuideAppearance(const QColor& color, bool dashed);
    QColor guideColor() const { return guideColor_; }
    bool guidesDashed() const { return guidesDashed_; }
    void setGuidePreview(const GuideLine& guide);
    void clearGuidePreview();
    const QList<GuideLine>& guides() const { return guides_; }
    bool hasGuidePreviewForTest() const { return guidePreviewActive_; }
    // Smart alignment guides (image_view_smart_guides.cpp): magenta lines and
    // gap labels shown while a Move or Type drag aligns content; empty clears.
    void setSmartGuides(const QList<SmartGuideLine>& lines, const QList<SmartGuideGap>& gaps);
    void clearSmartGuides();
    // Whether a drag snaps to smart guides and draws them (default on).
    void setSmartGuidesEnabled(bool on);
    bool smartGuidesEnabled() const { return smartGuidesEnabled_; }
    bool hasSmartGuidesForTest() const { return !smartGuideLines_.isEmpty(); }
    QList<SmartGuideLine> smartGuidesForTest() const { return smartGuideLines_; }
    // The first gap label in the rulers' unit, or empty when there is none.
    QString smartGuideGapForTest() const;

    // The editing overlay in image space, with passive outlines of other
    // selected shapes, anchor and handle markers, and the gesture preview.
    struct PathOverlay {
        QString shapeLayer;
        QPainterPath curve;
        QPainterPath passiveCurve;
        QList<QPointF> anchors;
        int activeAnchor = -1;
        bool anchorsSolid = false;
        QList<int> selectedAnchors;
        QList<QLineF> handles;
        QPainterPath preview;
        QRectF bounds;
        QColor lineColor{0x2c, 0x6f, 0xd6};
        double lineWidth = 1.1;
        // The live path mirror's axis (#691); null when Mirror is Off.
        QLineF mirrorAxis;
    };
    void setPathOverlay(const PathOverlay& overlay);
    void clearPathOverlay();
    void setPathOverlayVisible(bool editing, bool passive);
    bool pathOverlayVisibleForTest() const { return pathOverlayVisible_; }
    // The persistent View > Show > Target Path curve, drawn with any tool; the
    // tool overlay above keeps its anchors and handles.
    void setTargetPathOverlay(const PathOverlay& overlay);
    void setTargetPathVisible(bool on);
    // Whether the target path is the active layer's own outline, so a Move
    // preview carries it with the layer.
    void setTargetPathFollowsMove(bool on);
    bool targetPathVisibleForTest() const { return targetPathVisible_; }
    const PathOverlay& targetPathOverlayForTest() const { return targetPathOverlay_; }
    QPainterPath targetPathCurveForTest() const { return targetPathCurve(); }
    // View > Show > Layer Edges: the active layer's content box.
    void setLayerEdges(const QRectF& rect);
    void setLayerEdgesVisible(bool on);
    QRectF layerEdgesForTest() const { return layerEdgesRect(); }
    bool layerEdgesVisibleForTest() const { return layerEdgesVisible_; }
    // View > Show > Grid and Pixel Grid.
    void setGrid(bool visible, const QColor& color, int style, double everyX, double everyY,
                 int subdivisions);
    bool gridVisibleForTest() const { return gridVisible_; }
    int gridStyleForTest() const { return gridStyle_; }
    QColor gridColorForTest() const { return gridColor_; }
    double gridEveryXForTest() const { return gridEveryX_; }
    double gridEveryYForTest() const { return gridEveryY_; }
    int gridSubdivisionsForTest() const { return gridSubdivisions_; }
    void setPixelGridVisible(bool on);
    bool pixelGridVisibleForTest() const { return pixelGridVisible_; }
    bool pixelGridShownForTest() const { return pixelGridVisible_ && zoom_ > 5.0; }
    // Show gates for the annotation and slice overlays.
    void setNotesVisible(bool on);
    bool notesVisibleForTest() const { return notesVisible_; }
    void setCountVisible(bool on);
    bool countVisibleForTest() const { return countVisible_; }
    void setSamplersVisible(bool on);
    bool samplersVisibleForTest() const { return samplersVisible_; }
    void setSlicesVisible(bool on);
    bool slicesVisibleForTest() const { return slicesVisible_; }
    int pathOverlayAnchorCountForTest() const { return int(pathOverlay_.anchors.size()); }
    bool pathOverlayHasPreviewForTest() const { return !pathOverlay_.preview.isEmpty(); }
    QPainterPath pathOverlayPreviewForTest() const { return pathOverlay_.preview; }
    QLineF pathOverlayMirrorAxisForTest() const { return pathOverlay_.mirrorAxis; }
    bool pathOverlayAnchorsSolidForTest() const { return pathOverlay_.anchorsSolid; }
    int pathOverlaySelectedAnchorCountForTest() const
    {
        return pathOverlay_.anchorsSolid ? int(pathOverlay_.anchors.size())
                                        : int(pathOverlay_.selectedAnchors.size());
    }
    QList<QPointF> pathOverlaySelectedAnchorPositionsForTest() const;
    QColor pathOverlayColorForTest() const { return pathOverlay_.lineColor; }
    double pathOverlayWidthForTest() const { return pathOverlay_.lineWidth; }
    int pathOverlayActiveAnchorForTest() const { return pathOverlay_.activeAnchor; }
    QRectF pathOverlayBoundsForTest() const { return pathOverlay_.bounds; }
    QRectF pathOverlayCurveBoundsForTest() const;
    QList<QPointF> pathOverlayAnchorsForTest() const;
    QList<QLineF> pathOverlayHandlesForTest() const;
    QRectF visiblePassivePathBoundsForTest() const;

    // The Type tools' live text (image space) while typing: `image` (the
    // engine's own render, so the preview is the commit) at `topLeft`, and the
    // caret. The Type Mask tools pass `mask`: the `canvas` is tinted red and
    // `image` is the tint over the type's rect, the letters cut out of it.
    // `selection` holds one quad per selected character.
    // A Type session's overlay. `placement` is point type's origin (the
    // square on the baseline), `baselines` the guide under each typed line, and
    // `box` paragraph type's box (empty for point type) with `overflow` the
    // `+` on its bottom-right handle. Every set shows the caret and restarts
    // its blink.
    struct TypeOverlay {
        bool active = false;
        bool mask = false;
        QSize canvas;
        QImage image;
        QPoint topLeft;
        QLineF caret;
        QList<QPolygonF> selection;
        bool hasPlacement = false;
        QPointF placement;
        QList<QLineF> baselines;
        QPolygonF box;
        bool overflow = false;
        // 1 on-path, 2 area: the box is the path outline, with no handles.
        int pathKind = 0;
        bool hasOverflowPoint = false;
        QPointF overflowPoint;
        // Over a dark image the caret, guides, and placement point draw white,
        // as CS6's do, else black.
        bool lightInk = false;
        // The box's reference point (rotation pivot), when a box is shown.
        bool hasPivot = false;
        QPointF pivot;
    };
    // Half of the caret's 1.5 s blink cycle.
    static constexpr int kTypeCaretBlinkMs = 750;
    void setTypeOverlay(const TypeOverlay& overlay);
    void clearTypeOverlay();
    bool typeOverlayActiveForTest() const { return typeOverlay_.active; }
    bool typeOverlayHasTextForTest() const { return !typeOverlay_.image.isNull(); }
    QImage typeOverlayImageForTest() const { return typeOverlay_.image; }
    int typeOverlaySelectionForTest() const { return int(typeOverlay_.selection.size()); }
    QLineF typeOverlayCaretForTest() const { return typeOverlay_.caret; }
    bool typeCaretShownForTest() const { return typeCaretShown_; }
    int typeCaretBlinkIntervalForTest() const;
    bool typeOverlayHasPlacementForTest() const { return typeOverlay_.hasPlacement; }
    QPointF typeOverlayPlacementForTest() const { return typeOverlay_.placement; }
    QList<QLineF> typeOverlayBaselinesForTest() const { return typeOverlay_.baselines; }
    QPolygonF typeOverlayBoxForTest() const { return typeOverlay_.box; }
    bool typeOverlayOverflowForTest() const { return typeOverlay_.overflow; }
    QPointF typeOverlayOverflowPointForTest() const { return typeOverlay_.overflowPoint; }
    bool typeOverlayHasOverflowPointForTest() const { return typeOverlay_.hasOverflowPoint; }
    int typeOverlayPathKindForTest() const { return typeOverlay_.pathKind; }
    bool typeOverlayLightInkForTest() const { return typeOverlay_.lightInk; }
    QPointF typeOverlayPivotForTest() const { return typeOverlay_.pivot; }

    // Live marquee size readout ("W x H"), painted as a tooltip offset from the
    // mapped cursor. Empty text or clearDragSizeHint() hides it.
    void setDragSizeHint(const QString& text, const QPointF& imagePos);
    void clearDragSizeHint();

    // The unit and resolution drag readouts measure in (the rulers').
    void setMeasureUnit(RulerUnit unit, bool traditionalPoints);
    QPointF rulerOrigin() const { return rulerOrigin_; }
    int rulerUnit() const { return measureUnit_; }
    void setRulerOrigin(const QPointF& point);
    QString rulerLength(double pixels, bool horizontal) const;
    void setPpiProvider(std::function<double()> ppi);
    // The Move tool's readout for a move of `delta` document pixels:
    // "ΔX: 0.500 in" over "ΔY: 0.250 in".
    QString offsetReadout(const QPointF& delta) const;
    // Two labelled lengths in document pixels, one per line, in the rulers'
    // unit ("W: 1.091 in" over "H: 0.988 in"); Percent measures the first
    // against the document width, the second against its height.
    QString measureReadout(const QString& first, double firstPx, const QString& second,
                           double secondPx) const;
    // The moving layer's content box (document pixels, at drag start), drawn
    // as marching ants that follow the move preview; empty clears it.
    void setMoveOutline(const QRectF& bounds);
    // The white frame round a canvas a cross-document drag can drop on (CS6).
    void setDropZone(bool shown);
    bool dropZoneShown() const { return dropZone_; }
    QRectF moveOutlineForTest() const { return moveOutline_.translated(moveDelta_); }
    // The rectangle the marching-ants timer repaints.
    QRect antsUpdateRectForTest() const { return antsUpdateRect(); }
    // The Move tool's idle `Show Transform Controls` box (no session): drawn
    // like Free Transform's box; empty hides it.
    void setControlsBox(const QPolygonF& box);
    QPolygonF controlsBoxForTest() const { return controlsBox_; }
    bool hasDragSizeHintForTest() const { return dragSizeActive_ && !dragSizeText_.isEmpty(); }
    QString dragSizeHintForTest() const { return dragSizeText_; }

    // Test hooks for the internal level-crop present cache.
    bool presentCacheRebuiltOnLastPaint() const { return presentCacheRebuiltLastPaint_; }
    int presentCacheRebuildCount() const { return presentCache_.rebuilds; }
    bool holdsImageForTest() const { return !image_.isNull(); }
    QSize presentCacheImageSize() const { return presentedImageSize_; }
    qint64 presentCacheImageKey() const { return presentedImageKey_; }
    int presentLevelForTest() const { return presentLevel(); }
    RenderingIndicator* renderingIndicatorForTest() const { return rendering_; }
    bool presentCacheValidForTest() const { return presentCache_.valid; }
    QImage presentCacheCropForTest() const { return presentCache_.crop.copy(); }
    void setPresentCacheEnabledForTest(bool enabled);
    void setFrameClockForTest(std::function<qint64()> clock) { frameClockForTest_ = std::move(clock); }
    void seedFrameGpuSampleForTest(const QRect& rect, quint64 ns);
    void setPresentLevelCropForTest(bool enabled);

    // Map a widget-space point to document/image coordinates.
    QPointF widgetToImage(const QPointF& widgetPos) const;
    QPointF imageToWidget(const QPointF& imagePos) const;
    // The document's widget-space rect: the crop canvas when a crop box is
    // active, turned by Rotate View. Overlays that stop at the image use it.
    QRectF documentWidgetRect() const;

    // Rotate View: the canvas turns about the widget centre, the document
    // untouched. Zoom and offset are kept in the unrotated "view" frame, so
    // the whole paint is rotated once and only input mapping needs undoing.
    double rotation() const { return rotation_; }
    // Degrees clockwise, normalised to (-180, 180].
    void setRotation(double degrees);
    // The widget-from-view transform (identity at 0°).
    QTransform viewRotation() const;
    QTransform imageToUnrotated() const;
    double pixelAspectScale() const;
    void applyPixelAspectChange(double oldScale);
    // The widget rect in the view frame (its bounding box when rotated).
    QRectF viewRect() const;
    // The compass the Rotate View tool shows while dragging.
    void setCompassVisible(bool visible);
    bool compassVisibleForTest() const { return compassVisible_; }

signals:
    void zoomChanged(double zoom);
    void rulerOriginChanged();
    // The pan or zoom changed by any path (pan, zoom, fit, 100%, resize, the
    // Navigator proxy). The workspace scrollbars project this into their ranges.
    void viewChanged();
    void filterPreviewChanged();
    // A Hand drag (the Hand tool or the Space form) panned the canvas by
    // `delta`, with `mods` held; the frame fans it out for Scroll All Windows.
    void handPanned(const QPointF& delta, Qt::KeyboardModifiers mods);
    void panFeedbackChanged(std::optional<QPointF> widgetPos = std::nullopt);
    void mousePressed(const QPointF& imagePos, int button, int modifiers);
    void pointerGestureFocusLost();
    void mouseDoubleClicked(const QPointF& imagePos, int modifiers, bool* handled);
    void mouseMoved(const QPointF& imagePos);
    void mouseReleased(const QPointF& imagePos);
    // The pointer left the canvas; a hover-only affordance (the Refine Edge
    // brush ring) drops its state here.
    void mouseLeft();
    // A tablet event's pressure (0..1), before Qt's synthesized mouse event
    // drives the stroke. A mouse press reports 1.0.
    void pointerPressure(double pressure);
    void pointerTabletSizeInputsAvailable(bool pressure, bool wheel);
    // A tablet event's tilt (degrees) and rotation (degrees); a mouse reports
    // zero.
    void pointerPose(double tiltX, double tiltY, double rotation, double wheel);
    void pointerEraserWheel(double wheel);
    // A modifier key (Alt/Shift/Ctrl/Meta) was pressed or released, so a tool
    // observes the edge even without pointer movement.
    void modifierKeyChanged(int modifiers);
    void pointerModifiersChanged(int modifiers);
    // A right-click on the canvas; the frame shows the active tool's context
    // menu at the global position (the Zoom tool's preset menu).
    void contextMenuRequested(const QPoint& globalPos);
    // Free Transform Enter/Return (commit) and Escape (cancel).
    void transformCommitRequested();
    void transformCancelRequested();

protected:
    bool event(QEvent* event) override;
    void paintEvent(QPaintEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseDoubleClickEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void tabletEvent(QTabletEvent* event) override;
    void contextMenuEvent(QContextMenuEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void keyReleaseEvent(QKeyEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void showEvent(QShowEvent* event) override;
    void hideEvent(QHideEvent* event) override;
    void leaveEvent(QEvent* event) override;

private:
    int hdrExposure_ = 0;
    friend class FramePaintTiming;
    RenderingIndicator* rendering_ = nullptr;
    QuickCompare* quickCompare_ = nullptr;
    friend class FrameViewportTiming;

    struct FrameTimingState {
        quint64 id = 0;
        quint64 generation = 0;
        std::optional<qint64> lastPaint;
        int inputDepth = 0;
        qint64 inputStart = 0;
        quint64 inputNs = 0;
        quint32 inputCount = 0;
        bool inputChanged = false;
    };
    quint64 prepareFrameTiming();
    qint64 frameNow() const;
    std::optional<FrameTimingState> frameTiming_;
    std::function<qint64()> frameClockForTest_;

    // The one brush outline: a circle for the brush tools, a square for the
    // Eraser's Block mode.
    void setBrushOutlineShape(double diameter, const QPointF& imagePos, bool square, bool hotspot);
    // The screen-pixel diameter the ring is drawn at: the scaled diameter
    // rounded to whole pixels, clamped so a sub-pixel brush keeps a cursor.
    double brushOutlineDeviceDiameter() const;
    void paintBrushOutline(QPainter& painter);
    void paintCropGroupOverlays(QPainter& painter);
    // The Free Transform reference point marker (image_view_overlays.cpp).
    void paintTransformPivot(QPainter& painter);
    void paintWarpOverlay(QPainter& painter);
    // Rewarp the projective preview when its inputs, the visible region, or the
    // view scale changed since the last warp.
    void refreshTransformWarp();
    void paintTransformLayer(QPainter& painter);
    void paintTransformAbove(QPainter& painter);
    // The Free Transform box, handles, rotate knob, and reference point,
    // unclipped by the document rect (image_view_overlays.cpp).
    void paintTransformOverlay(QPainter& painter);
    void paintAnnotations(QPainter& painter);
    void paintGuides(QPainter& painter);
    void paintSmartGuides(QPainter& painter);
    void paintTargetPathOverlay(QPainter& painter);
    QPainterPath targetPathCurve() const;
    QTransform transformLayerMap() const;
    QTransform pathOverlayPreviewMap(const PathOverlay& overlay) const;
    QString transformShapeLayer_;
    void paintLayerEdges(QPainter& painter);
    QRectF layerEdgesRect() const;
    void paintGrid(QPainter& painter);
    void paintPixelGrid(QPainter& painter);
    QString formatGuideDistance(double documentPixels) const;
    QList<SmartGuideLine> smartGuideLines_;
    QList<SmartGuideGap> smartGuideGaps_;
    bool smartGuidesEnabled_ = true;
    QList<GuideLine> guides_;
    bool guidesVisible_ = true;
    QColor guideColor_{0x4a, 0xff, 0xff};
    bool guidesDashed_ = false;
    GuideLine guidePreview_;
    bool guidePreviewActive_ = false;
    void paintPathOverlay(QPainter& painter);
    void paintTypeOverlay(QPainter& painter);
    void paintMoveOutline(QPainter& painter);
    void paintDropZone(QPainter& painter);
    bool dropZone_ = false;
    void paintSelectionPreview(QPainter& painter);
    QColor displayedOutlineColorAt(const QPointF& imagePos) const;
    QRectF moveOutline_;
    QPolygonF controlsBox_;
    QPointF rulerOrigin_;
    int measureUnit_ = 1;
    bool measureTraditional_ = false;
    std::function<double()> measurePpi_;
    void paintFilterPreview(QPainter& painter);
    void paintCompositePreviews(QPainter& painter, const QPoint& checkerOrigin,
                                const QPixmap& checkerTile);
    void paintPuppetWarpOverlay(QPainter& painter);
    QList<QPair<QRect, QImage>> puppetWarpPreview_;
    QHash<QPoint, QPair<QRegion, QImage>> healingPreview_;
    PuppetWarpOverlay puppetWarpOverlay_;
    QImage puppetWarpMaskOverlay_;
    QImage filterPreview_;
    QRect filterPreviewArea_;
    bool filterPreviewReplacesComposite_ = false;
    void paintMaskOverlay(QPainter& painter);
    QImage maskOverlay_;
    QImage patternedMaskOverlay_;
    QRect maskOverlayArea_;
    bool maskOverlayFromAlphaChannels_ = false;
    void paintRefinePreview(QPainter& painter);
    QImage refinePreview_;
    QRect refinePreviewArea_;
    PathOverlay pathOverlay_;
    bool pathOverlayVisible_ = true;
    bool passivePathOverlayVisible_ = true;
    PathOverlay targetPathOverlay_;
    bool targetPathVisible_ = true;
    bool targetPathFollowsMove_ = false;
    bool movePreviewMovesLayer_ = false;
    bool movePreviewCommitted_ = false;
    QRectF layerEdges_;
    bool layerEdgesVisible_ = true;
    bool gridVisible_ = false;
    QColor gridColor_{0xc0, 0xc0, 0xc0};
    int gridStyle_ = 0;
    double gridEveryX_ = 0.0;
    double gridEveryY_ = 0.0;
    int gridSubdivisions_ = 4;
    bool pixelGridVisible_ = true;
    bool notesVisible_ = true;
    bool countVisible_ = true;
    bool samplersVisible_ = true;
    bool slicesVisible_ = false;
    TypeOverlay typeOverlay_;
    QTimer* typeCaretBlink_ = nullptr;
    bool typeCaretShown_ = true;
    QList<QPointF> samplerOverlay_;
    QList<QPointF> noteOverlay_;
    QList<CountOverlayMark> countOverlay_;
    int currentNote_ = -1;
    QLineF rulerLine_;
    QLineF rulerProtractor_;
    bool rulerProtractorShown_ = false;
    bool rulerShown_ = false;
    QPolygonF perspectiveQuad_;
    // The perspective grid's spacing in document pixels (one inch); 0 hides it.
    double perspectiveGridSpacing_ = 0.0;
    QRectF cropBox_;
    bool cropPreview_ = false;
    bool cropRotating_ = false;
    int cropOverlay_ = 0;
    int cropOverlayOrientation_ = 0;
    CropShield cropShield_;
    bool cropBoxRotates_ = false;
    QPointF cropContentOffset_;
    double cropStraighten_ = 0.0;
    QPointF cropStraightenPivot_;
    bool cropPivotVisible_ = false;
    QLineF cropStraightenLine_;
    QList<SliceOverlay> sliceOverlay_;
    QRectF sliceDrag_;
    void centreImage();
    void applyInitialView();
    void clampOffset();
    void updateAntsTimer();
    // The widget region covered by the animated outline(s), for an ants tick.
    QRect antsUpdateRect() const;

    struct PresentCache {
        qint64 key = -1;
        quint64 revision = 0;
        int level = -1;
        QRect docRect;
        // The level-space rectangle `crop` covers (docRect / 2^level).
        QRect levelRect;
        bool valid = false;
        int rebuilds = 0;
        QImage crop;
        std::shared_ptr<CanvasFrameSamples> samples;
    };
    // The viewport in document coordinates, unclipped (image_view_document.cpp).
    QRectF viewportDocumentRect() const;
    // The document content the present draws: the viewport rect moved back by a
    // Modern crop content offset, then clipped to the document. Only the present
    // uses it; the dialogs want the unshifted viewport rect.
    QRectF presentVisibleRect() const;
    // The level the zoom (and a live preview) selects, or -1 when there is no
    // provider or document to present.
    int presentLevel() const;
    // The level-space source rectangle and its document-space target.
    bool presentLevelRect(int level, QRect& docRect, QRect& sourceRect) const;
    // The premultiplied crop of `level` over `sourceRect`, cached by frame,
    // revision, level and document rect. Level 0 is repaired in place from a
    // damage rect; a level with no zero-copy view uses the same cache. When only
    // the visible rectangle changed at the cached level, the overlap is reused
    // and only the newly exposed band is cropped.
    const QImage* presentCrop(int level, const QRect& docRect, const QRect& sourceRect);
    CanvasFrameCrop cropForPaint(int level, const QRect& rect) const;
    // Rebuild the cached crop from its own overlap plus the newly exposed band
    // for a changed visible rectangle at the same level. False (the caller
    // re-crops whole) when the rectangles do not overlap or a band comes back
    // short.
    bool patchPresentCache(int level, const QRect& docRect, const QRect& sourceRect);
    void dropPresentCache();

    // Held only for a canvas without a level provider (tests, dialogs); a
    // document canvas presents from pyramid crops and keeps none.
    QImage image_;
    QSize docSize_;
    // Bumped whenever the document is replaced; keys the present caches.
    qint64 frameKey_ = 0;
    int channelMask_ = 0x7;
    // The single visible channel as greyscale, rebuilt when the image or the
    // mask changes.
    QImage channelImage_;
    qint64 channelImageKey_ = -1;
    int channelImageMask_ = -1;
    // The visible channel when exactly one is, else -1.
    int singleChannel() const;
    // `source` with only the visible channel, as greyscale, cached by `key`.
    const QImage& channelImage(const QImage& source, qint64 key);
    QColor canvasColor_{Theme::workspaceColor()};
    double zoom_ = 1.0;
    double pixelAspectRatio_ = 1.0;
    bool correctPixelAspect_ = true;
    QPointF offset_;
    double rotation_ = 0.0;
    bool compassVisible_ = false;
    void paintCompass(QPainter& painter);
    QPointF last_;
    bool panEnabled_ = true;
    bool freePan_ = true;
    bool snapToWorkspace_ = false;
    bool panning_ = false;
    bool spacePan_ = false;

    struct BirdsEye {
        double fitZoom;
        QPointF fitOffset;
        QPointF destination;
    };
    double birdsEyeZoom() const;
    bool beginBirdsEye(const QMouseEvent& event);
    void moveBirdsEye(const QPointF& pos);
    bool releaseBirdsEyePointer(const QMouseEvent& event);
    void cancelBirdsEye();
    void paintBirdsEye(QPainter& painter, const BirdsEye& overview, double originalZoom);
    std::optional<BirdsEye> birdsEye_;
    bool birdKeyHeld_ = false;
    bool birdKeyUsed_ = false;
    bool birdPointerCaptured_ = false;
    bool birdHandPan_ = false;

    struct FlickSample {
        QElapsedTimer clock;
        bool eventClock = false;
        qint64 anchorTime = 0;
        qint64 lastMotion = 0;
        QPointF anchor;
        QPointF velocity;
    };
    bool flickAllowed() const;
    void beginFlickSample(const QMouseEvent& event);
    qint64 flickTime(const QMouseEvent& event) const;
    void sampleFlick(const QMouseEvent& event);
    void startFlick(const QMouseEvent& event);
    void advanceFlick();
    void stopFlick();
    void applyPanDelta(const QPointF& delta);
    std::optional<FlickSample> flickSample_;
    FlickPanningMode flickMode_{};
    bool flickGpu_ = false;
    QTimer* flickTimer_ = nullptr;
    QElapsedTimer flickFrameClock_;
    Qt::KeyboardModifiers flickModifiers_ = Qt::NoModifier;
    QPointF flickVelocity_;
    // A tablet press is down, so its synthesized mouse press keeps the
    // tablet pressure instead of resetting to the mouse's 1.0.
    bool tabletActive_ = false;
    // False after a load/fit so the first resize settles the canvas, then any
    // pan/zoom (and the initial fit itself) sets it true so a later tool-switch
    // resize keeps the view instead of snapping the zoom.
    bool userAdjusted_ = false;
    // The viewport size the offset was last laid out against. An adjusted
    // view's resize shifts the offset by half the change so the document point
    // at the centre stays put (CS6 on maximize/restore). Not oldSize(): a
    // hidden view's deferred first resize carries none.
    QSize laidOutSize_;
    // A document may be set before the canvas has its laid-out viewport, so
    // the automatic fit runs against a stale size (tiny zoom, top-left clamp).
    // While the settle is pending every resize re-fits; the first visible
    // paint ends it, and any explicit user view change ends it early.
    bool pendingSettle_ = false;
    CloneOverlay cloneOverlay_;
    void paintCloneOverlay(QPainter& painter);
    QPolygonF overlayPolygon_;

    QList<QPolygonF> selectionContours_;
    QPointF selectionContourOffset_;
    // The selection revision the stored contour was built for, and how many
    // contours have been applied (the cache test's no-repaint signal).
    quint64 selectionContourRevision_ = ~quint64(0);
    int selectionContourSetCount_ = 0;
    // The dirty rect the last paint was asked to draw, for the ants test.
    QRect lastPaintRect_;
    QList<QPolygonF> previewContours_;
    bool previewTransformsSelection_ = false;
    bool previewReplacesSelection_ = false;
    QPolygonF selectionBandGuide_;
    bool nonLeftReleaseWhileLeftHeld_ = false;
    bool selectionPreviewClosed_ = true;
    bool selectionPreviewSolid_ = false;
    bool selectionPreviewAdaptive_ = false;
    const QImage* outlineSampleImage_ = nullptr;
    QRect outlineSampleDocRect_;
    int outlineSampleLevel_ = 0;
    bool previewOriginActive_ = false;
    QPointF previewOrigin_;
    bool selectionEdgesVisible_ = true;
    int antsPhase_ = 0;
    int antsTicks_ = 0;
    std::function<QString()> accessibleContext_;
    QTimer* antsTimer_ = nullptr;

    PresentCache presentCache_;
    // What the last paint presented, for the present test hooks.
    int presentedLevel_ = -1;
    QRect presentedDocRect_;
    QSize presentedImageSize_;
    qint64 presentedImageKey_ = -1;
    LevelProvider levelProvider_;
    bool presentCacheRebuiltLastPaint_ = false;
    bool presentCacheEnabledForTest_ = true;
    bool presentLevelCropForTest_ = true;

    bool movePreviewActive_ = false;
    QImage moveBase_;
    std::optional<QPoint> moveBasePos_;
    QImage moveLayer_;
    QPointF moveLayerPos_;
    QPointF moveDelta_;
    double moveOpacity_ = 1.0;
    int moveScale_ = 1;
    // The layers above the moving group, drawn back over the moving image.
    QImage moveAbove_;
    std::optional<QPoint> moveAbovePos_;
    int moveAboveScale_ = 1;
    bool moveSourceComposition_ = false;
    bool transformActive_ = false;
    double transformScaleX_ = 1.0;
    double transformScaleY_ = 1.0;
    double transformAngle_ = 0.0;
    double transformDx_ = 0.0;
    double transformDy_ = 0.0;
    QTransform transformProjective_;
    std::array<double, 9> transformProjectiveCoefficients_{};
    QRectF transformProjectiveSource_;
    // The warp covers only the visible region at the view scale, so paint
    // rebuilds it when either changes.
    WarpedTransformPreview transformWarped_;
    // `moveLayer_` as premultiplied ARGB, converted once per image rather than
    // on every warp refresh (#1297).
    QImage transformWarpSource_;
    qint64 transformWarpSourceKey_ = 0;
    QRectF transformWarpedVisible_;
    double transformWarpedScale_ = 0.0;
    bool transformWarpedStale_ = true;
    bool transformProjectiveActive_ = false;
    QPolygonF transformQuad_;
    QPointF transformPivot_;
    bool transformPivotVisible_ = false;
    transform_api::WarpOverlay transformWarp_;
    // The pointer in image space, for revealing the warp handles near it.
    QPointF warpHover_;

    QString dragSizeText_;
    QPointF dragSizeImagePos_;
    bool dragSizeActive_ = false;

    bool brushOutlineActive_ = false;
    bool brushOutlineSquare_ = false;
    bool brushOutlineHotspot_ = false;
    double brushOutlineDiameter_ = 0.0;
    QPointF brushOutlineImagePos_;

    bool samplingRingActive_ = false;
    double samplingRingDiameter_ = 0.0;
    QPointF samplingRingImagePos_;

    // Drag-start latency probe: reports the press -> handler -> first move ->
    // paint gaps to stderr when a drag start exceeds one frame, or always when
    // PICTURA_PRESS_TRACE is set. Left in deliberately; it is a few loads.
    struct PressTrace {
        QElapsedTimer clock;
        qint64 pressHwMs = -1;
        qint64 handledNs = -1;
        qint64 firstMoveNs = -1;
        qint64 firstMoveHwMs = -1;
        bool armed = false;
    };
    PressTrace pressTrace_;
};

/// Warp `source` (whose document origin is `sourceOrigin`) by `coefficients`
/// (source-local to destination-local, `QTransform` order), keeping only the
/// part inside `visibleDocument`, sampled at `scale` output pixels per document
/// pixel. `sourceScale` is document pixels per `source` pixel (a reduced
/// preview, #1297). Empty when nothing is visible.
WarpedTransformPreview warpTransformPreview(const QImage& source, const QPointF& sourceOrigin,
                                            const std::array<double, 9>& coefficients,
                                            const QRectF& sourceRect,
                                            const QRectF& visibleDocument, double scale,
                                            double sourceScale = 1.0);

} // namespace pictura
