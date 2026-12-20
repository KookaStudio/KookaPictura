#include "save_for_web_dialog.h"
#include "preset_store.h"
#include <QtCore/QCoreApplication>

#include "api/engine_bridge.h"
#include "dialogs.h"
#include "save_for_web_color_table.h"

#include <QtCore/QEvent>
#include <QtCore/QFile>
#include <QtCore/QFileInfo>
#include "protected_output.h"
#include <QtCore/QSignalBlocker>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QDialogButtonBox>
#include <QtWidgets/QFileDialog>
#include <QtWidgets/QFormLayout>
#include <QtWidgets/QGridLayout>
#include <QtWidgets/QGroupBox>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QLabel>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QSpinBox>
#include <QtWidgets/QStackedWidget>
#include <QtWidgets/QTabBar>
#include <QtWidgets/QScrollArea>
#include <QtWidgets/QVBoxLayout>

#include <algorithm>
#include <array>
#include <cstddef>
#include <iterator>
#include <type_traits>
#include <utility>

namespace pictura {

namespace {

struct Remembered {
    bool valid = false;
    WebSettings settings;
    int metadataLevel = 0;
};

Remembered& remembered()
{
    static Remembered value;
    return value;
}

struct Preset {
    const char* name;
    int format;
    int colors;
    int dither;
    int quality;
};

constexpr Preset kPresets[] = {
    {"GIF 128 Dithered", SaveForWebDialog::Gif, 128, 1, 0},
    {"GIF 64 No Dither", SaveForWebDialog::Gif, 64, 0, 0},
    {"GIF 32 Dithered", SaveForWebDialog::Gif, 32, 1, 0},
    {"JPEG High", SaveForWebDialog::Jpeg, 0, 0, 60},
    {"JPEG Medium", SaveForWebDialog::Jpeg, 0, 0, 30},
    {"JPEG Low", SaveForWebDialog::Jpeg, 0, 0, 10},
    {"PNG-8 128 Dithered", SaveForWebDialog::Png8, 128, 1, 0},
    {"PNG-24", SaveForWebDialog::Png24, 0, 0, 0},
};

::rust::Slice<const std::uint8_t> bytesOf(const QByteArray& data)
{
    return {reinterpret_cast<const std::uint8_t*>(data.constData()),
            std::size_t(data.size())};
}

QByteArray fromRust(const ::rust::Vec<std::uint8_t>& data)
{
    return QByteArray(reinterpret_cast<const char*>(data.data()), qsizetype(data.size()));
}

} // namespace

SaveForWebDialog::SaveForWebDialog(const QImage& image, QWidget* parent)
    : SaveForWebDialog(image, WebMetadata{}, parent)
{
}

SaveForWebDialog::SaveForWebDialog(const QImage& image, WebMetadata metadata,
                                   QWidget* parent)
    : QDialog(parent)
    , original_(image.convertToFormat(QImage::Format_RGBA8888))
    , rawMetadata_(std::move(metadata))
{
    setObjectName(QStringLiteral("saveForWebDialog"));
    setWindowTitle(QCoreApplication::translate("PicturaUi", "Save for Web"));
    buildUi();
    setupPreviewJob();
    restore();
    refresh();
}

void SaveForWebDialog::buildUi()
{
    auto* root = new QVBoxLayout(this);
    auto* content = new QHBoxLayout;
    root->addLayout(content, 1);
    resize(1000, 690);

    auto* left = new QVBoxLayout;
    tabs_ = new QTabBar(this);
    tabs_->setObjectName(QStringLiteral("saveForWebTabs"));
    for (const char* tab : {"Original", "Optimized", "2-Up", "4-Up"}) {
        tabs_->addTab(QString::fromLatin1(tab));
    }
    tabs_->setCurrentIndex(1);
    left->addWidget(tabs_);

    buildPreviewPanes(left);
    buildSliceControls(left);
    content->addLayout(left, 1);

    auto* settingsContents = new QWidget(this);
    auto* settingsScroll = new QScrollArea(this);
    settingsScroll->setObjectName(QStringLiteral("saveForWebSettingsScroll"));
    settingsScroll->setFrameShape(QFrame::NoFrame);
    settingsScroll->setWidgetResizable(true);
    settingsScroll->setWidget(settingsContents);
    content->addWidget(settingsScroll);
    auto* right = new QVBoxLayout(settingsContents);
    right->setContentsMargins(0, 0, 0, 0);
    auto* top = new QFormLayout;
    preset_ = new QComboBox(this);
    preset_->setObjectName(QStringLiteral("saveForWebPreset"));
    preset_->addItem(QCoreApplication::translate("PicturaUi", "[Unnamed]"));
    for (const Preset& p : kPresets) {
        preset_->addItem(QString::fromLatin1(p.name));
    }
    format_ = new QComboBox(this);
    format_->setObjectName(QStringLiteral("saveForWebFormat"));
    format_->addItems({QStringLiteral("GIF"), QStringLiteral("JPEG"), QStringLiteral("PNG-8"),
                       QStringLiteral("PNG-24"), QStringLiteral("WBMP")});
    top->addRow(QCoreApplication::translate("PicturaUi", "Preset:"), preset_);
    top->addRow(QCoreApplication::translate("PicturaUi", "Format:"), format_);
    right->addLayout(top);

    settings_ = new QStackedWidget(this);
    auto* palette = new QWidget(settings_);
    auto* pf = new QFormLayout(palette);
    reduction_ = new QComboBox(palette);
    reduction_->setObjectName(QStringLiteral("saveForWebReduction"));
    reduction_->addItems({QStringLiteral("Perceptual"), QStringLiteral("Selective"),
                          QStringLiteral("Adaptive"), QStringLiteral("Restrictive"),
                          QStringLiteral("Black & White"), QStringLiteral("Grayscale")});
    colors_ = new QSpinBox(palette);
    colors_->setObjectName(QStringLiteral("saveForWebColors"));
    colors_->setRange(2, 256);
    dither_ = new QComboBox(palette);
    dither_->setObjectName(QStringLiteral("saveForWebDither"));
    dither_->addItems({QStringLiteral("No Dither"), QStringLiteral("Diffusion"),
                       QStringLiteral("Pattern"), QStringLiteral("Noise")});
    ditherAmount_ = new QSpinBox(palette);
    ditherAmount_->setObjectName(QStringLiteral("saveForWebDitherAmount"));
    ditherAmount_->setRange(0, 100);
    ditherAmount_->setSuffix(QStringLiteral("%"));
    webSnap_ = new QSpinBox(palette);
    webSnap_->setObjectName(QStringLiteral("saveForWebSnap"));
    webSnap_->setRange(0, 100);
    webSnap_->setSuffix(QStringLiteral("%"));
    transparency_ = new QCheckBox(QCoreApplication::translate("PicturaUi", "Transparency"), palette);
    transparency_->setObjectName(QStringLiteral("saveForWebTransparency"));
    interlaced_ = new QCheckBox(QCoreApplication::translate("PicturaUi", "Interlaced"), palette);
    interlaced_->setObjectName(QStringLiteral("saveForWebInterlaced"));
    matte_ = new QComboBox(palette);
    matte_->setObjectName(QStringLiteral("saveForWebMatte"));
    matte_->addItems({QStringLiteral("White"), QStringLiteral("Black")});
    pf->addRow(QCoreApplication::translate("PicturaUi", "Color Reduction:"), reduction_);
    pf->addRow(QCoreApplication::translate("PicturaUi", "Colors:"), colors_);
    pf->addRow(QCoreApplication::translate("PicturaUi", "Dither:"), dither_);
    pf->addRow(QCoreApplication::translate("PicturaUi", "Amount:"), ditherAmount_);
    pf->addRow(tr("Web Snap"), webSnap_);
    pf->addRow(transparency_);
    pf->addRow(QCoreApplication::translate("PicturaUi", "Matte:"), matte_);
    pf->addRow(interlaced_);
    settings_->addWidget(palette);

    auto* jpeg = new QWidget(settings_);
    auto* jf = new QFormLayout(jpeg);
    qualityPreset_ = new QComboBox(jpeg);
    qualityPreset_->setObjectName(QStringLiteral("saveForWebQualityPreset"));
    qualityPreset_->addItems({QStringLiteral("Low"), QStringLiteral("Medium"),
                              QStringLiteral("High"), QStringLiteral("Very High"),
                              QStringLiteral("Maximum")});
    quality_ = new QSpinBox(jpeg);
    quality_->setObjectName(QStringLiteral("saveForWebQuality"));
    quality_->setRange(0, 100);
    progressive_ = new QCheckBox(QCoreApplication::translate("PicturaUi", "Progressive"), jpeg);
    progressive_->setObjectName(QStringLiteral("saveForWebProgressive"));
    optimized_ = new QCheckBox(QCoreApplication::translate("PicturaUi", "Optimized"), jpeg);
    optimized_->setObjectName(QStringLiteral("saveForWebOptimizedJpeg"));
    jf->addRow(qualityPreset_);
    jf->addRow(QCoreApplication::translate("PicturaUi", "Quality:"), quality_);
    jf->addRow(optimized_);
    jf->addRow(progressive_);
    settings_->addWidget(jpeg);

    auto* png24 = new QWidget(settings_);
    auto* p24 = new QFormLayout(png24);
    pngTransparency_ = new QCheckBox(QCoreApplication::translate("PicturaUi", "Transparency"), png24);
    pngTransparency_->setObjectName(QStringLiteral("saveForWebPngTransparency"));
    p24->addRow(pngTransparency_);
    settings_->addWidget(png24);

    auto* wbmp = new QWidget(settings_);
    auto* wf = new QFormLayout(wbmp);
    wbmpDither_ = new QComboBox(wbmp);
    wbmpDither_->setObjectName(QStringLiteral("saveForWebWbmpDither"));
    wbmpDither_->addItems({QStringLiteral("No Dither"), QStringLiteral("Diffusion"),
                           QStringLiteral("Pattern"), QStringLiteral("Noise")});
    wbmpAmount_ = new QSpinBox(wbmp);
    wbmpAmount_->setObjectName(QStringLiteral("saveForWebWbmpAmount"));
    wbmpAmount_->setRange(0, 100);
    wbmpAmount_->setSuffix(QStringLiteral("%"));
    wf->addRow(QCoreApplication::translate("PicturaUi", "Dither:"), wbmpDither_);
    wf->addRow(QCoreApplication::translate("PicturaUi", "Amount:"), wbmpAmount_);
    settings_->addWidget(wbmp);
    right->addWidget(settings_);

    colorTable_ = new ColorTableWidget(this);
    right->addWidget(colorTable_);

    auto* sizeBox = new QGroupBox(QCoreApplication::translate("PicturaUi", "Image Size"), this);
    auto* sf = new QFormLayout(sizeBox);
    width_ = new QSpinBox(sizeBox);
    width_->setObjectName(QStringLiteral("saveForWebWidth"));
    height_ = new QSpinBox(sizeBox);
    height_->setObjectName(QStringLiteral("saveForWebHeight"));
    percent_ = new QSpinBox(sizeBox);
    percent_->setObjectName(QStringLiteral("saveForWebPercent"));
    for (QSpinBox* box : {width_, height_}) {
        box->setRange(1, 30000);
        box->setSuffix(QStringLiteral(" px"));
    }
    percent_->setRange(1, 1000);
    percent_->setSuffix(QStringLiteral("%"));
    width_->setValue(original_.width());
    height_->setValue(original_.height());
    percent_->setValue(100);
    constrain_ = new QCheckBox(QCoreApplication::translate("PicturaUi", "Constrain Proportions"), sizeBox);
    constrain_->setChecked(true);
    resample_ = new QComboBox(sizeBox);
    resample_->setObjectName(QStringLiteral("saveForWebResample"));
    resample_->addItems({QStringLiteral("Bicubic"), QStringLiteral("Nearest Neighbor")});
    sf->addRow(QCoreApplication::translate("PicturaUi", "W:"), width_);
    sf->addRow(QCoreApplication::translate("PicturaUi", "H:"), height_);
    sf->addRow(QCoreApplication::translate("PicturaUi", "Percent:"), percent_);
    sf->addRow(constrain_);
    sf->addRow(QCoreApplication::translate("PicturaUi", "Quality:"), resample_);
    right->addWidget(sizeBox);

    metadata_ = new QComboBox(this);
    metadata_->setObjectName(QStringLiteral("saveForWebMetadata"));
    metadata_->addItems({QStringLiteral("None"), QStringLiteral("Copyright"),
                         QStringLiteral("Copyright and Contact Info"),
                         QStringLiteral("All Except Camera Info"), QStringLiteral("All")});
    auto* metadataRow = new QFormLayout;
    metadataRow->addRow(QCoreApplication::translate("PicturaUi", "Metadata:"), metadata_);
    right->addLayout(metadataRow);
    repopulate_ = new QPushButton(QCoreApplication::translate("PicturaUi", "Repopulate Views"), this);
    repopulate_->setObjectName(QStringLiteral("saveForWebRepopulate"));
    right->addWidget(repopulate_);
    right->addStretch(1);

    auto* buttons = new QDialogButtonBox(this);
    QPushButton* save = buttons->addButton(QStringLiteral("Save..."),
                                           QDialogButtonBox::AcceptRole);
    save->setObjectName(QStringLiteral("saveForWebSave"));
    buttons->addButton(QDialogButtonBox::Cancel);
    QPushButton* doneButton =
        buttons->addButton(QStringLiteral("Done"), QDialogButtonBox::ActionRole);
    doneButton->setObjectName(QStringLiteral("saveForWebDone"));
    connect(buttons, &QDialogButtonBox::accepted, this, [this]() {
        remember();
        accept();
    });
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(doneButton, &QPushButton::clicked, this, [this]() {
        remember();
        done(QDialog::Rejected);
    });
    auto* outputSettings = new QPushButton(tr("Output Settings…"), this);
    outputSettings->setObjectName(QStringLiteral("saveForWebOutputSettings"));
    connect(outputSettings, &QPushButton::clicked, this, [this] {
        if (const auto edited = editWebOutputSettings(this, outputSettings_)) {
            outputSettings_ = *edited;
            rememberWebOutputSettings(outputSettings_);
        }
    });
    auto* footer = new QHBoxLayout;
    footer->addWidget(outputSettings);
    footer->addStretch();
    footer->addWidget(buttons);
    root->addLayout(footer);

    enum class PaletteUpdate { Keep, Requantize, Reset };
    const auto bindSetting = [this](auto* widget, auto signal, auto field,
                                    PaletteUpdate palette = PaletteUpdate::Keep) {
        using Value = std::decay_t<decltype(WebSettings{}.*field)>;
        connect(widget, signal, this, [this, field, palette](Value value) {
            editSelectedSettings(activePane_, [=](WebSettings& settings, const ExportSlice*) {
                settings.*field = value;
                if (palette != PaletteUpdate::Keep) {
                    settings.packed.clear();
                }
                if (palette == PaletteUpdate::Reset) {
                    settings.custom.clear();
                    settings.mappedTransparency = false;
                }
            });
            const QSignalBlocker block(preset_);
            preset_->setCurrentIndex(0);
            remember();
            refresh();
        });
    };
    bindSetting(format_, &QComboBox::currentIndexChanged, &WebSettings::format);
    bindSetting(reduction_, &QComboBox::currentIndexChanged, &WebSettings::reduction,
                PaletteUpdate::Reset);
    bindSetting(dither_, &QComboBox::currentIndexChanged, &WebSettings::dither,
                PaletteUpdate::Reset);
    bindSetting(colors_, &QSpinBox::valueChanged, &WebSettings::colors, PaletteUpdate::Reset);
    bindSetting(ditherAmount_, &QSpinBox::valueChanged, &WebSettings::ditherAmount,
                PaletteUpdate::Reset);
    bindSetting(webSnap_, &QSpinBox::valueChanged, &WebSettings::webSnap, PaletteUpdate::Requantize);
    bindSetting(transparency_, &QCheckBox::toggled, &WebSettings::transparency, PaletteUpdate::Reset);
    bindSetting(interlaced_, &QCheckBox::toggled, &WebSettings::interlaced);
    bindSetting(matte_, &QComboBox::currentIndexChanged, &WebSettings::matte,
                PaletteUpdate::Requantize);
    bindSetting(quality_, &QSpinBox::valueChanged, &WebSettings::quality);
    bindSetting(progressive_, &QCheckBox::toggled, &WebSettings::progressive);
    bindSetting(optimized_, &QCheckBox::toggled, &WebSettings::optimizedJpeg);
    bindSetting(pngTransparency_, &QCheckBox::toggled, &WebSettings::pngTransparency);
    bindSetting(wbmpDither_, &QComboBox::currentIndexChanged, &WebSettings::wbmpDither);
    bindSetting(wbmpAmount_, &QSpinBox::valueChanged, &WebSettings::wbmpAmount);
    connect(resample_, &QComboBox::currentIndexChanged, this, [this] {
        for (auto& pane : panes_) {
            pane.packed.clear();
        }
        for (auto& options : slicePanes_) {
            for (auto& settings : options) {
                settings.packed.clear();
            }
        }
        refresh();
    });
    connect(tabs_, &QTabBar::currentChanged, this, [this]() {
        if (tabs_->currentIndex() != 3 && activePane_ != 1) {
            activePane_ = 1;
            applySettingsToWidgets(currentSettings(1));
        }
        refresh();
    });
    connect(preset_, &QComboBox::currentIndexChanged, this,
            [this](int index) { applyPreset(index); });
    connect(qualityPreset_, &QComboBox::currentIndexChanged, this,
            [this](int index) { quality_->setValue(std::array{10, 30, 60, 80, 100}[index]); });
    connect(metadata_, &QComboBox::currentIndexChanged, this, [this]() {
        storeMetadataLevel();
        remember();
        refresh();
    });
    connect(repopulate_, &QPushButton::clicked, this, [this]() { repopulate(); });
    connect(width_, &QSpinBox::valueChanged, this, [this](int w) {
        if (constrain_->isChecked()) {
            const QSignalBlocker blockH(height_);
            const QSignalBlocker blockP(percent_);
            height_->setValue(qMax(1, qRound(double(w) * original_.height() / original_.width())));
            percent_->setValue(qRound(100.0 * w / original_.width()));
        }
        refresh();
    });
    connect(height_, &QSpinBox::valueChanged, this, [this](int h) {
        if (constrain_->isChecked()) {
            const QSignalBlocker blockW(width_);
            const QSignalBlocker blockP(percent_);
            width_->setValue(qMax(1, qRound(double(h) * original_.width() / original_.height())));
            percent_->setValue(qRound(100.0 * h / original_.height()));
        }
        refresh();
    });
    connect(percent_, &QSpinBox::valueChanged, this, [this](int p) {
        const QSignalBlocker blockW(width_);
        const QSignalBlocker blockH(height_);
        width_->setValue(qMax(1, qRound(original_.width() * p / 100.0)));
        height_->setValue(qMax(1, qRound(original_.height() * p / 100.0)));
        refresh();
    });
    connect(colorTable_, &ColorTableWidget::colorEdited, this, &SaveForWebDialog::onColorEdited);
    connect(colorTable_, &ColorTableWidget::addRequested, this,
            [this](QRgb color) { onAddColor(color); });
    connect(colorTable_, &ColorTableWidget::deleteRequested, this,
            [this](int index) { onDeleteColor(index); });
    connect(colorTable_, &ColorTableWidget::sortRequested, this,
            [this](int sort) { onSortColors(sort); });
    connect(colorTable_, &ColorTableWidget::transparencyRequested, this,
            [this](int index, bool transparent) { onTransparency(index, transparent); });
    connect(colorTable_, &ColorTableWidget::loadRequested, this,
            [this]() { onLoadColorTable(); });
    connect(colorTable_, &ColorTableWidget::saveRequested, this,
            [this]() { onSaveColorTable(); });
}

void SaveForWebDialog::applyPreset(int index)
{
    if (index <= 0 || index > int(std::size(kPresets))) {
        return;
    }
    const Preset& p = kPresets[index - 1];
    const QList<QWidget*> fields = {format_, colors_, dither_, quality_};
    for (QWidget* w : fields) {
        w->blockSignals(true);
    }
    format_->setCurrentIndex(p.format);
    if (p.colors > 0) {
        colors_->setValue(p.colors);
        dither_->setCurrentIndex(p.dither);
    }
    if (p.quality > 0) {
        quality_->setValue(p.quality);
    }
    for (QWidget* w : fields) {
        w->blockSignals(false);
    }
    WebSettings settings = currentSettings(activePane_);
    settings.format = p.format;
    if (p.colors > 0) {
        settings.colors = p.colors;
        settings.dither = p.dither;
    }
    if (p.quality > 0) {
        settings.quality = p.quality;
    }
    settings.custom.clear();
    settings.packed.clear();
    settings.mappedTransparency = false;
    copySettingsToSelection(activePane_, settings);
    remember();
    refresh();
}

void SaveForWebDialog::storeMetadataLevel()
{
    metadataLevel_ = metadata_->currentIndex();
}

void SaveForWebDialog::applySettingsToWidgets(const WebSettings& settings)
{
    const QList<QWidget*> fields = findChildren<QWidget*>();
    for (QWidget* w : fields) {
        w->blockSignals(true);
    }
    format_->setCurrentIndex(settings.format);
    reduction_->setCurrentIndex(settings.reduction);
    colors_->setValue(settings.colors);
    dither_->setCurrentIndex(settings.dither);
    ditherAmount_->setValue(settings.ditherAmount);
    webSnap_->setValue(settings.webSnap);
    transparency_->setChecked(settings.transparency);
    interlaced_->setChecked(settings.interlaced);
    matte_->setCurrentIndex(settings.matte);
    quality_->setValue(settings.quality);
    qualityPreset_->setCurrentIndex(settings.quality >= 60 ? 2 : settings.quality >= 30 ? 1 : 0);
    progressive_->setChecked(settings.progressive);
    optimized_->setChecked(settings.optimizedJpeg);
    pngTransparency_->setChecked(settings.pngTransparency);
    wbmpDither_->setCurrentIndex(settings.wbmpDither);
    wbmpAmount_->setValue(settings.wbmpAmount);
    const int page = std::array{0, 1, 0, 2, 3}[qBound(0, settings.format, 4)];
    settings_->setCurrentIndex(page);
    for (QWidget* w : fields) {
        w->blockSignals(false);
    }
}

void SaveForWebDialog::remember() const
{
    Remembered& r = remembered();
    const int pane = activePane_ == 0 ? 1 : activePane_;
    r.valid = true;
    r.settings = panes_[pane];
    r.metadataLevel = metadataLevel_;
}

void SaveForWebDialog::restore()
{
    const Remembered r = remembered();
    WebSettings base;
    if (r.valid) {
        base = r.settings;
    } else {
        base.format = Gif;
        base.reduction = 1;
        base.colors = 128;
        base.dither = 1;
        base.ditherAmount = 88;
        base.transparency = true;
        base.quality = 60;
        base.optimizedJpeg = true;
        base.pngTransparency = true;
        base.wbmpDither = 1;
        base.wbmpAmount = 88;
    }
    base.packed.clear();
    base.packedWidth = 0;
    base.packedHeight = 0;
    panes_[0] = base;
    panes_[1] = base;
    panes_[2] = loweredSettings(base, 1);
    panes_[3] = loweredSettings(base, 2);
    activePane_ = 1;
    metadataLevel_ = r.valid ? r.metadataLevel : 0;
    {
        const QSignalBlocker block(metadata_);
        metadata_->setCurrentIndex(metadataLevel_);
    }
    applySettingsToWidgets(base);
    {
        const QSignalBlocker block(preset_);
        preset_->setCurrentIndex(r.valid ? 0 : 1);
    }
}

QImage SaveForWebDialog::sized() const
{
    if (width_->value() == original_.width() && height_->value() == original_.height()) {
        return original_;
    }
    return original_
        .scaled(width_->value(), height_->value(), Qt::IgnoreAspectRatio,
                resample_->currentIndex() == 0 ? Qt::SmoothTransformation
                                               : Qt::FastTransformation)
        .convertToFormat(QImage::Format_RGBA8888);
}

WebSettings SaveForWebDialog::previewSettings(int pane) const
{
    WebSettings options = currentSettings(pane);
    if (options.packedSource != optimizationBounds(QSize(width_->value(), height_->value()))) {
        options.packed.clear();
    }
    return options;
}

QByteArray SaveForWebDialog::encodedForPane(int pane) const
{
    const QImage image = optimizationImage();
    const WebSettings options = previewSettings(pane);
    return embedWebMetadata(encodeWebImage(image, options), webSuffix(options),
                            rawMetadata_, metadataLevel_);
}

QByteArray SaveForWebDialog::encoded() const
{
    return encodedForPane(activePane_);
}

bool SaveForWebDialog::historyLogOmitted() const
{
    return web_history_omitted(suffix(), rawMetadata_, metadataLevel_);
}

QString SaveForWebDialog::suffix() const
{
    return webSuffix(currentSettings(activePane_));
}

QString SaveForWebDialog::formatName(int format) const
{
    switch (format) {
    case Jpeg:
        return QStringLiteral("JPEG");
    case Png8:
        return QStringLiteral("PNG-8");
    case Png24:
        return QStringLiteral("PNG-24");
    case Wbmp:
        return QStringLiteral("WBMP");
    default:
        return QStringLiteral("GIF");
    }
}

void SaveForWebDialog::refresh()
{
    const int tab = tabs_->currentIndex();
    refreshPreview();
    {
        const QSignalBlocker block(settings_);
        settings_->setCurrentIndex(
            std::array{0, 1, 0, 2, 3}[qBound(0, currentSettings(activePane_).format, 4)]);
    }
    interlaced_->setEnabled(currentSettings(activePane_).format == Gif);
    const bool table = currentSettings(activePane_).format == Gif || currentSettings(activePane_).format == Png8;
    colorTable_->setVisible(table);
    repopulate_->setEnabled(tab == 3);
    const auto keys = selectedKeys();
    link_->setEnabled(table && keys.size() > 1);
    unlink_->setEnabled(std::any_of(keys.cbegin(), keys.cend(), [this](int key) {
        return linked_.contains(key);
    }));
    unlinkAll_->setEnabled(!linked_.isEmpty());
}

void SaveForWebDialog::setActivePane(int pane)
{
    if (pane <= 0 || pane >= 4 || pane == activePane_) {
        return;
    }
    activePane_ = pane;
    applySettingsToWidgets(currentSettings(pane));
    refresh();
}

void SaveForWebDialog::repopulate()
{
    const int active = activePane_ == 0 ? 1 : activePane_;
    const WebSettings base = currentSettings(active);
    for (int pane = 1; pane < 4; ++pane) {
        copySettingsToSelection(pane, pane == active ? base : loweredSettings(base, pane));
    }
    applySettingsToWidgets(currentSettings(activePane_));
    refresh();
}

void SaveForWebDialog::editPalettes(
    const std::function<bool(QByteArray&, WebSettings&, QSize)>& edit)
{
    const QImage full = sized();
    editSelectedSettings(activePane_, [&](WebSettings& settings, const ExportSlice* slice) {
        if (settings.format != Gif && settings.format != Png8) {
            return;
        }
        QRect bounds = slice ? scaledSlice(*slice, full.size()) : full.rect();
        if (bounds.isEmpty()) {
            bounds = full.rect();
        }
        const QImage image = bounds == full.rect() ? full : full.copy(bounds);
        WebSettings source = settings;
        if (source.packedSource != bounds) {
            source.packed.clear();
        }
        QByteArray packed = quantizeWebImage(image, source);
        if (packed.isEmpty() || !edit(packed, settings, image.size())) {
            return;
        }
        settings.custom = paletteFromPacked(packed);
        settings.locked.clear();
        settings.packed = std::move(packed);
        settings.packedWidth = image.width();
        settings.packedHeight = image.height();
        settings.packedSource = bounds;
        settings.packedRevision = ++nextPaletteRevision_;
    });
    refresh();
}

void SaveForWebDialog::onColorEdited(int index, QRgb color)
{
    editPalettes([=](QByteArray& packed, WebSettings&, QSize) {
        const auto palette = paletteFromPacked(packed);
        if (index < 0 || index >= palette.size()) {
            return false;
        }
        const int at = 2 + index * 4;
        packed[at] = char(qRed(color));
        packed[at + 1] = char(qGreen(color));
        packed[at + 2] = char(qBlue(color));
        return true;
    });
}

void SaveForWebDialog::onAddColor(QRgb color)
{
    editSelectedSettings(activePane_, [=](WebSettings& settings, const ExportSlice*) {
        if ((settings.format == Gif || settings.format == Png8) && settings.locked.size() < 256) {
            settings.locked.append(color);
            settings.custom.clear();
            settings.packed.clear();
            settings.mappedTransparency = false;
        }
    });
    refresh();
}

void SaveForWebDialog::onDeleteColor(int index)
{
    if (index < 0 || index >= colorTable_->colors().size()) {
        return;
    }
    editPalettes([=](QByteArray& packed, WebSettings&, QSize size) {
        packed = fromRust(web_palette_delete(bytesOf(packed), size.width(), size.height(), index));
        return !packed.isEmpty();
    });
}

void SaveForWebDialog::onSortColors(int sort)
{
    editPalettes([=](QByteArray& packed, WebSettings&, QSize size) {
        packed = fromRust(web_palette_sort(bytesOf(packed), size.width(), size.height(), sort));
        return !packed.isEmpty();
    });
}

void SaveForWebDialog::onTransparency(int index, bool transparent)
{
    editPalettes([=](QByteArray& packed, WebSettings& settings, QSize) {
        const auto palette = paletteFromPacked(packed);
        if (index < 0 || index >= palette.size()) {
            return false;
        }
        if (transparent) {
            for (int i = 0; i < palette.size(); ++i) {
                packed[2 + i * 4 + 3] = char(i == index ? 0 : 255);
            }
        } else {
            packed[2 + index * 4 + 3] = char(255);
        }
        settings.mappedTransparency = transparent;
        return true;
    });
}

void SaveForWebDialog::onLoadColorTable()
{
    const QString path = QFileDialog::getOpenFileName(
        this, QStringLiteral("Load Color Table"), defaultFileDialogDirectory(),
        QStringLiteral("Adobe Color Table (*.act);;Adobe Color Swatches (*.aco)"));
    if (!path.isEmpty()) {
        loadColorTableForTest(path);
    }
}

void SaveForWebDialog::onSaveColorTable()
{
    const QString path = QFileDialog::getSaveFileName(
        this, QStringLiteral("Save Color Table"), defaultFileDialogDirectory(),
        QStringLiteral("Adobe Color Table (*.act);;Adobe Color Swatches (*.aco)"));
    if (!path.isEmpty()) {
        saveColorTableForTest(path);
    }
}

bool SaveForWebDialog::saveTo(const QString& path) const
{
    const QByteArray data = encoded();
    pictura::ProtectedOutput file(path);
    return !data.isEmpty() && file.open(QIODevice::WriteOnly)
        && file.write(data) == data.size() && file.commit();
}

WebSettings SaveForWebDialog::paneSettingsForTest(int pane) const
{
    return pane >= 0 && pane < 4 ? panes_[pane] : WebSettings{};
}

QVector<QRgb> SaveForWebDialog::colorTableForTest() const
{
    return colorTable_->colors();
}

void SaveForWebDialog::editSwatchForTest(int index, const QColor& color)
{
    colorTable_->selectIndex(index);
    colorTable_->editSelected(color);
}

void SaveForWebDialog::deleteSwatchForTest(int index)
{
    onDeleteColor(index);
}

void SaveForWebDialog::mapSwatchForTest(int index, bool transparent)
{
    onTransparency(index, transparent);
}

void SaveForWebDialog::sortSwatchesForTest(int sort)
{
    onSortColors(sort);
}

void SaveForWebDialog::addSwatchForTest(const QColor& color)
{
    onAddColor(color.rgba());
}

bool SaveForWebDialog::saveColorTableForTest(const QString& path) const
{
    const QVector<QRgb> colors = colorTable_->colors();
    if (colors.isEmpty() || colors.size() > 256) {
        return false;
    }
    if (QFileInfo(path).suffix().compare(QStringLiteral("aco"), Qt::CaseInsensitive) == 0) {
        PresetRows rows;
        for (int i = 0; i < colors.size(); ++i) {
            const QRgb rgb = colors[i];
            rows.append(makeSwatchPreset(tr("Color %1").arg(i + 1),
                                         QColor(qRed(rgb), qGreen(rgb), qBlue(rgb))));
        }
        return savePresetFile(path, PresetType::Swatches, rows);
    }
    QByteArray packed;
    packed.append(char((colors.size() >> 8) & 0xff));
    packed.append(char(colors.size() & 0xff));
    int clear = -1;
    for (int i = 0; i < colors.size(); ++i) {
        const QRgb color = colors[i];
        packed.append(char(qRed(color)));
        packed.append(char(qGreen(color)));
        packed.append(char(qBlue(color)));
        packed.append(char(qAlpha(color)));
        if (clear < 0 && qAlpha(color) == 0) {
            clear = i;
        }
    }
    packed.append(char(0));
    packed.append(char(0));
    if (clear >= 0) {
        const int value = clear + 1;
        packed[packed.size() - 2] = char((value >> 8) & 0xff);
        packed[packed.size() - 1] = char(value & 0xff);
    }
    const QByteArray data = fromRust(web_act_encode(bytesOf(packed)));
    if (data.isEmpty()) {
        return false;
    }
    pictura::ProtectedOutput file(path);
    return file.open(QIODevice::WriteOnly) && file.write(data) == data.size() && file.commit();
}

bool SaveForWebDialog::loadColorTableForTest(const QString& path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly) || file.size() > 1024 * 1024) {
        return false;
    }
    const QByteArray data = file.readAll();
    QVector<QRgb> colors;
    if (QFileInfo(path).suffix().compare(QStringLiteral("aco"), Qt::CaseInsensitive) == 0) {
        const auto report = readPresetLibrary(PresetType::Swatches, QStringLiteral("aco"), data);
        if (!report.ok || report.rows.isEmpty() || report.rows.size() > 256) {
            return false;
        }
        for (const PresetRow& row : report.rows) {
            colors.append(row.color.rgb());
        }
    } else {
        const QByteArray packed = fromRust(web_act_parse(bytesOf(data)));
        if (packed.size() < 4) {
            return false;
        }
        colors = paletteFromPacked(packed);
    }
    editSelectedSettings(activePane_, [&](WebSettings& settings, const ExportSlice*) {
        if (settings.format == Gif || settings.format == Png8) {
            settings.custom = colors;
            settings.locked.clear();
            settings.packed.clear();
            settings.mappedTransparency = true;
        }
    });
    refresh();
    return true;
}


} // namespace pictura

#include "moc_save_for_web_dialog.cpp"
