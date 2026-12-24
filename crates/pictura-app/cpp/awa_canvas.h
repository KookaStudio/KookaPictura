#pragma once

// The Adaptive Wide Angle workspace's preview: the active layer through the
// solved correction (or, with Preview off, as it is) on a checkerboard over
// CS6's grey ground, rendered by the Rust session
// (`filter_tools/adaptive_wide_angle.rs`) at the screen's resolution. Over it
// sit the constraints in their state colours, the selected constraint's
// handles, and Show Mesh's solved grid. "Display" coordinates are output
// pixels with Preview on and layer pixels with it off; the frame is the
// layer's size either way.
//
// Constraint drags a line (Shift: Horizontal or Vertical by the drag's
// dominant axis); Polygon clicks corners and closes on the first (E drops
// the last corner, Esc the polygon); Move drags the result. A click on a
// constraint selects it; its handles drag its points; Delete removes it and
// a right click offers its orientations. A selected line also shows two
// rotation handles on its chord: dragging one turns the line about the
// chord's middle and fixes its angle (S held: snaps to Horizontal or
// Vertical). Hand drags (or Space) pan, Zoom clicks (Alt: out) zoom, and a
// right click with Zoom offers CS6's levels.

#include "rust/cxx.h"

#include <QtCore/QList>
#include <QtCore/QPointF>
#include <QtGui/QColor>
#include <QtGui/QImage>
#include <QtGui/QPainterPath>
#include <QtWidgets/QWidget>

#include <cstdint>
#include <functional>
#include <utility>

#include "awa_detail.h"

class QAction;
class QMenu;

namespace pictura {

class AwaCanvas : public QWidget {
    Q_OBJECT

public:
    enum class Mode { Constraint, Polygon, Move, Hand, Zoom };

    explicit AwaCanvas(QWidget* parent = nullptr);

    // Re-read the session's layer size and open at 100%, centred.
    void reload();
    // Re-render the view and re-read the constraints after a session edit.
    void refreshAll();
    void flushPendingDrag();
    bool hasPendingInput() const { return selectionHit_ != 0 || dragHit_ != 0 || lineHit_ != 0 || polygonHit_ != 0 || !polygonClicks_.isEmpty() || drag_ == Drag::Handle || drag_ == Drag::Line || drag_ == Drag::Rotate; }
    bool inputFailed() const { return inputFailed_; }
    void deferAccept(std::function<void()> callback) { pendingAccept_ = std::move(callback); }
    void cancelDeferredAccept() { pendingAccept_ = {}; }

    void setMode(Mode mode);
    Mode mode() const { return mode_; }
    void setPreview(bool on);
    bool preview() const { return preview_; }
    void setShowConstraints(bool on);
    void setShowMesh(bool on);
    bool meshShown() const { return showMesh_; }

    // Screen pixels per display pixel.
    double zoom() const { return zoom_; }
    // Zoom about the widget centre, clamped to 6.25%–1600%.
    void setZoom(double zoom);
    void zoomBy(double factor);
    void fitInView();
    void fitOnScreen();
    QList<QAction*> zoomMenuActions(QObject* owner);
    void showZoomMenu(const QPoint& globalPos);

    QPointF toDisplay(const QPointF& widget) const;
    QPointF toWidget(const QPointF& display) const;

    // The selected constraint, or -1.
    int selected() const { return selected_; }
    void select(int index);
    // A constraint's orientation menu: Unfixed, Horizontal, Vertical,
    // Arbitrary (lines only), Delete. Owned by `owner`.
    QMenu* constraintMenu(int index, QWidget* owner);

    // The colour a constraint state (0 Unfixed … 4 invalid) draws in.
    static QColor stateColor(int state);
    QColor constraintColor(int index) const;
    // Line `index`'s rotation handles in display coordinates, at a quarter
    // and three quarters of its output chord; empty for a polygon or an
    // invalid line.
    QList<QPointF> rotationHandles(int index) const;
    // The constraints as the Detail view draws them; empty with Show
    // Constraints off.
    QList<AwaOverlayPath> constraintOverlay() const;

    // Polygon corners clicked so far.
    int pendingCorners() const { return static_cast<int>(corners_.size()); }
    qsizetype pendingCornerArcsForTest() const { return cornerArcs_.size(); }
    void removeLastCorner();
    void cancelPolygon();

    // The drawn mesh in widget coordinates, for tests.
    QPainterPath meshPathForTest() const;
    const QImage& previewImage() const { return view_; }
    void deactivate() { active_ = false; }
    bool viewPending() const { return viewPending_; }
    bool previewFailed() const { return previewFailed_; }
    uint64_t hoverHitForTest() const { return hoverHit_; }
    bool hoverLayerValidForTest() const { return hoverLayerValid_; }
    int geometryBatchesForTest() const { return geometryBatches_; }
    QList<QPointF> constraintPointsForTest(int index) const {
        return index >= 0 && index < shapes_.size() ? shapes_.at(index).points : QList<QPointF>();
    }

