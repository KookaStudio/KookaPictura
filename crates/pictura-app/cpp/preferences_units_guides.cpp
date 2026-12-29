// The Units & Rulers and Guides, Grid, & Slices pages of PreferencesDialog,
// split from preferences_dialog.cpp.

#include "preferences_dialog.h"

#include "canvas_ruler.h"
#include "color_picker_dialog.h"
#include "guide_colors.h"
#include "panels/color_swatch_widget.h"
#include "preferences.h"

#include <QtCore/QSignalBlocker>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QColorDialog>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QDoubleSpinBox>
#include <QtWidgets/QFormLayout>
#include <QtWidgets/QGridLayout>
#include <QtWidgets/QGroupBox>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QLabel>
#include <QtWidgets/QRadioButton>
#include <QtWidgets/QSpinBox>
#include <QtWidgets/QVBoxLayout>

namespace pictura {

void PreferencesDialog::addPresetResolution(QFormLayout* form, const QString& label,
                                            const QString& name, double ppi,
                                            double Preferences::*field)
{
    auto* row = new QHBoxLayout;
    auto* value = new QDoubleSpinBox(form->parentWidget());
    value->setObjectName(name);
    value->setDecimals(3);
    value->setKeyboardTracking(false);
    value->setRange(1.0, 10000.0);
    value->setValue(ppi);
    auto* unit = new QComboBox(form->parentWidget());
    unit->setObjectName(name + QStringLiteral("Unit"));
    unit->addItems({tr("Pixels/Inch"), tr("Pixels/Centimeter")});
    row->addWidget(value);
    row->addWidget(unit);
    form->addRow(label, row);
    connect(unit, &QComboBox::currentIndexChanged, value, [value, field](int index) {
        const double perInch = index == 1 ? 2.54 : 1.0;
        const QSignalBlocker block(value);
        value->setRange(1.0 / perInch, 10000.0 / perInch);
        value->setValue(loadPreferences().*field / perInch);
    });
    connect(value, &QDoubleSpinBox::valueChanged, this, [this, unit, field](double amount) {
        const double stored = unit->currentIndex() == 1 ? amount * 2.54 : amount;
        storePaneSetting([field, stored](Preferences& prefs) { prefs.*field = stored; });
    });
}

QComboBox* PreferencesDialog::overlayColorCombo(const QString& name, const QString& title,
                                                QWidget* parent, ColorSwatchWidget* swatch,
                                                QString Preferences::*field)
{
    auto* combo = guideColorCombo(name, parent);
    const auto show = [combo, swatch, field] {
        const QColor color(loadPreferences().*field);
        const int index = combo->findData(color);
        combo->setCurrentIndex(index >= 0 ? index : combo->count() - 1);
        swatch->setColor(color);
    };
    show();
    connect(combo, &QComboBox::activated, this, [this, combo, title, field, show](int index) {
        QColor color = combo->itemData(index).value<QColor>();
        if (!color.isValid()) {
            color = ColorPickerDialog::getColor(QColor(loadPreferences().*field), this, title);
        }
        if (color.isValid()) {
            storePaneSetting([field, color](Preferences& prefs) { prefs.*field = color.name(); });
        }
        show();
    });
    return combo;
}

QWidget* PreferencesDialog::buildUnitsPage()
{
    auto* page = new QWidget(this);
    page->setObjectName(QStringLiteral("preferencesUnitsPage"));
    auto* layout = new QGridLayout(page);
    const Preferences stored = loadPreferences();

    auto* units = new QGroupBox(tr("Units"), page);
    auto* unitsForm = new QFormLayout(units);
    rulerUnit_ = new QComboBox(units);
    rulerUnit_->setObjectName(QStringLiteral("preferencesRulerUnits"));
    for (int i = 0; i < kRulerUnitCount; ++i) {
        rulerUnit_->addItem(tr(rulerUnitName(RulerUnit(i)).toUtf8().constData()));
    }
    rulerUnit_->setCurrentIndex(int(RulerUnit::Inches));
    auto* typeUnit = new QComboBox(units);
    typeUnit->setObjectName(QStringLiteral("preferencesTypeUnit"));
    typeUnit->addItems({tr("Pixels"), tr("Points"), tr("Millimeters")});
    typeUnit->setCurrentIndex(stored.typeUnit);
    connect(typeUnit, &QComboBox::currentIndexChanged, this, [this](int index) {
        storePaneSetting([index](Preferences& prefs) { prefs.typeUnit = index; });
    });
    unitsForm->addRow(tr("Rulers:"), rulerUnit_);
    unitsForm->addRow(tr("Type:"), typeUnit);
    layout->addWidget(units, 0, 0);

    auto* columns = new QGroupBox(tr("Column Size"), page);
    auto* columnsForm = new QFormLayout(columns);
    const auto columnField = [this, columns, columnsForm](
                                 const QString& label, const QString& name, double* inches,
                                 QDoubleSpinBox*& value, QComboBox*& unit) {
        auto* row = new QHBoxLayout;
        value = new QDoubleSpinBox(columns);
        value->setObjectName(name);
        value->setDecimals(6);
        value->setKeyboardTracking(false);
        unit = new QComboBox(columns);
        unit->setObjectName(name + QStringLiteral("Unit"));
        for (const auto choice : {RulerUnit::Points, RulerUnit::Inches, RulerUnit::Centimeters,
                                  RulerUnit::Millimeters, RulerUnit::Picas}) {
            unit->addItem(tr(rulerUnitName(choice).toUtf8().constData()), int(choice));
        }
        row->addWidget(value);
        row->addWidget(unit);
        columnsForm->addRow(label, row);
        connect(unit, &QComboBox::currentIndexChanged,
                this, &PreferencesDialog::syncColumnSizeFields);
        connect(value, &QDoubleSpinBox::valueChanged, this, [this, inches, unit](double amount) {
            const auto choice = RulerUnit(unit->currentData().toInt());
            *inches = amount * pixelsPerRulerUnit(choice, 1.0, traditionalPoints_->isChecked(), 0);
            emit columnSizeChanged(columnWidthInches_, columnGutterInches_);
        });
    };
    columnField(tr("Width:"), QStringLiteral("preferencesColumnWidth"), &columnWidthInches_,
                columnWidth_, columnWidthUnit_);
    columnField(tr("Gutter:"), QStringLiteral("preferencesColumnGutter"), &columnGutterInches_,
                columnGutter_, columnGutterUnit_);
    layout->addWidget(columns, 1, 0);

    auto* resolutions = new QGroupBox(tr("New Document Preset Resolutions"), page);
    resolutions->setObjectName(QStringLiteral("preferencesNewDocumentPresetResolutions"));
    auto* resolutionsForm = new QFormLayout(resolutions);
    addPresetResolution(resolutionsForm, tr("Print Resolution:"),
                        QStringLiteral("preferencesPrintResolution"), stored.presetPrintPpi,
                        &Preferences::presetPrintPpi);
    addPresetResolution(resolutionsForm, tr("Screen Resolution:"),
                        QStringLiteral("preferencesScreenResolution"), stored.presetScreenPpi,
                        &Preferences::presetScreenPpi);
    layout->addWidget(resolutions, 0, 1);

    auto* pointSize = new QGroupBox(tr("Point/Pica Size"), page);
    auto* pointLayout = new QVBoxLayout(pointSize);
    postScriptPoints_ = new QRadioButton(tr("PostScript (72 points/inch)"), pointSize);
    postScriptPoints_->setObjectName(QStringLiteral("preferencesPostScriptPoints"));
    traditionalPoints_ = new QRadioButton(tr("Traditional (72.27 points/inch)"), pointSize);
    traditionalPoints_->setObjectName(QStringLiteral("preferencesTraditionalPoints"));
    postScriptPoints_->setChecked(true);
    pointLayout->addWidget(postScriptPoints_);
    pointLayout->addWidget(traditionalPoints_);
    layout->addWidget(pointSize, 1, 1);
    layout->setRowStretch(2, 1);

    connect(rulerUnit_, &QComboBox::activated, this,
            [this](int index) { emit rulerUnitChanged(index); });
    connect(traditionalPoints_, &QRadioButton::toggled, this, [this](bool on) {
        syncColumnSizeFields();
        emit traditionalPointsChanged(on);
    });
    syncColumnSizeFields();
    return page;
}

void PreferencesDialog::setRulerUnit(int unit)
{
    const QSignalBlocker block(rulerUnit_);
    rulerUnit_->setCurrentIndex(unit);
}

void PreferencesDialog::setTraditionalPoints(bool on)
{
    const QSignalBlocker blockTraditional(traditionalPoints_);
    const QSignalBlocker blockPostScript(postScriptPoints_);
    (on ? traditionalPoints_ : postScriptPoints_)->setChecked(true);
    syncColumnSizeFields();
}

void PreferencesDialog::setColumnSize(double widthInches, double gutterInches)
{
    columnWidthInches_ = widthInches;
    columnGutterInches_ = gutterInches;
    syncColumnSizeFields();
}

void PreferencesDialog::syncColumnSizeFields()
{
    const bool traditional = traditionalPoints_->isChecked();
    const auto sync = [traditional](QDoubleSpinBox* field, QComboBox* unit,
                                    double inches, double minInches) {
        const auto choice = RulerUnit(unit->currentData().toInt());
        const double inchesPerUnit = pixelsPerRulerUnit(choice, 1.0, traditional, 0);
        const QSignalBlocker blocked(field);
        field->setRange(minInches / inchesPerUnit, 100000.0 / inchesPerUnit);
        field->setValue(inches / inchesPerUnit);
    };
    sync(columnWidth_, columnWidthUnit_, columnWidthInches_, 0.0001);
    sync(columnGutter_, columnGutterUnit_, columnGutterInches_, 0.0);
}

QWidget* PreferencesDialog::buildGuidesPage()
{
    auto* page = new QWidget(this);
    page->setObjectName(QStringLiteral("preferencesGuidesPage"));
    auto* layout = new QVBoxLayout(page);
    const Preferences stored = loadPreferences();

    auto* guides = new QGroupBox(tr("Guides"), page);
    auto* guidesGrid = new QGridLayout(guides);
    guideColor_ = guideColorCombo(QStringLiteral("preferencesGuideColor"), guides);
    guideStyle_ = new QComboBox(guides);
    guideStyle_->setObjectName(QStringLiteral("preferencesGuideStyle"));
    guideStyle_->addItems({tr("Lines"), tr("Dashed Lines")});
    guideSwatch_ = swatch(QColor(), guides);
    guidesGrid->addWidget(new QLabel(tr("Color:"), guides), 0, 0, Qt::AlignRight);
    guidesGrid->addWidget(guideColor_, 0, 1);
    guidesGrid->addWidget(new QLabel(tr("Style:"), guides), 1, 0, Qt::AlignRight);
    guidesGrid->addWidget(guideStyle_, 1, 1);
    guidesGrid->setColumnStretch(2, 1);
    guidesGrid->addWidget(guideSwatch_, 0, 3, 2, 1);
    layout->addWidget(guides);

    auto* smart = new QGroupBox(tr("Smart Guides"), page);
    auto* smartGrid = new QGridLayout(smart);
    smartGrid->addWidget(new QLabel(tr("Color:"), smart), 0, 0, Qt::AlignRight);
    auto* smartSwatch = swatch(QColor(stored.smartGuideColor), smart);
    smartGrid->addWidget(overlayColorCombo(QStringLiteral("preferencesSmartGuideColor"),
                                           tr("Custom Smart Guide Color"), smart, smartSwatch,
                                           &Preferences::smartGuideColor),
                         0, 1);
    smartGrid->setColumnStretch(2, 1);
    smartGrid->addWidget(smartSwatch, 0, 3);
    layout->addWidget(smart);

    auto* grid = new QGroupBox(tr("Grid"), page);
    auto* gridGrid = new QGridLayout(grid);
    gridColor_ = guideColorCombo(QStringLiteral("preferencesGridColor"), grid);
    gridColor_->setCurrentIndex(7); // Light Gray
    gridColorValue_ = gridColor_->itemData(7).value<QColor>();
    gridStyle_ = new QComboBox(grid);
    gridStyle_->setObjectName(QStringLiteral("preferencesGridStyle"));
    gridStyle_->addItems({tr("Lines"), tr("Dashed Lines"), tr("Dots")});
    gridUnit_ = new QComboBox(grid);
    gridUnit_->setObjectName(QStringLiteral("preferencesGridUnit"));
    gridUnit_->addItems({tr("Pixels"), tr("Inches"), tr("Centimeters"), tr("Millimeters"),
                         tr("Points"), tr("Picas"), tr("Percent")});
    gridUnit_->setCurrentIndex(1);
    gridEvery_ = new QDoubleSpinBox(grid);
    gridEvery_->setObjectName(QStringLiteral("preferencesGridEvery"));
    gridEvery_->setRange(0.01, 10000.0);
    gridEvery_->setDecimals(2);
    gridEvery_->setValue(1.0);
    gridSubdivisions_ = new QSpinBox(grid);
    gridSubdivisions_->setObjectName(QStringLiteral("preferencesGridSubdivisions"));
    gridSubdivisions_->setRange(1, 100);
    gridSubdivisions_->setValue(4);
    auto* everyRow = new QHBoxLayout;
    everyRow->addWidget(gridEvery_);
    everyRow->addWidget(gridUnit_);
    gridGrid->addWidget(new QLabel(tr("Color:"), grid), 0, 0, Qt::AlignRight);
    gridGrid->addWidget(gridColor_, 0, 1);
    gridGrid->addWidget(new QLabel(tr("Style:"), grid), 1, 0, Qt::AlignRight);
    gridGrid->addWidget(gridStyle_, 1, 1);
    gridGrid->addWidget(new QLabel(tr("Gridline Every:"), grid), 2, 0, Qt::AlignRight);
    gridGrid->addLayout(everyRow, 2, 1);
    gridGrid->addWidget(new QLabel(tr("Subdivisions:"), grid), 3, 0, Qt::AlignRight);
    gridGrid->addWidget(gridSubdivisions_, 3, 1);
    gridGrid->setColumnStretch(2, 1);
    gridSwatch_ = swatch(QColor(192, 192, 192), grid);
    gridGrid->addWidget(gridSwatch_, 0, 3, 2, 1);
    const auto emitGrid = [this]() {
        if (gridSwatch_) {
            gridSwatch_->setColor(gridColorValue_);
        }
        emit gridSettingsChanged(gridColorValue_, gridStyle_->currentIndex(),
                                 gridUnit_->currentIndex(), gridEvery_->value(),
                                 gridSubdivisions_->value());
    };
    connect(gridColor_, &QComboBox::activated, this, [this, emitGrid](int index) {
        QColor color = gridColor_->itemData(index).value<QColor>();
        if (!color.isValid()) {
            color = QColorDialog::getColor(gridColorValue_, this, tr("Custom Grid Color"));
            if (!color.isValid()) {
                const int previous = gridColor_->findData(gridColorValue_);
                gridColor_->setCurrentIndex(previous >= 0 ? previous : gridColor_->count() - 1);
                return;
            }
        }
        gridColorValue_ = color;
        emitGrid();
    });
    connect(gridStyle_, &QComboBox::activated, this, [emitGrid](int) { emitGrid(); });
    connect(gridUnit_, &QComboBox::activated, this, [emitGrid](int) { emitGrid(); });
    connect(gridEvery_, &QDoubleSpinBox::valueChanged, this, [emitGrid](double) { emitGrid(); });
    connect(gridSubdivisions_, &QSpinBox::valueChanged, this, [emitGrid](int) { emitGrid(); });
    layout->addWidget(grid);

    auto* slices = new QGroupBox(tr("Slices"), page);
    auto* slicesRow = new QHBoxLayout(slices);
    auto* sliceSwatch = swatch(QColor(stored.sliceColor), slices);
    slicesRow->addWidget(new QLabel(tr("Line Color:"), slices));
    slicesRow->addWidget(overlayColorCombo(QStringLiteral("preferencesSliceColor"),
                                           tr("Custom Slice Color"), slices, sliceSwatch,
                                           &Preferences::sliceColor));
    addPaneCheckbox(QStringLiteral("showSliceNumbers"), tr("Show Slice Numbers"), slices,
                    &Preferences::showSliceNumbers);
    addPaneCheckbox(QStringLiteral("showSliceBadges"), tr("Show Slice Badges"), slices,
                    &Preferences::showSliceBadges);
    slicesRow->addStretch(1);
    slicesRow->addWidget(sliceSwatch);
    layout->addWidget(slices);
    layout->addStretch(1);

    setGuideAppearance(QColor(74, 255, 255), false);
    connect(guideColor_, &QComboBox::activated, this, [this](int index) {
        QColor color = guideColor_->itemData(index).value<QColor>();
        if (!color.isValid()) {
            color = QColorDialog::getColor(guideColorValue_, this, tr("Custom Guide Color"));
            if (!color.isValid()) {
                showGuideColor(guideColorValue_);
                return;
            }
        }
        showGuideColor(color);
        emit guideAppearanceChanged(color, guideStyle_->currentIndex() == 1);
    });
    connect(guideStyle_, &QComboBox::activated, this, [this](int index) {
        emit guideAppearanceChanged(guideColorValue_, index == 1);
    });
    return page;
}

void PreferencesDialog::showGuideColor(const QColor& color)
{
    guideColorValue_ = color;
    int index = guideColor_->count() - 1;
    for (int i = 0; i < guideColor_->count() - 1; ++i) {
        if (guideColor_->itemData(i).value<QColor>() == color) {
            index = i;
            break;
        }
    }
    const QSignalBlocker block(guideColor_);
    guideColor_->setCurrentIndex(index);
    guideSwatch_->setColor(color);
}

void PreferencesDialog::setGuideAppearance(const QColor& color, bool dashed)
{
    showGuideColor(color);
    const QSignalBlocker block(guideStyle_);
    guideStyle_->setCurrentIndex(dashed ? 1 : 0);
}

void PreferencesDialog::setGridSettings(const QColor& color, int style, int unit, double every,
                                        int subdivisions)
{
    const QSignalBlocker blockColor(gridColor_);
    const QSignalBlocker blockStyle(gridStyle_);
    const QSignalBlocker blockUnit(gridUnit_);
    const QSignalBlocker blockEvery(gridEvery_);
    const QSignalBlocker blockSubs(gridSubdivisions_);
    gridColorValue_ = color.isValid() ? color : QColor(192, 192, 192);
    const int index = gridColor_->findData(gridColorValue_);
    gridColor_->setCurrentIndex(index >= 0 ? index : gridColor_->count() - 1);
    gridStyle_->setCurrentIndex(qBound(0, style, 2));
    gridUnit_->setCurrentIndex(qBound(0, unit, 6));
    gridEvery_->setValue(every > 0.0 ? every : 1.0);
    gridSubdivisions_->setValue(qMax(1, subdivisions));
    if (gridSwatch_) {
        gridSwatch_->setColor(gridColorValue_);
    }
}

} // namespace pictura
