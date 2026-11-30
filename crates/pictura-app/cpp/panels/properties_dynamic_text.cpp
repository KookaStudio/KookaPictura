#include "panels/properties_dynamic_text.h"

#include "api/type_api.h"

#include <QtCore/QCoreApplication>
#include <QtCore/QSignalBlocker>
#include <QtGui/QStandardItemModel>
#include <QtWidgets/QBoxLayout>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QFormLayout>
#include <QtWidgets/QLabel>

namespace pictura {

QStringList dynamicTextShapeLabels()
{
    return {QCoreApplication::translate("PicturaUi", "None"),
            QCoreApplication::translate("PicturaUi", "Circle"),
            QCoreApplication::translate("PicturaUi", "Arch"),
            QCoreApplication::translate("PicturaUi", "Bow"),
            QCoreApplication::translate("PicturaUi", "On Path")};
}

DynamicTextSection::DynamicTextSection(QBoxLayout* host, std::function<void()> onEdited)
    : QWidget(host->parentWidget())
    , onEdited_(std::move(onEdited))
{
    setObjectName(QStringLiteral("propertiesDynamicText"));
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 8, 0, 0);
    auto* title = new QLabel(QCoreApplication::translate("PicturaUi", "Dynamic Text"), this);
    QFont bold = title->font();
    bold.setBold(true);
    title->setFont(bold);
    layout->addWidget(title);
    auto* form = new QFormLayout;
    shape_ = new QComboBox(this);
    shape_->setObjectName(QStringLiteral("propertiesDynamicShape"));
    shape_->addItems(dynamicTextShapeLabels());
    position_ = new QComboBox(this);
    position_->setObjectName(QStringLiteral("propertiesDynamicPosition"));
    position_->addItems({QCoreApplication::translate("PicturaUi", "Above Path"),
                         QCoreApplication::translate("PicturaUi", "Center"),
                         QCoreApplication::translate("PicturaUi", "Below Path")});
    reverse_ = new QCheckBox(QCoreApplication::translate("PicturaUi", "Reverse Direction"), this);
    reverse_->setObjectName(QStringLiteral("propertiesDynamicReverse"));
    form->addRow(QCoreApplication::translate("PicturaUi", "Shape:"), shape_);
    form->addRow(QCoreApplication::translate("PicturaUi", "Position:"), position_);
    form->addRow(QString(), reverse_);
    layout->addLayout(form);
    connect(shape_, &QComboBox::activated, this, &DynamicTextSection::commit);
    connect(position_, &QComboBox::activated, this, &DynamicTextSection::commit);
    connect(reverse_, &QCheckBox::clicked, this, &DynamicTextSection::commit);
    hide();
    host->addWidget(this);
}

void DynamicTextSection::showFor(PictureView* view, const QString& path)
{
    view_ = view;
    path_ = view ? path : QString();
    setVisible(!path_.isEmpty());
    if (path_.isEmpty()) {
        return;
    }
    const type_api::DynamicSetting dynamic = type_api::layerDynamic(*view, path_);
    const bool onPath = type_api::layerIsOnPath(*view, path_);
    const QSignalBlocker blockShape(shape_);
    const QSignalBlocker blockPosition(position_);
    const QSignalBlocker blockReverse(reverse_);
    shape_->setCurrentIndex(int(dynamic.shape));
    position_->setCurrentIndex(int(dynamic.position));
    reverse_->setChecked(dynamic.reverse);
    const bool on = dynamic.shape != type_api::DynamicShape::None;
    position_->setEnabled(on);
    reverse_->setEnabled(on);
    if (auto* model = qobject_cast<QStandardItemModel*>(shape_->model())) {
        if (QStandardItem* item = model->item(int(type_api::DynamicShape::OnPath))) {
            item->setEnabled(onPath);
        }
    }
}

void DynamicTextSection::commit()
{
    if (!view_ || path_.isEmpty()) {
        return;
    }
    const type_api::DynamicSetting dynamic{type_api::DynamicShape(shape_->currentIndex()),
                                           type_api::DynamicPosition(position_->currentIndex()),
                                           reverse_->isChecked()};
    type_api::commitDynamic(*view_, path_, dynamic);
    if (onEdited_) {
        onEdited_();
    }
}

} // namespace pictura

#include "moc_properties_dynamic_text.cpp"
