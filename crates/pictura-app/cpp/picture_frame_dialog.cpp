#include "picture_frame_dialog.h"
#include <QtCore/QCoreApplication>
#include "dialogs.h"
#include "filter_param_controls.h"

#include <QtCore/QSignalBlocker>
#include <QtCore/QTimer>
#include <QtGui/QIcon>
#include <QtGui/QPixmap>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QLabel>
#include <QtWidgets/QListWidget>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QTabWidget>
#include <QtWidgets/QVBoxLayout>

#include "api/filters_bridge.h"

namespace pictura {

namespace {

const int kPadSize = 250;
const int kIconSize = 48;

// The spec's Basic controls, in order. The frame is the picker's slot; the
// rest follow the mapping order.
enum Basic { kVine, kMargin, kSize, kArrangement, kFlower, kFlowerColour, kFlowerSize, kLeaf,
             kLeafColour, kLeafSize };
// The spec's Advanced controls, in order.
enum Advanced { kLines, kThickness, kAngle, kFade, kInvert };

} // namespace

bool PictureFrameDialog::hasOriginalDocument() const
{
    return view_ && view_->has_document() && view_->document_generation() == documentGeneration_;
}

PictureFrameDialog::PictureFrameDialog(PictureView* view, const FilterCommandSpec& spec,
                                       QWidget* parent, const FilterPreviewView& previewView)
    : QDialog(parent), view_(view), documentGeneration_(view ? view->document_generation() : 0), spec_(spec)
{
    setWindowTitle(spec.label);

    // The Basic page: the picker owns the frame slot, so the spec's Frame
    // control becomes a Hidden slot here.
    QList<FilterParamSpec> basicParams = spec_.params.sliced(0, spec_.controlIndex(QStringLiteral("number_of_lines")));
    basicParams[spec_.controlIndex(QStringLiteral("frame"))].control = FilterControl::Hidden;
    const QList<FilterParamSpec> advancedParams = spec_.params.sliced(spec_.controlIndex(QStringLiteral("number_of_lines")));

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

    picker_ = new QListWidget(this);
    picker_->setObjectName(QStringLiteral("pictureFramePicker"));
    picker_->setViewMode(QListView::IconMode);
    picker_->setIconSize(QSize(kIconSize, kIconSize));
    picker_->setGridSize(QSize(kIconSize + 24, kIconSize + 24));
    picker_->setResizeMode(QListView::Adjust);
    picker_->setMovement(QListView::Static);
    picker_->setUniformItemSizes(true);
    picker_->setMinimumWidth(kIconSize * 2 + 48);

    pad_ = new QLabel(this);
    pad_->setObjectName(QStringLiteral("pictureFramePad"));
    pad_->setFixedSize(kPadSize, kPadSize);
    pad_->setAlignment(Qt::AlignCenter);

    basic_ = new FilterParamControls(basicParams, this, proxy_);
    advanced_ = new FilterParamControls(advancedParams, this);
    auto* tabs = new QTabWidget(this);
    tabs->setObjectName(QStringLiteral("pictureFrameTabs"));
    auto* basicPage = new QWidget(tabs);
    auto* basicLayout = new QVBoxLayout(basicPage);
    for (QWidget* row : basic_->rows()) {
        basicLayout->addWidget(row);
    }
    basicLayout->addStretch(1);
    auto* advancedPage = new QWidget(tabs);
    auto* advancedLayout = new QVBoxLayout(advancedPage);
    for (QWidget* row : advanced_->rows()) {
        advancedLayout->addWidget(row);
    }
    advancedLayout->addStretch(1);
    tabs->addTab(basicPage, QStringLiteral("Basic"));
    tabs->addTab(advancedPage, QStringLiteral("Advanced"));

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
    middle->addWidget(tabs, 1);

    auto* outer = new QHBoxLayout(this);
    outer->addWidget(picker_, 0);
    outer->addLayout(middle, 1);
    outer->addLayout(buttons, 0);
    outer->setSizeConstraint(QLayout::SetFixedSize);

    connect(picker_, &QListWidget::currentRowChanged, this, [this](int row) {
        if (row >= 0) {
            setFrame(row);
        }
    });
    connect(basic_, &FilterParamControls::changed, this, [this] { valuesChanged(true); });
    connect(basic_, &FilterParamControls::changedLive, this, [this] { valuesChanged(false); });
    connect(advanced_, &FilterParamControls::changed, this, [this] { valuesChanged(true); });
    connect(advanced_, &FilterParamControls::changedLive, this, [this] { valuesChanged(false); });
    connect(this, &QDialog::rejected, this, [this] { canvasPreview_->finish(false); });

    buildPicker();
    setValues(QList<double>());
}

void PictureFrameDialog::buildPicker()
{
    const QSignalBlocker block(picker_);
    for (const QString& name : spec_.params.at(spec_.controlIndex(QStringLiteral("frame"))).choices) {
        auto* item = new QListWidgetItem(name, picker_);
        item->setToolTip(name);
    }
    pickerPoll_ = new QTimer(this);
    pickerPoll_->setInterval(32);
    connect(pickerPoll_, &QTimer::timeout, this, &PictureFrameDialog::pollPicker);
    connect(this, &QDialog::finished, this, [this] {
        pickerPoll_->stop();
        filter_picture_frame_icons_cancel();
    });
    if (filter_picture_frame_icons_start(kIconSize, picker_->count())) { pickerPoll_->start(); }
}

void PictureFrameDialog::pollPicker()
{
    const QImage atlas = filter_picture_frame_icons_take();
    if (filter_picture_frame_icons_busy()) { return; }
    pickerPoll_->stop();
    if (atlas.isNull()) { return; }
    for (int i = 0; i < picker_->count(); ++i) {
        const QImage icon = atlas.copy(0, i * kIconSize, kIconSize, kIconSize);
        picker_->item(i)->setIcon(QIcon(QPixmap::fromImage(icon)));
    }
}

QList<double> PictureFrameDialog::values() const
{
    QList<double> v = basic_->values();
    v += advanced_->values();
    return v;
}

void PictureFrameDialog::setValues(const QList<double>& values)
{
    if (values.isEmpty()) {
        basic_->setValues(QList<double>());
        advanced_->setValues(QList<double>());
    } else {
        if (values.size() >= spec_.slot(QStringLiteral("number_of_lines"))) {
            basic_->setValues(values.sliced(0, spec_.slot(QStringLiteral("number_of_lines"))));
        }
        if (values.size() >= spec_.slotCount()) {
            advanced_->setValues(values.sliced(spec_.slot(QStringLiteral("number_of_lines"))));
        }
    }
    const int frame = values.isEmpty() ? static_cast<int>(spec_.params.at(spec_.controlIndex(QStringLiteral("frame"))).value)
                                       : static_cast<int>(values.at(spec_.slot(QStringLiteral("frame"))));
    {
        QSignalBlocker block(picker_);
        picker_->setCurrentRow(frame);
    }
    if (QWidget* lines = advanced_->rows().value(kLines)) {
        lines->setEnabled(filter_picture_frame_uses_lines(frame + 1));
    }
    valuesChanged(false);
}

void PictureFrameDialog::setFrame(int frame)
{
    QList<double> v = basic_->values();
    v[spec_.slot(QStringLiteral("frame"))] = frame;
    basic_->setValues(v);
    if (QWidget* lines = advanced_->rows().value(kLines)) {
        lines->setEnabled(filter_picture_frame_uses_lines(frame + 1));
    }
    valuesChanged(true);
}

QImage PictureFrameDialog::padImage() const
{
    return pad_->pixmap().toImage();
}

void PictureFrameDialog::renderPad()
{
    if (proxy_.isNull()) {
        return;
    }
    canvasPreview_->requestPad(spec_.kind, values(), proxyRgba_, proxy_.size(), [this](const QImage& framed) {
        pad_->setPixmap(QPixmap::fromImage(framed.isNull() ? proxy_ : framed));
    });
}

void PictureFrameDialog::valuesChanged(bool canvas)
{
    renderPad();
    if (!canvas || !shownOnce_ || !preview_->isChecked() || !hasOriginalDocument()) {
        return;
    }
    canvasPreview_->request(spec_.kind, values());
}

void PictureFrameDialog::discardPreview()
{
    canvasPreview_->cancel();
}

PictureFrameDialog::~PictureFrameDialog()
{
    filter_picture_frame_icons_cancel();
    canvasPreview_->finish(result() == QDialog::Accepted);
}

void PictureFrameDialog::showEvent(QShowEvent* event)
{
    QDialog::showEvent(event);
    // Preview on open, deferred a turn so the dialog paints before the
    // whole-layer render runs.
    if (!shownOnce_) {
        shownOnce_ = true;
        QTimer::singleShot(0, this, [this] {
            if (isVisible()) {
                valuesChanged(true);
            }
        });
    }
}

bool PictureFrameDialog::get(PictureView* view, const FilterCommandSpec& spec,
                             const FilterPreviewView& previewView,
                             const QList<double>& initial, QList<double>* out, QWidget* parent)
{
    PictureFrameDialog dialog(view, spec, parent, previewView);
    dialog.setValues(initial);
    if (runDialog(dialog, parent) != QDialog::Accepted || !dialog.hasOriginalDocument()) {
        return false;
    }
    *out = dialog.values();
    return true;
}

} // namespace pictura

#include "moc_picture_frame_dialog.cpp"
