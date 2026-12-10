#pragma once

#include <QtCore/QString>
#include <QtCore/QStringList>
#include <QtCore/QVector>
#include <QtWidgets/QWidget>

class QToolButton;

namespace pictura {

class ChannelsPanel;
class PictureView;
struct AdjustmentKind;

// CS6 Adjustments panel content: an always-visible launch grid of fill and
// adjustment icons. Clicking an entry emits a request; the frame creates the
// layer and selects it so the Properties panel opens. An Alt-clicked
// adjustment asks for the New Layer dialog first.
class AdjustmentsPanel : public QWidget {
    Q_OBJECT

public:
    explicit AdjustmentsPanel(QWidget* parent = nullptr);

    // A null view disables the grid (no document open).
    void setView(PictureView* view);
    void setChannelsPanel(ChannelsPanel* channels);
    void updateSelectiveColorAvailability();
    // Refresh the document-dependent entries without changing the view.
    void refresh();
    // The panel menu's adjustment rows land here, with the menu click's Alt state.
    void requestAdjustment(const QString& kind, bool withDialog);

    int buttonCountForTest() const;
    QToolButton* buttonForTest(int index) const;
    QStringList buttonIdsForTest() const;
    QStringList buttonToolTipsForTest() const;
    QToolButton* buttonByIdForTest(const QString& id) const;

signals:
    void adjustmentRequested(const QString& kind, bool withDialog);
    void fillRequested(const QString& type);

private:
    QToolButton* makeButton(const AdjustmentKind& entry);

    PictureView* view_ = nullptr;
    ChannelsPanel* channels_ = nullptr;
    QToolButton* selectiveColorButton_ = nullptr;
    const PictureView* patternView_ = nullptr;
    quint64 patternGeneration_ = ~quint64(0);
    QVector<QToolButton*> buttons_;
};

} // namespace pictura
