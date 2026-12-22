// The Type page of Preferences: Photoshop CS6's two-column layout with Type
// Options on the left and Choose Text Engine Options on the right.

#include "preferences_dialog.h"

#include <QtCore/QSignalBlocker>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QGroupBox>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QLabel>
#include <QtWidgets/QRadioButton>
#include <QtWidgets/QStyle>
#include <QtWidgets/QVBoxLayout>

namespace pictura {

QWidget* PreferencesDialog::buildTypePage()
{
    auto* page = new QWidget(this);
    page->setObjectName(QStringLiteral("preferencesTypePage"));
    auto* layout = new QHBoxLayout(page);
    layout->setSpacing(12);

    auto* typeOptions = new QGroupBox(tr("Type Options"), page);
    typeOptions->setObjectName(QStringLiteral("preferencesTypeOptionsGroup"));
    auto* typeLayout = new QVBoxLayout(typeOptions);
    makeCheckbox(QStringLiteral("useSmartQuotes"), tr("Use Smart Quotes"), typeOptions)
        ->setChecked(true);
    makeCheckbox(QStringLiteral("missingGlyphProtection"),
                 tr("Enable Missing Glyph Protection"), typeOptions)
        ->setChecked(true);
    makeCheckbox(QStringLiteral("showFontNamesInEnglish"),
                 tr("Show Font Names in English"), typeOptions);
    makeCheckbox(QStringLiteral("useEscKeyToCommit"),
                 tr("Use ESC key to commit text"), typeOptions);
    makeCheckbox(QStringLiteral("fillPlaceholderText"),
                 tr("Fill New Type Layers With Placeholder Text"), typeOptions)
        ->setChecked(true);
    typeLayout->addStretch(1);
    layout->addWidget(typeOptions, 1);

    auto* engines = new QGroupBox(tr("Choose Text Engine Options"), page);
    engines->setObjectName(QStringLiteral("preferencesTextEngineOptionsGroup"));
    auto* engineLayout = new QVBoxLayout(engines);
    eastAsianEngine_ = new QRadioButton(tr("East Asian"), engines);
    eastAsianEngine_->setObjectName(QStringLiteral("preferencesEastAsianTextEngine"));
    eastAsianEngine_->setAutoExclusive(false);
    middleEasternEngine_ = new QRadioButton(tr("Middle Eastern and South Asian"), engines);
    middleEasternEngine_->setObjectName(QStringLiteral("preferencesMiddleEasternTextEngine"));
    middleEasternEngine_->setAutoExclusive(false);
    engineLayout->addWidget(eastAsianEngine_);
    engineLayout->addWidget(middleEasternEngine_);
    connect(eastAsianEngine_, &QRadioButton::toggled, this, [this](bool on) {
        showAsianTextOptions_ = on;
        emit typeShowAsianOptionsChanged(on);
    });
    connect(middleEasternEngine_, &QRadioButton::toggled, this, [this](bool on) {
        middleEastern_ = on;
        emit typeMiddleEasternChanged(on);
    });

    auto* noteRow = new QWidget(engines);
    auto* noteLayout = new QHBoxLayout(noteRow);
    noteLayout->setContentsMargins(0, 8, 0, 0);
    auto* icon = new QLabel(noteRow);
    icon->setPixmap(style()->standardIcon(QStyle::SP_MessageBoxInformation).pixmap(16, 16));
    icon->setAlignment(Qt::AlignTop);
    auto* note = new QLabel(
        tr("Changes will take effect the next time you create a document."), noteRow);
    note->setObjectName(QStringLiteral("preferencesTextEngineNote"));
    note->setWordWrap(true);
    note->setTextFormat(Qt::PlainText);
    noteLayout->addWidget(icon, 0, Qt::AlignTop);
    noteLayout->addWidget(note, 1);
    engineLayout->addWidget(noteRow);
    engineLayout->addStretch(1);
    layout->addWidget(engines, 1);

    return page;
}

void PreferencesDialog::setTypeUseSmartQuotes(bool on)
{
    if (QCheckBox* box = checkbox(QStringLiteral("useSmartQuotes"))) {
        const QSignalBlocker block(box);
        box->setChecked(on);
    }
}

void PreferencesDialog::setTypeShowFontNamesInEnglish(bool on)
{
    if (QCheckBox* box = checkbox(QStringLiteral("showFontNamesInEnglish"))) {
        const QSignalBlocker block(box);
        box->setChecked(on);
    }
}

void PreferencesDialog::setTypeUseEscKeyToCommit(bool on)
{
    if (QCheckBox* box = checkbox(QStringLiteral("useEscKeyToCommit"))) {
        const QSignalBlocker block(box);
        box->setChecked(on);
    }
}

} // namespace pictura
