#include "adjustment_controls.h"
#include "../commands.h"

#include "api/filters_bridge.h"
#include "dialogs.h"
#include "gradient_editor_dialog.h"
#include "preset_store.h"

#include <QtGui/QAction>
#include <QtGui/QPainter>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QMenu>
#include <QtWidgets/QToolButton>
#include <algorithm>
#include <memory>

namespace pictura {

void AdjustmentControls::setGradientBlock(const QByteArray& block)
{
    if (block == gradientBlock_ && !reloadGradient_) return;
    gradientBlock_ = block;
    if (reloadGradient_) reloadGradient_();
}

void AdjustmentControls::addGradientMap()
{
    auto* row = new QWidget(this);
    auto* layout = new QHBoxLayout(row);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    auto* sample = new QToolButton(row);
    sample->setObjectName(QStringLiteral("gradientMapSample"));
    sample->setAccessibleName(tr("Edit gradient"));
    sample->setToolTip(sample->accessibleName());
    sample->setIconSize(QSize(210, 21));
    sample->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    layout->addWidget(sample, 1);
    auto* picker = new QToolButton(row);
    picker->setObjectName(QStringLiteral("gradientMapPresets"));
    picker->setAccessibleName(tr("Gradient presets"));
    picker->setToolTip(picker->accessibleName());
    picker->setPopupMode(QToolButton::InstantPopup);
    picker->setArrowType(Qt::DownArrow);
    picker->setFixedHeight(sample->sizeHint().height());
    auto* menu = new QMenu(picker);
    picker->setMenu(menu);
    layout->addWidget(picker);
    insert(row);
    auto* dither = new QCheckBox(tr("Dither"), this);
    dither->setObjectName(QStringLiteral("gradientMapDither"));
    dither->setEnabled(false);
    dither->setToolTip(tr("Dithering is not supported yet"));
    insert(dither);
    auto* reverse = new QCheckBox(tr("Reverse"), this);
    reverse->setObjectName(QStringLiteral("gradientMapReverse"));
    insert(reverse);

    auto spec = std::make_shared<GradientSpec>();
    const auto apply = [this, dither, reverse](const GradientStops& stops) {
        const auto block = gradient_map_block(formatGradientStops(stops), 0,
                                              reverse->isChecked(), dither->isChecked());
        if (!block.empty())
            emit gradientChanged(QByteArray(reinterpret_cast<const char*>(block.data()),
                                           qsizetype(block.size())));
    };
    const auto presets = [menu, spec, apply] {
        menu->clear();
        if (spec->stops.size() < 2) return;
        for (const auto& entry : PresetStore::current().rows(PresetType::Gradients)) {
            const auto stops = libraryRamp(entry, spec->stops.first().color, spec->stops.last().color);
            if (stops.isEmpty()) continue;
            QPixmap image(36, 16);
            QPainter painter(&image);
            paintGradient(painter, image.rect(), stops);
            painter.end();
            auto* action = menu->addAction(QIcon(image), escapeMnemonics(entry.name));
            const int smooth = qBound(0, qRound(entry.values.value(QStringLiteral("smoothness")).toDouble(100)), 100);
            QObject::connect(action, &QAction::triggered, menu, [apply, stops, smooth] {
                GradientSpec selected;
                selected.stops = stops;
                selected.smoothness = smooth;
                apply(resolvedStops(selected));
            });
        }
    };
    connect(menu, &QMenu::aboutToShow, menu, presets);
    reloadGradient_ = [this, spec, sample, dither, reverse] {
        const ::rust::Slice<const std::uint8_t> block(
            reinterpret_cast<const std::uint8_t*>(gradientBlock_.constData()),
            std::size_t(gradientBlock_.size()));
        spec->stops = parseGradientStops(QString(gradient_map_stops(block)));
        spec->smoothness = 0;
        dither->setChecked(gradient_map_dither(block));
        reverse->setChecked(gradient_map_reverse(block));
        sample->setEnabled(spec->stops.size() >= 2);
        QPixmap image(sample->iconSize());
        QPainter painter(&image);
        auto stops = spec->stops;
        if (reverse->isChecked()) {
            std::reverse(stops.begin(), stops.end());
            for (auto& stop : stops) stop.location = 4096 - stop.location;
        }
        paintGradient(painter, image.rect(), stops);
        painter.end();
        sample->setIcon(QIcon(image));
    };
    reloadGradient_();
    presets();
    connect(reverse, &QCheckBox::clicked, this, [apply, spec] { apply(spec->stops); });
    connect(sample, &QToolButton::clicked, this, [this, spec, apply] {
        GradientEditorDialog editor(*spec, spec->stops.first().color, spec->stops.last().color, this);
        if (runDialog(editor, this) == QDialog::Accepted)
            apply(resolvedStops(editor.spec()));
    });
}

} // namespace pictura
