#pragma once

#include <QtCore/QList>
#include <QtCore/QPointF>
#include <QtCore/QRect>
#include <QtCore/QString>
#include <QtGui/QColor>

#include <functional>

namespace pictura {

struct ParagraphSetting;
struct TypeStyle;

// Session-command ports a tool handler may implement alongside ToolHandler.
// `ToolController` resolves one typed (`cropCommitSession`, `cropBoxSession`,
// `perspectiveCropSession`, `textSession`) with `dynamic_cast`, so RTTI must
// stay enabled for the app target (no `-fno-rtti`, no hidden visibility on the
// handler classes). Resolve-and-discard: handlers outlive tool switches today,
// but a future registry rebuild would stale a cached pointer.

class PathSelectionSession {
public:
    virtual ~PathSelectionSession() = default;
    virtual QList<int> selectedComponents() const = 0;
    // Flattened (component, anchor) pairs.
    virtual QList<int> selectedAnchors() const = 0;
};

// Crop and Perspective Crop both commit the region they have staged; the
// resolver picks the active one (Perspective Crop's quad lives only while its
// tool is active, Crop's staged box survives a switch).
class CropCommitSession {
public:
    virtual ~CropCommitSession() = default;
    virtual bool commitCrop() = 0;
};

// The Crop tool's box surface; Perspective Crop does not implement it.
class CropBoxSession {
public:
    virtual ~CropBoxSession() = default;
    virtual bool cropActive() const = 0;
    virtual bool resizeCrop(double width, double height) = 0;
    virtual double cropWidth() const = 0;
    virtual double cropHeight() const = 0;
    virtual bool resetCropBox() = 0;
    virtual QPointF cropCenter() const = 0;
    virtual void setStraightenMode(bool on) = 0;
    virtual bool hasPendingCrop() const = 0;
    virtual QRect pendingCropRect() const = 0;
};

// Perspective Crop's own reads.
class PerspectiveCropSession {
public:
    virtual ~PerspectiveCropSession() = default;
    virtual void setPerspectiveOutput(int width, int height) = 0;
    virtual bool perspectiveQuadComplete() const = 0;
    virtual void setPerspectiveShowGrid(bool on) = 0;
    virtual void resetPerspectiveQuad() = 0;
};

// The active type tool's edit session.
class TextSession {
public:
    virtual ~TextSession() = default;
    virtual bool commitText() = 0;
    virtual bool cancelText() = 0;
    virtual bool textActive() const = 0;
    virtual bool insertText(const QString& text) = 0;
    // The open session's attributes, which the Character and Paragraph panels
    // edit in place of any layer. Changing them previews at once, records no
    // state, and lands on commit.
    // The styles in the selection, or the one at the caret; empty with no
    // session open.
    virtual QList<TypeStyle> textStyles() const = 0;
    // Restyle the selection, or with none the text typed next; false with no
    // session open.
    virtual bool editTextStyle(const std::function<void(TypeStyle&)>& edit) = 0;
    // How much the session's transform scales the stored type size on the
    // canvas; the panel shows sizes multiplied by it. 1 with no session open.
    virtual double textScale() const = 0;
    virtual bool textParagraph(ParagraphSetting& paragraph) const = 0;
    virtual bool setTextParagraph(const ParagraphSetting& paragraph) = 0;
    // Shows `color` on the text being typed or the selected type layer without
    // a history state (the Text Color picker's live preview); calling it with
    // the original colour drops the preview. Text of several colours has no
    // original to go back to, so it shows no preview. The committed colour still goes
    // through the options bar.
    virtual bool previewTextColor(const QColor& color) = 0;
};

} // namespace pictura
