#pragma once

// Pictura's Layer Style editor. The canvas can show live edits or the
// opening appearance. OK records one edit and Cancel discards the visit.

#include <QtCore/QPointF>
#include <QtCore/QPointer>
#include <QtCore/QString>
#include <QtCore/QStringList>
#include <QtWidgets/QDialog>

class QCheckBox;
class QComboBox;
class QListWidget;
class QListWidgetItem;
class QMenu;
class QPushButton;
class QStackedWidget;
class QVBoxLayout;

namespace pictura {

class ColorSwatchWidget;
class ContourSwatch;
class PictureView;

class LayerStyleDialog : public QDialog {
    Q_OBJECT

public:
    // `effect` is the page to open on — "dropShadow", "stroke" and so on, or
    // empty for Blending Options. Opening on an effect switches it on, which
    // is what picking its menu entry asks for.
    LayerStyleDialog(PictureView* view, const QString& path, const QString& effect,
                     QWidget* parent = nullptr);
    ~LayerStyleDialog() override;

    // The ten effect keys in CS6 list order, and an effect key's plain title
    // (e.g. "bevel" -> "Bevel & Emboss"); the panel's effects rows and the
    // layer-style menu name effects from these.
    static QStringList effectKeys();
    static QString effectTitle(const QString& key);
    static QString effectInstanceTitle(const QString& key, bool numbered);

    // The dialog keys of the effect rows, row order; Blending Options is "".
    QStringList rowKeys() const { return keys_; }
    QListWidget* effectList() const { return list_; }
    int currentPage() const;

    // The Distance slider's 0..1000 position for `px` and back: exponential,
    // 0 to 30000 px with about 61 px at the midpoint, as CS6's.
    static int distanceToSlider(double px);
    static double sliderToDistance(int position);

    // Place the current page's shadow at image-space `offset` from the
    // content, as a canvas drag does: Angle and Distance follow. False when
    // the current page has no draggable shadow.
    bool setShadowOffset(const QPointF& offset);

    void accept() override;
    // Overridden rather than wired to Cancel: Escape and the close box reject
    // the dialog directly, and each must drop the live edits too.
    void reject() override;

protected:
    void showEvent(QShowEvent* event) override;
    void hideEvent(QHideEvent* event) override;
    // A left drag on the canvas behind the dialog moves the current shadow or pattern.
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    void rebuildPages();
    void addFixedPage(const QString& title, QWidget* page, const QString& key = {});
    void addEffect(const QString& key, const QString& title, QWidget* page);
    void onListChanged(QListWidgetItem* item);
    // The control bar under the effect list (fx menu, add, up, down, trash)
    // and the Make Default / Reset to Default row under the pages; in
    // layer_style_dialog_bar.cpp.
    void buildControlBar(QVBoxLayout* shell, QVBoxLayout* pageColumn);
    void refreshFooter();
    void populateVisibility(QMenu* menu);
    void editInstances(const QString& action);
    void editList(const QString& action);
    void makeDefault();
    void resetToDefault();
    // Write `key`'s stored default (and, with `factory`, CS6's value for any
    // field without one); true when a stored default existed.
    bool applyDefaults(const QString& key, bool factory);
    // Start an effect the style lacks at its stored default.
    bool seedNewEffect(const QString& key);
    void saveStyle();
    QWidget* buildStylesPage();
    QWidget* buildContourPage();
    QWidget* buildTexturePage();
    QPushButton* snapPatternButton(const QString& key);
    void setPatternOffset(const QString& key, const QPointF& offset);

    QWidget* buildBlendingOptionsPage();
    QWidget* buildBevelPage();
    QWidget* buildStrokePage(const QString& key);
    QWidget* buildShadowPage(const QString& key, bool inner);
    QWidget* buildGlowPage(const QString& key, bool inner);
    QWidget* buildSatinPage();
    QWidget* buildColorOverlayPage(const QString& key);
    QWidget* buildGradientOverlayPage(const QString& key);
    QWidget* buildPatternOverlayPage();

    // Controls bind by key: each reads its start value and writes back to the
    // same key as it changes.
    void bindCheck(QCheckBox* box, const QString& key);
    void bindChoice(QComboBox* combo, const QString& key);
    void bindBlendMode(QComboBox* combo, const QString& key);
    void bindColor(ColorSwatchWidget* button, const QString& key);
    QWidget* colorButton(const QString& key);
    // Structured values: the contour and gradient text formats live in the
    // engine, so the page reads, writes and binds them here.
    QString contourText(const QString& key) const;
    bool setContourText(const QString& key, const QString& points);
    void bindContour(ContourSwatch* swatch, const QString& key);
    QString gradientText(const QString& key) const;
    bool setGradientText(const QString& key, const QString& stops);
    // CS6's slider-and-number pair on one setting.
    QWidget* sliderRow(const QString& key, int min, int max, const QString& suffix);
    // The same, on CS6's exponential 0–30000 px Distance scale.
    QWidget* distanceRow(const QString& key);
    // The current page's shadow key ("dropShadow" / "innerShadow"), or empty.
    QString shadowKey() const;
    // Show `key`'s current value in its controls without writing it back.
    void refreshControls(const QString& key);
    // CS6's angle dial and the number beside it.
    QWidget* angleRow(const QString& key);
    // Keep an effect's Angle (and optional Altitude) controls in step with the
    // document global light while its Use Global Light checkbox is checked.
    // `root` is the page widget; the page is not yet parented when built.
    void bindGlobalLight(QWidget* root, QCheckBox* box, const QString& angleKey,
                         const QString& altitudeKey = QString());

    double value(const QString& key) const;
    void setValue(const QString& key, double value);

    QPointer<PictureView> view_;
    QString path_;
    QStringList keys_;
    QListWidget* list_ = nullptr;
    // Groups expose Blending Options only until group effects render.
    bool blendingOnly_ = false;
    QStackedWidget* pages_ = nullptr;
    QPushButton* add_ = nullptr;
    QPushButton* earlier_ = nullptr;
    QPushButton* later_ = nullptr;
    QPushButton* remove_ = nullptr;
    QPushButton* makeDefault_ = nullptr;
    QPushButton* resetDefault_ = nullptr;
    bool previewSession_ = false;
    bool dirty_ = false;
    // A canvas drag in progress: the press point and the shadow's offset then.
    bool dragging_ = false;
    QPointF dragStart_;
    QPointF dragOffset_;
};

} // namespace pictura
