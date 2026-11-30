#pragma once

#include <QtCore/QPointer>
#include <QtCore/QString>
#include <QtCore/QStringList>
#include <QtWidgets/QWidget>

#include <functional>

class QBoxLayout;
class QCheckBox;
class QComboBox;

namespace pictura {

class PictureView;

// CC Dynamic Text's shape menu, in id order: None, Circle, Arch, Bow, On Path.
// Shared by the type options bar and the Properties section.
QStringList dynamicTextShapeLabels();

// The Properties panel's Dynamic Text section for a type layer: Shape,
// Position, and Reverse Direction. Each edit re-sets the layer through
// `type_api::commitDynamic` (one "Dynamic Text" state) and then calls
// `onEdited`. It adds itself to `host`.
class DynamicTextSection : public QWidget {
    Q_OBJECT

public:
    DynamicTextSection(QBoxLayout* host, std::function<void()> onEdited);

    // Show the section for the type layer at `path`; an empty path hides it.
    void showFor(PictureView* view, const QString& path);

    QComboBox* shapeForTest() const { return shape_; }
    QComboBox* positionForTest() const { return position_; }
    QCheckBox* reverseForTest() const { return reverse_; }

private:
    void commit();

    QPointer<PictureView> view_;
    QString path_;
    std::function<void()> onEdited_;
    QComboBox* shape_ = nullptr;
    QComboBox* position_ = nullptr;
    QCheckBox* reverse_ = nullptr;
};

} // namespace pictura
