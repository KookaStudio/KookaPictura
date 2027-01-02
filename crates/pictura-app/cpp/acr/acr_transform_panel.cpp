#include "acr_panels.h"
#include "acr_settings.h"

#include <QtWidgets/QComboBox>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QLabel>
#include <QtWidgets/QVBoxLayout>
#include <QtWidgets/QToolButton>
#include <QtCore/QtMath>
#include <cmath>

namespace pictura {

AcrTransformPanel::AcrTransformPanel(AcrSettings* settings, QWidget* parent)
    : AcrPanel(settings, parent)
{
    settingKeys_ << acr::PerspectiveUpright;
    auto* column = new QVBoxLayout(this);
    column->setContentsMargins(0, 0, 0, 0);

    addSection(column, tr("Upright"));
    auto* uprightRow = new QHBoxLayout;
    uprightRow->addWidget(new QLabel(tr("Upright"), this));
    uprightRow->addStretch(1);
    auto* upright = new QComboBox(this);
    upright->setObjectName(QStringLiteral("acrUpright"));
    upright->addItems(
        {tr("Off"), tr("Auto"), tr("Level"), tr("Vertical"), tr("Full"), tr("Guided")});
    upright->setCurrentIndex(qBound(0, settings_->intValue(acr::PerspectiveUpright, 0), 5));
    uprightRow->addWidget(upright);
    column->addLayout(uprightRow);
    connect(upright, &QComboBox::currentIndexChanged, this, [this](int index) {
        if (index == 5) {
            emit guideRequested();
        } else {
            solve(index, {});
        }
    });

    auto* guide = new QToolButton(this);
    guide->setText(tr("Draw Guides"));
    connect(guide, &QToolButton::clicked, this, &AcrTransformPanel::guideRequested);
    column->addWidget(guide, 0, Qt::AlignHCenter);
    addSection(column, tr("Transform"));
    addSlider(column, acr::PerspectiveVertical, tr("Vertical"), -100, 100, 0, 0);
    addSlider(column, acr::PerspectiveHorizontal, tr("Horizontal"), -100, 100, 0, 0);
    addSlider(column, acr::PerspectiveRotate, tr("Rotate"), -10, 10, 1, 0);
    addSlider(column, acr::PerspectiveAspect, tr("Aspect"), -100, 100, 0, 0);
    addSlider(column, acr::PerspectiveScale, tr("Scale"), 50, 200, 0, 100);
    addSlider(column, acr::PerspectiveOffsetX, tr("X Offset"), -100, 100, 0, 0);
    addSlider(column, acr::PerspectiveOffsetY, tr("Y Offset"), -100, 100, 0, 0);
    auto* note = new QLabel(tr("Upright and perspective are approximate. Draw two or more lines "
                               "along edges that should be parallel."),
                            this);
    note->setWordWrap(true);
    column->addWidget(note);
    column->addStretch(1);
}

void AcrTransformPanel::reloadFromSettings()
{
    AcrPanel::reloadFromSettings();
    if (auto* upright = findChild<QComboBox*>(QStringLiteral("acrUpright"))) {
        const bool blocked = upright->blockSignals(true);
        upright->setCurrentIndex(qBound(0, settings_->intValue(acr::PerspectiveUpright, 0), 5));
        upright->blockSignals(blocked);
    }
}

namespace {
// Linear fit y = intercept + slope*x, tracking only the running sums.
struct Fit {
    double x = 0, y = 0, xx = 0, xy = 0;
    int count = 0;
    void add(double a, double b)
    {
        x += a;
        y += b;
        xx += a * a;
        xy += a * b;
        ++count;
    }
    double slope() const
    {
        const double den = count * xx - x * x;
        return den > 1e-6 ? (count * xy - x * y) / den : 0;
    }
    double intercept() const { return count ? (y - slope() * x) / count : 0; }
};

// Find the strongest edge across each scan line, independently on each side.
QList<QLineF> imageEdges(const QImage& image, double distortion)
{
    QList<QLineF> edges;
    if (image.width() < 8 || image.height() < 8)
        return edges;
    for (bool vertical : {false, true}) {
        const int length = vertical ? image.height() : image.width();
        const int width = vertical ? image.width() : image.height();
        for (int side = 0; side < 2; ++side) {
            Fit fit;
            for (int i = 0; i < length; ++i) {
                auto gray = [&](int j) {
                    return qGray(vertical ? image.pixel(j, i) : image.pixel(i, j));
                };
                int best = 20, pos = -1;
                for (int j = side * width / 2 + 1; j < (side + 1) * width / 2; ++j) {
                    const int gradient = qAbs(gray(j) - gray(j - 1));
                    if (gradient > best) {
                        best = gradient;
                        pos = j;
                    }
                }
                if (pos < 0)
                    continue;
                const double a = i / double(length - 1) - 0.5;
                const double b = pos / double(width - 1) - 0.5;
                const double scale = 1 - distortion * (a * a + b * b) * 2;
                fit.add(a * scale, b * scale);
            }
            if (fit.count < length / 4 || std::abs(fit.slope()) > 0.6)
                continue;
            const double start = 0.5 + fit.intercept() - 0.5 * fit.slope();
            const double end = start + fit.slope();
            edges.append(vertical ? QLineF(start, 0, end, 1) : QLineF(0, start, 1, end));
        }
    }
    return edges;
}
} // namespace

void AcrTransformPanel::reanalyze()
{
    const int mode = settings_->intValue(acr::PerspectiveUpright);
    if (mode > 0 && mode < 5)
        solve(mode, {});
}

void AcrTransformPanel::setGuides(const QList<QLineF>& guides)
{
    if (guides.size() >= 2)
        solve(5, guides);
}

void AcrTransformPanel::solve(int mode, const QList<QLineF>& guides)
{
    const double correction =
        settings_->boolValue("LPEn")
            ? settings_->doubleValue("PkLD") * settings_->doubleValue("PkDA", 100) / 40000.
            : 0.;
    const auto lines = mode == 0   ? QList<QLineF>{}
                       : mode == 5 ? guides
                                   : imageEdges(source_, correction);
    Fit vertical, horizontal;
    for (const QLineF& line : lines) {
        if (line.length() < 0.02)
            continue;
        if (std::abs(line.dy()) > std::abs(line.dx())) {
            vertical.add(line.center().x() - 0.5, line.dx() / line.dy());
        } else {
            horizontal.add(line.center().y() - 0.5, line.dy() / line.dx());
        }
    }
    if (mode != 0 && !vertical.count && !horizontal.count) {
        reloadFromSettings();
        return;
    }
    // The Rust inverse transform uses centered coordinates in [-1,1].
    const auto keystone = [mode](const Fit& fit) {
        const double strength = mode == 1 ? 0.75 : 1.0;
        return qBound(-100, qRound(-fit.slope() * 50 * strength / 0.35), 100);
    };
    const double slope = (mode == 3 || (!horizontal.count && mode != 2)) ? vertical.intercept()
                                                                         : -horizontal.intercept();
    const double angle = qRadiansToDegrees(std::atan(slope));
    settings_->setInt(acr::PerspectiveUpright, mode);
    settings_->setDouble(acr::PerspectiveRotate, qBound(-10., qRound(angle * 10) / 10., 10.));
    settings_->setInt(acr::PerspectiveVertical, mode == 2 ? 0 : keystone(vertical));
    settings_->setInt(acr::PerspectiveHorizontal,
                      mode == 2 || mode == 3 ? 0 : keystone(horizontal));
    reloadFromSettings();
    emit changed();
}

} // namespace pictura
