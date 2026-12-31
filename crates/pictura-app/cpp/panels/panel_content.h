#pragma once

#include <QtWidgets/QWidget>

namespace pictura {

class PictureView;

// Document content only. PanelGroup and PanelColumn own presentation.
class PanelContent : public QWidget {
public:
    using QWidget::QWidget;

    // Binding includes the initial refresh. Some panels also reset local state
    // or attach to a canvas, so the host binds only on a surface change.
    virtual void setView(PictureView* view) = 0;

    void refresh()
    {
        // A widget action can update synchronously before the host's queued
        // pass. An edit during the rebuild must still schedule another pass.
        pending_ = false;
        refreshContent();
    }

private:
    friend class PanelHost;
    void invalidateContent() { pending_ = true; }
    bool refreshPending() const { return pending_; }

    virtual void refreshContent() = 0;
    bool pending_ = false;
};

} // namespace pictura