    std::function<void()> zoomChanged;
    // The display point under the pointer, for the Detail view.
    std::function<void(const QPointF& display)> hoverMoved;

protected:
    void paintEvent(QPaintEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void keyReleaseEvent(QKeyEvent* event) override;

private:
    struct Shape {
        QPainterPath path; // display coordinates
        QList<QPointF> points;
        int state = 0;
        bool polygon = false;
    };

    Mode effectiveMode() const;
    void updateCursor();
    void zoomAbout(double zoom, const QPointF& anchor);
    void fit(bool capAtActualPixels);
    void viewChanged();
    void clampOffset();
    int rotationHandleAt(const QPointF& pos) const;
    bool chord(int index, QPointF* a, QPointF* b) const;
    bool consumePendingGeometry();
    void requestSelection(const QPointF& pos, Mode mode, bool menu, const QPoint& global);
    bool processSelection();
    void cancelPolygonSelection();
    QPainterPath arcPath(const QPointF& a, const QPointF& b) const;
    void addCorner(const QPointF& pos);
    void processPolygonClicks();
    void buildCornerArcs();
    void requestHandleHit(const QPointF& pos, bool final);
    void requestLineHit(const QPointF& display, bool start, bool final);

    QImage view_;
    QImage pendingView_;
    ::rust::Vec<double> pendingMeshPoints_;
    QPainterPath pendingMesh_;
    ::rust::Vec<double> pendingGeometry_;
    QList<Shape> pendingShapes_;
    Shape pendingShape_;
    enum class GeometryPart { Header, PathLength, PathPoint, Handle };
    GeometryPart geometryPart_ = GeometryPart::Header;
    size_t geometryOffset_ = 0;
    int geometryBatches_ = 0;
    size_t geometryPaths_ = 0;
    size_t geometryPathPoints_ = 0;
    size_t geometryHandles_ = 0;
    bool geometryPathStart_ = true;
    size_t pendingMeshOffset_ = 0;
    bool pendingMeshStart_ = true;
    double requestedDpr_ = 1.0;
    bool active_ = true;
    bool viewPending_ = false;
    bool previewFailed_ = false;
    QList<Shape> shapes_;
    QPainterPath mesh_;
    bool preview_ = true;
    bool displayedPreview_ = true;
    bool pendingPreview_ = true;
    bool showConstraints_ = true;
    bool showMesh_ = false;
    int layerWidth_ = 0;
    int layerHeight_ = 0;
    double zoom_ = 1.0;
    QPointF offset_;
    bool placed_ = false;

    Mode mode_ = Mode::Constraint;
    bool spaceHeld_ = false;
    bool sHeld_ = false;
    int selected_ = -1;
    int pendingSelection_ = -1;

    enum class Drag { None, Pan, Line, Handle, Rotate, Move };
    Drag drag_ = Drag::None;
    QPointF pressWidget_;
    QPointF panOffset_;
    Qt::MouseButton panButton_ = Qt::NoButton;
    struct SelectionPress {
        Mode mode = Mode::Constraint;
        QPointF widget;
        QPointF display;
        QPoint global;
        QPointF latestWidget;
        QPointF latestDisplay;
        Qt::KeyboardModifiers modifiers = Qt::NoModifier;
        bool menu = false;
        bool moved = false;
        bool released = false;
    };
    SelectionPress selectionPress_;
    uint64_t selectionHit_ = 0;
    uint64_t lineHit_ = 0;
    bool lineHitStart_ = false;
    bool lineHitFinal_ = false;
    bool lineStartPending_ = false;
    bool lineQueued_ = false;
    bool lineQueuedFinal_ = false;
    QPointF lineQueuedDisplay_;
    QPointF lineReleaseWidget_;
    Qt::KeyboardModifiers lineReleaseModifiers_ = Qt::NoModifier;
    QPointF lineStart_; // layer
    QPointF lineEnd_;   // layer
    bool lineEndValid_ = false;
    int handle_ = -1;
    QPointF rotateCentre_; // display
    double rotateRadius_ = 0.0;
    double rotateTurn_ = 0.0; // π for the handle on the chord's first half
    uint64_t dragHit_ = 0;
    bool dragHitFinal_ = false;
    bool inputFailed_ = false;
    std::function<void()> pendingAccept_;
    bool pendingHandle_ = false;
    int pendingConstraint_ = -1;
    int pendingHandleIndex_ = -1;
    QPointF pendingLayer_;
    QList<double> moveStart_;
    struct PolygonClick { QPointF widget; QPointF display; };
    QList<PolygonClick> polygonClicks_;
    uint64_t polygonHit_ = 0;
    QPointF polygonHitDisplay_;
    QList<QPointF> corners_;        // layer
    QList<QPointF> cornerDisplay_;  // display, where each was clicked
    QList<QPainterPath> cornerArcs_;
    QPointF hover_;
    QPointF hoverLayer_;
    uint64_t hoverHit_ = 0;
    bool hoverLayerValid_ = false;
    bool hovering_ = false;
};


} // namespace pictura
