#include "reduce_noise_dialog.h"
#include <QtCore/QCoreApplication>
#include "dialogs.h"
#include "filter_param_controls.h"

#include <QtCore/QSignalBlocker>
#include <QtCore/QTimer>
#include <QtGui/QPixmap>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QLabel>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QTabWidget>
#include <QtWidgets/QVBoxLayout>

#include "api/filters_bridge.h"

namespace pictura {

namespace {

const int kPadSize = 250;

const QStringList kChannelKeys = {
    QStringLiteral("red_strength"), QStringLiteral("red_preserve_details"),
    QStringLiteral("green_strength"), QStringLiteral("green_preserve_details"),
    QStringLiteral("blue_strength"), QStringLiteral("blue_preserve_details"),
};

QList<double> channelValues(const FilterCommandSpec& spec, const QList<double>& values = {})
{
    QList<double> result;
    for (const auto& key : kChannelKeys) {
        result.append(values.isEmpty() ? spec.params.at(spec.controlIndex(key)).value
                                       : values.at(spec.slot(key)));
    }
    return result;
}

} // namespace

bool ReduceNoiseDialog::hasOriginalDocument() const
{
    return view_ && view_->has_document() && view_->document_generation() == documentGeneration_;
}

ReduceNoiseDialog::ReduceNoiseDialog(PictureView* view, const FilterCommandSpec& spec,
                                     QWidget* parent, const FilterPreviewView& previewView)
    : QDialog(parent), view_(view), documentGeneration_(view ? view->document_generation() : 0), spec_(spec)
{
    setWindowTitle(spec.label);

    basic_ = new FilterParamControls(spec_.params.sliced(0, spec_.controlIndex(QStringLiteral("advanced"))), this);
    // The channel selector reuses the same two sliders for each channel.
    QList<FilterParamSpec> advParams;
    advParams.append(spec_.params.at(spec_.controlIndex(QStringLiteral("red_strength"))));
    advParams.append(spec_.params.at(spec_.controlIndex(QStringLiteral("red_preserve_details"))));
    advParams.first().label = QStringLiteral("Strength:");
    advParams.last().label = QStringLiteral("Preserve Details:");
    advanced_ = new FilterParamControls(advParams, this);
    perChannel_ = channelValues(spec_);

    if (view_ && view_->has_document()) {
        const QImage image = documentPreviewImage(view_, kPadSize);
        if (!image.isNull()) {
            proxy_ = image.scaled(kPadSize, kPadSize, Qt::KeepAspectRatio, Qt::SmoothTransformation)
                         .convertToFormat(QImage::Format_RGBA8888);
            for (int y = 0; y < proxy_.height(); ++y) {
                proxyRgba_.append(reinterpret_cast<const char*>(proxy_.constScanLine(y)),
                                  proxy_.width() * 4);
            }
        }
    }

    pad_ = new QLabel(this);
    pad_->setObjectName(QStringLiteral("reduceNoisePad"));
    pad_->setFixedSize(kPadSize, kPadSize);
    pad_->setAlignment(Qt::AlignCenter);

    channel_ = new QComboBox(this);
    channel_->setObjectName(QStringLiteral("reduceNoiseChannel"));
    channel_->addItems({QStringLiteral("Red"), QStringLiteral("Green"), QStringLiteral("Blue")});

    tabs_ = new QTabWidget(this);
    tabs_->setObjectName(QStringLiteral("reduceNoiseTabs"));
    auto* basicPage = new QWidget(tabs_);
    auto* basicLayout = new QVBoxLayout(basicPage);
    for (QWidget* row : basic_->rows()) {
        basicLayout->addWidget(row);
    }
    basicLayout->addStretch(1);
    auto* advancedPage = new QWidget(tabs_);
    auto* advancedLayout = new QVBoxLayout(advancedPage);
    auto* channelRow = new QHBoxLayout;
    channelRow->addWidget(new QLabel(QCoreApplication::translate("PicturaUi", "Channel:"), advancedPage));
    channelRow->addWidget(channel_);
    channelRow->addStretch(1);
    advancedLayout->addLayout(channelRow);
    for (QWidget* row : advanced_->rows()) {
        advancedLayout->addWidget(row);
    }
    advancedLayout->addStretch(1);
    tabs_->addTab(basicPage, QStringLiteral("Basic"));
    tabs_->addTab(advancedPage, QStringLiteral("Advanced"));

    auto* ok = new QPushButton(QCoreApplication::translate("PicturaUi", "OK"), this);
    ok->setDefault(true);
    auto* cancel = new QPushButton(QCoreApplication::translate("PicturaUi", "Cancel"), this);
    connect(ok, &QPushButton::clicked, this, &QDialog::accept);
    connect(cancel, &QPushButton::clicked, this, &QDialog::reject);
    preview_ = new QCheckBox(QCoreApplication::translate("PicturaUi", "Preview"), this);
    preview_->setObjectName(QStringLiteral("filterPreview"));
    preview_->setChecked(true);
    canvasPreview_ = new SpecializedCanvasPreview(view_, previewView, preview_, this);
    connect(preview_, &QCheckBox::toggled, this, [this](bool on) {
        if (on) {
            valuesChanged(true);
        } else {
            discardPreview();
        }
    });
    auto* buttons = new QVBoxLayout;
    buttons->addWidget(ok);
    buttons->addWidget(cancel);
    buttons->addSpacing(6);
    buttons->addWidget(preview_);
    buttons->addStretch(1);

    auto* middle = new QVBoxLayout;
    middle->addWidget(pad_, 0, Qt::AlignHCenter);
    middle->addWidget(tabs_, 1);

    auto* outer = new QHBoxLayout(this);
    outer->addLayout(middle, 1);
    outer->addLayout(buttons, 0);
    outer->setSizeConstraint(QLayout::SetFixedSize);

    connect(basic_, &FilterParamControls::changed, this, [this] { valuesChanged(true); });
    connect(basic_, &FilterParamControls::changedLive, this, [this] { valuesChanged(false); });
    connect(advanced_, &FilterParamControls::changed, this, [this] {
        storeChannel();
        valuesChanged(true);
    });
    connect(advanced_, &FilterParamControls::changedLive, this, [this] {
        storeChannel();
        valuesChanged(false);
    });
    connect(channel_, &QComboBox::currentIndexChanged, this, [this](int) {
        reloadChannel();
        valuesChanged(true);
    });
    connect(tabs_, &QTabWidget::currentChanged, this, [this](int) { valuesChanged(true); });
    connect(this, &QDialog::rejected, this, [this] { canvasPreview_->finish(false); });

    loadChannel();
    renderPad();
}

int ReduceNoiseDialog::channelSlot() const
{
    return loadedChannel_ * 2;
}

void ReduceNoiseDialog::storeChannel()
{
    const int slot = channelSlot();
    const QList<double> v = advanced_->values();
    if (v.size() == 2) {
        perChannel_[slot] = v.first();
        perChannel_[slot + 1] = v.last();
    }
}

void ReduceNoiseDialog::loadChannel()
{
    const int slot = channelSlot();
    advanced_->setValues(QList<double>{perChannel_.at(slot), perChannel_.at(slot + 1)});
}

void ReduceNoiseDialog::reloadChannel()
{
    // The combo already moved, so store the sliders under the channel they
    // were loaded for before loading the newly selected one.
    storeChannel();
    loadedChannel_ = channel_->currentIndex();
    loadChannel();
}

QList<double> ReduceNoiseDialog::values() const
{
    QList<double> v = basic_->values();
    v.resize(spec_.slotCount());
    v[spec_.slot(QStringLiteral("advanced"))] = tabs_->currentIndex() == 1 ? 1.0 : 0.0;
    auto channel = perChannel_.cbegin();
    for (const auto& key : kChannelKeys) {
        v[spec_.slot(key)] = *channel++;
    }
    return v;
}

void ReduceNoiseDialog::setValues(const QList<double>& values)
{
    if (values.isEmpty()) {
        basic_->setValues(QList<double>());
        perChannel_ = channelValues(spec_);
    } else {
        if (values.size() >= spec_.slot(QStringLiteral("advanced"))) {
            basic_->setValues(values.sliced(0, spec_.slot(QStringLiteral("advanced"))));
        }
        if (values.size() >= spec_.slotCount()) {
            perChannel_ = channelValues(spec_, values);
            if (values.at(spec_.slot(QStringLiteral("advanced"))) >= 0.5) {
                QSignalBlocker block(tabs_);
                tabs_->setCurrentIndex(1);
            }
        }
    }
    loadedChannel_ = channel_->currentIndex();
    loadChannel();
    valuesChanged(false);
}

void ReduceNoiseDialog::renderPad()
{
    if (proxy_.isNull()) {
        return;
    }
    canvasPreview_->requestPad(spec_.kind, values(), proxyRgba_, proxy_.size(), [this](const QImage& filtered) {
        pad_->setPixmap(QPixmap::fromImage(filtered.isNull() ? proxy_ : filtered));
    });
}

void ReduceNoiseDialog::valuesChanged(bool canvas)
{
    renderPad();
    if (!canvas || !shownOnce_ || !preview_->isChecked() || !hasOriginalDocument()) {
        return;
    }
    canvasPreview_->request(spec_.kind, values());
}

void ReduceNoiseDialog::discardPreview()
{
    canvasPreview_->cancel();
}

ReduceNoiseDialog::~ReduceNoiseDialog()
{
    canvasPreview_->finish(result() == QDialog::Accepted);
}

void ReduceNoiseDialog::showEvent(QShowEvent* event)
{
    QDialog::showEvent(event);
    // Preview on open, deferred a turn so the dialog paints before the render.
    if (!shownOnce_) {
        shownOnce_ = true;
        QTimer::singleShot(0, this, [this] {
            if (isVisible()) {
                valuesChanged(true);
            }
        });
    }
}

bool ReduceNoiseDialog::get(PictureView* view, const FilterCommandSpec& spec,
                            const FilterPreviewView& previewView,
                            const QList<double>& initial, QList<double>* out, QWidget* parent)
{
    ReduceNoiseDialog dialog(view, spec, parent, previewView);
    dialog.setValues(initial);
    if (runDialog(dialog, parent) != QDialog::Accepted || !dialog.hasOriginalDocument()) {
        return false;
    }
    *out = dialog.values();
    return true;
}

} // namespace pictura

#include "moc_reduce_noise_dialog.cpp"
