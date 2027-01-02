#include "acr_histogram.h"
#include "acr_panel_icons.h"
#include <QtWidgets/QToolButton>
#include <QtCore/QCoreApplication>

#include "panels/histogram_panel.h"

#include <QtGui/QColor>
#include <QtGui/QImage>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QLabel>
#include <QtWidgets/QVBoxLayout>

namespace pictura {

AcrHistogram::AcrHistogram(QWidget* parent)
    : QWidget(parent)
{
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(2);
    view_ = new HistogramView(this);
    view_->setMinimumHeight(80);
    layout->addWidget(view_);

    defaultReadout_ = QCoreApplication::translate("PicturaUi", "R: —  G: —  B: —");
    readout_ = new QLabel(defaultReadout_, this);
    auto* row = new QHBoxLayout;
    row->setContentsMargins(0, 0, 0, 0);
    row->addWidget(readout_);
    row->addStretch(1);
    auto* exposure = new QVBoxLayout;
    exposure->setContentsMargins(0, 0, 0, 0);
    exposure->setSpacing(0);
    exposureTop_ = new QLabel(this);
    exposureTop_->setObjectName(QStringLiteral("acrExposureTop"));
    exposureTop_->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    exposureBottom_ = new QLabel(this);
    exposureBottom_->setObjectName(QStringLiteral("acrExposureBottom"));
    exposureBottom_->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    exposure->addWidget(exposureTop_);
    exposure->addWidget(exposureBottom_);
    row->addLayout(exposure);
    layout->addLayout(row);
}

void AcrHistogram::placeClippingButtons(QToolButton* shadows, QToolButton* highlights)
{
    auto* overlay = new QHBoxLayout(view_);
    overlay->setContentsMargins(2, 2, 2, 2);
    for (auto* button : {shadows, highlights}) {
        button->setAccessibleName(button->toolTip());
        button->setToolButtonStyle(Qt::ToolButtonIconOnly);
        button->setIcon(rawGlyph(button == shadows ? RawGlyph::Shadow : RawGlyph::Highlight));
        button->setIconSize(QSize(Theme::scaled(14), Theme::scaled(14)));
        button->setFixedSize(Theme::scaled(20), Theme::scaled(20));
        overlay->addWidget(button, 0, Qt::AlignTop);
        if (button == shadows) {
            overlay->addStretch();
        }
        button->show();
    }
}

void AcrHistogram::setExposureInfo(const QString& top, const QString& bottom)
{
    exposureTop_->setText(top);
    exposureTop_->setVisible(!top.isEmpty());
    exposureBottom_->setText(bottom);
    exposureBottom_->setVisible(!bottom.isEmpty());
}

void AcrHistogram::setPickerColor(int r, int g, int b)
{
    if (r < 0 || g < 0 || b < 0) {
        pickerActive_ = false;
        readout_->setText(defaultReadout_);
        return;
    }
    pickerActive_ = true;
    readout_->setText(QCoreApplication::translate("PicturaUi", "R: %1  G: %2  B: %3")
                          .arg(r)
                          .arg(g)
                          .arg(b));
}

void AcrHistogram::clear()
{
    view_->clear();
    pickerActive_ = false;
    defaultReadout_ = QCoreApplication::translate("PicturaUi", "R: —  G: —  B: —");
    readout_->setText(defaultReadout_);
}

void AcrHistogram::setBins(const QVector<quint32>& bins)
{
    if (bins.size() != 1024) {
        clear();
        return;
    }
    const auto red = bins.mid(0, 256);
    const auto green = bins.mid(256, 256);
    const auto blue = bins.mid(512, 256);
    quint64 sumR = 0, sumG = 0, sumB = 0, count = 0;
    for (int level = 0; level < 256; ++level) {
        sumR += level * red[level];
        sumG += level * green[level];
        sumB += level * blue[level];
        count += red[level];
    }

    QVector<HistogramView::Series> series;
    series.append({red, QColor(230, 90, 90)});
    series.append({green, QColor(90, 220, 90)});
    series.append({blue, QColor(90, 130, 240)});
    view_->setSeries(series);

    if (count > 0) {
        defaultReadout_ = QCoreApplication::translate("PicturaUi", "R: %1  G: %2  B: %3")
                              .arg(sumR / count)
                              .arg(sumG / count)
                              .arg(sumB / count);
        if (!pickerActive_) {
            readout_->setText(defaultReadout_);
        }
    }
}

int AcrHistogram::seriesCountForTest() const
{
    return view_->seriesCountForTest();
}

QString AcrHistogram::readoutForTest() const
{
    return readout_->text();
}

} // namespace pictura

#include "moc_acr_histogram.cpp"
