#pragma once

#include <QtCore/QPointer>
#include <QtCore/QString>
#include <QtCore/QStringList>
#include <QtWidgets/QWidget>

#include <functional>

class QBoxLayout;
class QCheckBox;
class QComboBox;
class QSpinBox;

namespace pictura {

class CommandRegistry;
class PictureView;

// CC Dynamic Text's shape menu, in id order: None, Circle, Arch, Bow, On Path,
// Block.
// Shared by the type options bar and the Properties section.
QStringList dynamicTextShapeLabels();

// The Properties panel's Dynamic Text section for a type layer: Shape,
// Position, and Reverse Direction for the path shapes, Word Gap and Line Gap
// for Block. Each edit re-sets the layer through
// `type_api::commitDynamic` (one "Dynamic Text" state) and then calls
// `onEdited`. It adds itself to `host`.
class DynamicTextSection : public QWidget {
    Q_OBJECT

public:
    DynamicTextSection(QBoxLayout* host, std::function<void()> onEdited);

    // Show the section for the type layer at `path`; an empty path hides it.
    void showFor(PictureView* view, const QString& path);
    void setCommandRegistry(CommandRegistry* registry) { registry_ = registry; }

    QComboBox* shapeForTest() const { return shape_; }
    QComboBox* positionForTest() const { return position_; }
    QCheckBox* reverseForTest() const { return reverse_; }
    QSpinBox* wordGapForTest() const { return wordGap_; }
    QSpinBox* lineGapForTest() const { return lineGap_; }

private:
    void commit();

    QPointer<PictureView> view_;
    QString path_;
    CommandRegistry* registry_ = nullptr;
    std::function<void()> onEdited_;
    QComboBox* shape_ = nullptr;
    QComboBox* position_ = nullptr;
    QCheckBox* reverse_ = nullptr;
    QSpinBox* wordGap_ = nullptr;
    QSpinBox* lineGap_ = nullptr;
};

} // namespace pictura
