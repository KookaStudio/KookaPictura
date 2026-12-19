#include "panels/properties_dynamic_text.h"

#include "api/type_api.h"
#include "commands.h"
#include "type_action_record.h"

#include <QtCore/QCoreApplication>
#include <QtCore/QSignalBlocker>
#include <QtGui/QStandardItemModel>
#include <QtWidgets/QBoxLayout>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QFormLayout>
#include <QtWidgets/QLabel>
#include <QtWidgets/QSpinBox>

namespace pictura {

QStringList dynamicTextShapeLabels()
{
    return {QCoreApplication::translate("PicturaUi", "None"),
            QCoreApplication::translate("PicturaUi", "Circle"),
            QCoreApplication::translate("PicturaUi", "Arch"),
            QCoreApplication::translate("PicturaUi", "Bow"),
            QCoreApplication::translate("PicturaUi", "On Path"),
            QCoreApplication::translate("PicturaUi", "Block")};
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
    const auto gap = [this](const char* name) {
        auto* box = new QSpinBox(this);
        box->setObjectName(QLatin1String(name));
        box->setRange(0, 100);
        box->setSuffix(QStringLiteral(" %"));
        box->setKeyboardTracking(false);
        connect(box, &QSpinBox::editingFinished, this, &DynamicTextSection::commit);
        return box;
    };
    wordGap_ = gap("propertiesDynamicWordGap");
    lineGap_ = gap("propertiesDynamicLineGap");
    form->addRow(QCoreApplication::translate("PicturaUi", "Word Gap:"), wordGap_);
    form->addRow(QCoreApplication::translate("PicturaUi", "Line Gap:"), lineGap_);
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
    const QSignalBlocker blockWordGap(wordGap_);
    const QSignalBlocker blockLineGap(lineGap_);
    shape_->setCurrentIndex(int(dynamic.shape));
    position_->setCurrentIndex(int(dynamic.position));
    reverse_->setChecked(dynamic.reverse);
    wordGap_->setValue(qRound(dynamic.wordGap));
    lineGap_->setValue(qRound(dynamic.lineGap));
    const bool block = dynamic.shape == type_api::DynamicShape::Block;
    const bool onShape = dynamic.shape != type_api::DynamicShape::None && !block;
    position_->setEnabled(onShape);
    reverse_->setEnabled(onShape);
    wordGap_->setEnabled(block);
    lineGap_->setEnabled(block);
    if (auto* model = qobject_cast<QStandardItemModel*>(shape_->model())) {
        if (QStandardItem* item = model->item(int(type_api::DynamicShape::OnPath))) {
            item->setEnabled(onPath);
        }
        if (QStandardItem* item = model->item(int(type_api::DynamicShape::Block))) {
            item->setEnabled(type_api::layerIsHorizontal(*view, path_));
        }
    }
}

void DynamicTextSection::commit()
{
    if (!view_ || path_.isEmpty()) {
        return;
    }
    type_api::DynamicSetting dynamic{type_api::DynamicShape(shape_->currentIndex()),
                                     type_api::DynamicPosition(position_->currentIndex()),
                                     reverse_->isChecked()};
    // Choosing Block from another shape starts at the default gaps.
    if (dynamic.shape == type_api::DynamicShape::Block
        && type_api::layerDynamic(*view_, path_).shape == type_api::DynamicShape::Block) {
        dynamic.wordGap = wordGap_->value();
        dynamic.lineGap = lineGap_->value();
    }
    if (type_api::commitDynamic(*view_, path_, dynamic) && registry_) {
        registry_->recordCommand(
            QStringLiteral("type.dynamic"),
            CommandParams{type_action::dynamicParams(type_api::layerDynamic(*view_, path_))});
    }
    if (onEdited_) {
        onEdited_();
    }
}

} // namespace pictura

#include "moc_properties_dynamic_text.cpp"
