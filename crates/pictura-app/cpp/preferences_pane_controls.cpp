// PreferencesDialog controls that store their own field: the General, Interface
// and File Handling settings a window reads back in applyPaneSettings().

#include "preferences_dialog.h"

#include "color_picker_dialog.h"
#include "preferences.h"

#include <QtCore/QSignalBlocker>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QFormLayout>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QLabel>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QSpinBox>
#include <QtWidgets/QVBoxLayout>

namespace pictura {

void PreferencesDialog::storePaneSetting(const std::function<void(Preferences&)>& edit)
{
    const auto before = loadPreferences();
    auto after = before;
    edit(after);
    // A failed write stays pending in the store, so the setting still applies.
    savePreferences(before, after);
    emit paneSettingsChanged();
}

QCheckBox* PreferencesDialog::addPaneCheckbox(const QString& key, const QString& label,
                                              QWidget* page, bool Preferences::*field)
{
    auto* box = makeCheckbox(key, label, page);
    box->setChecked(loadPreferences().*field);
    connect(box, &QCheckBox::toggled, this, [this, field](bool on) {
        storePaneSetting([field, on](Preferences& prefs) { prefs.*field = on; });
    });
    return box;
}

void PreferencesDialog::addGeneralCheckboxes(QWidget* page)
{
    addPaneCheckbox(QStringLiteral("zoomWithScrollWheel"), tr("Zoom With Scroll Wheel"), page,
                    &Preferences::zoomWithScrollWheel);
    addPaneCheckbox(QStringLiteral("zoomClickedPointToCenter"),
                    tr("Zoom Clicked Point To Center"), page,
                    &Preferences::zoomClickedPointToCenter);
    addPaneCheckbox(QStringLiteral("exportClipboard"), tr("Export Clipboard"), page,
                    &Preferences::exportClipboard);
    addPaneCheckbox(QStringLiteral("beepWhenDone"), tr("Beep When Done"), page,
                    &Preferences::beepWhenDone);
    addPaneCheckbox(QStringLiteral("dynamicColorSliders"), tr("Dynamic Color Sliders"), page,
                    &Preferences::dynamicColorSliders);
    addPaneCheckbox(QStringLiteral("autoUpdateDocuments"), tr("Auto-Update Open Documents"), page,
                    &Preferences::autoUpdateDocuments);
    addPaneCheckbox(QStringLiteral("resizeImageDuringPlace"), tr("Resize Image During Place"), page,
                    &Preferences::resizeImageDuringPlace);
    addPaneCheckbox(QStringLiteral("placeRasterAsSmartObject"),
                    tr("Place Or Drag Raster Images As Smart Objects"), page,
                    &Preferences::placeRasterAsSmartObject);
    addPaneCheckbox(QStringLiteral("snapToPixelGrid"),
                    tr("Snap Vector Tools And Transforms To Pixel Grid"), page,
                    &Preferences::snapToPixelGrid);
}

bool PreferencesDialog::warningsSuppressed(const Preferences& prefs)
{
    return !(prefs.confirmLiveShapeToPath && prefs.confirmDeleteVectorMask
             && prefs.showFullScreenMessage && prefs.showSmartFilterEditMessage);
}

void PreferencesDialog::addWarningReset(QFormLayout* form, QWidget* page)
{
    resetWarnings_ = new QPushButton(tr("Reset All Warning Dialogs"), page);
    resetWarnings_->setObjectName(QStringLiteral("preferencesResetWarnings"));
    resetWarnings_->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    form->addRow(resetWarnings_);
    connect(resetWarnings_, &QPushButton::clicked, this, [this] {
        storePaneSetting([](Preferences& prefs) {
            prefs.confirmLiveShapeToPath = true;
            prefs.confirmDeleteVectorMask = true;
            prefs.showFullScreenMessage = true;
            prefs.showSmartFilterEditMessage = true;
        });
        resetWarnings_->setEnabled(false);
    });
}

void PreferencesDialog::addCanvasColor(QFormLayout* form, const QString& label,
                                       const QString& name, QString Preferences::*field)
{
    auto* combo = new QComboBox(form->parentWidget());
    combo->setObjectName(name);
    combo->addItem(tr("Default"), QString());
    combo->addItem(tr("Black"), QStringLiteral("#000000"));
    combo->addItem(tr("Dark Gray"), QStringLiteral("#525252"));
    combo->addItem(tr("Medium Gray"), QStringLiteral("#808080"));
    combo->addItem(tr("Light Gray"), QStringLiteral("#c0c0c0"));
    combo->addItem(tr("Custom…"));
    form->addRow(label, combo);
    const auto show = [combo, field] {
        const int index = combo->findData(loadPreferences().*field);
        combo->setCurrentIndex(index >= 0 ? index : combo->count() - 1);
    };
    show();
    connect(combo, &QComboBox::activated, this, [this, combo, label, field, show](int index) {
        QString color = combo->itemData(index).toString();
        if (index == combo->count() - 1) {
            const QColor stored(loadPreferences().*field);
            const QColor picked = ColorPickerDialog::getColor(
                stored.isValid() ? stored : QColor(128, 128, 128), this, label);
            if (!picked.isValid()) {
                show();
                return;
            }
            color = picked.name();
        }
        storePaneSetting([field, color](Preferences& prefs) { prefs.*field = color; });
        show();
    });
}

void PreferencesDialog::addInterfaceControls(QFormLayout* form, QWidget* page)
{
    addCanvasColor(form, tr("Standard Screen Mode Color"),
                   QStringLiteral("preferencesCanvasStandard"),
                   &Preferences::canvasColorStandard);
    addCanvasColor(form, tr("Full Screen With Menu Bar Color"),
                   QStringLiteral("preferencesCanvasFullScreenMenus"),
                   &Preferences::canvasColorFullScreenMenus);
    addCanvasColor(form, tr("Full Screen Color"), QStringLiteral("preferencesCanvasFullScreen"),
                   &Preferences::canvasColorFullScreen);

    auto* values = new QComboBox(page);
    values->setObjectName(QStringLiteral("preferencesTransformationValues"));
    values->addItems({tr("Never"), tr("Top Left"), tr("Top Right"), tr("Bottom Left"),
                      tr("Bottom Right")});
    values->setCurrentIndex(loadPreferences().transformationValues);
    form->addRow(tr("Show Transformation Values"), values);
    connect(values, &QComboBox::currentIndexChanged, this, [this](int index) {
        storePaneSetting([index](Preferences& prefs) { prefs.transformationValues = index; });
    });
    addPaneCheckbox(QStringLiteral("showToolTips"), tr("Show Tool Tips"), page,
                    &Preferences::showToolTips);
    addPaneCheckbox(QStringLiteral("textDropShadows"), tr("Enable Text Drop Shadows"), page,
                    &Preferences::textDropShadows);
}

void PreferencesDialog::addFileHandlingControls(QVBoxLayout* layout, QWidget* page)
{
    addPaneCheckbox(QStringLiteral("saveAsToOriginalFolder"), tr("Save As To Original Folder"),
                    page, &Preferences::saveAsToOriginalFolder);
    auto* previewRow = new QHBoxLayout;
    auto* previewLabel = new QLabel(tr("Image Previews:"), page);
    auto* previews = new QComboBox(page);
    previews->setObjectName(QStringLiteral("preferencesImagePreviews"));
    previews->addItems({tr("Never Save"), tr("Always Save"), tr("Ask When Saving")});
    previews->setCurrentIndex(loadPreferences().imagePreviews);
    previewLabel->setBuddy(previews);
    previewRow->addWidget(previewLabel);
    previewRow->addWidget(previews);
    previewRow->addStretch();
    layout->addLayout(previewRow);
    connect(previews, &QComboBox::currentIndexChanged, this, [this](int index) {
        storePaneSetting([index](Preferences& prefs) { prefs.imagePreviews = index; });
    });
    auto* caseRow = new QHBoxLayout;
    auto* caseLabel = new QLabel(tr("File Extension:"), page);
    auto* extension = new QComboBox(page);
    extension->setObjectName(QStringLiteral("preferencesFileExtension"));
    extension->addItems({tr("Use Lower Case"), tr("Use Upper Case")});
    extension->setCurrentIndex(loadPreferences().upperCaseExtension ? 1 : 0);
    caseLabel->setBuddy(extension);
    caseRow->addWidget(caseLabel);
    caseRow->addWidget(extension);
    caseRow->addStretch();
    layout->addLayout(caseRow);
    connect(extension, &QComboBox::currentIndexChanged, this, [this](int index) {
        storePaneSetting([index](Preferences& prefs) { prefs.upperCaseExtension = index == 1; });
    });
    auto* row = new QHBoxLayout;
    auto* label = new QLabel(tr("Recent File List Contains:"), page);
    auto* count = new QSpinBox(page);
    count->setObjectName(QStringLiteral("preferencesRecentFileCount"));
    count->setRange(0, 100);
    // Lowering the length drops entries, so wait for the finished number.
    count->setKeyboardTracking(false);
    count->setSuffix(tr(" files"));
    count->setValue(loadPreferences().recentFileCount);
    label->setBuddy(count);
    row->addWidget(label);
    row->addWidget(count);
    row->addStretch();
    layout->addLayout(row);
    connect(count, &QSpinBox::valueChanged, this, [this](int files) {
        storePaneSetting([files](Preferences& prefs) { prefs.recentFileCount = files; });
    });
}

} // namespace pictura
