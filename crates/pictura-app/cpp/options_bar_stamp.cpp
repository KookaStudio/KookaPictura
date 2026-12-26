// The options bars of the source-painting tools: Clone Stamp, Pattern Stamp,
// History Brush, Art History Brush, and the Eraser. Part of OptionsBar; split
// from options_bar.cpp along the page seam.

#include "options_bar.h"
#include <QtCore/QCoreApplication>
#include "preset_store.h"

#include "commands.h"
#include "icons.h"
#include "panels/numeric_field.h"

#include "api/paint_bridge.h"

#include <QtCore/QSignalBlocker>
#include <QtGui/QIcon>
#include <QtGui/QImage>
#include <QtGui/QPixmap>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QLabel>
#include <QtWidgets/QStackedWidget>
#include <QtWidgets/QToolButton>

#include <algorithm>
#include <cstdint>
#include <functional>

namespace pictura {

QIcon patternIcon(int index)
{
    const int side = stamp_pattern_side();
    const ::rust::Vec<std::uint8_t> rgba = stamp_pattern_tile(index);
    if (rgba.size() != static_cast<size_t>(side) * side * 4) {
        return QIcon();
    }
    const QImage tile(rgba.data(), side, side, side * 4, QImage::Format_RGBA8888);
    return QIcon(QPixmap::fromImage(tile.copy()));
}

// The Airbrush option: paint keeps building while the button is held still.
QToolButton* OptionsBar::addAirbrushToggle(QHBoxLayout* layout, QWidget* page,
                                           const QString& name, bool on,
                                           std::function<void(bool)> setter)
{
    auto* button = new QToolButton(page);
    button->setObjectName(name);
    button->setText(QCoreApplication::translate("PicturaUi", "Airbrush"));
    button->setIcon(icon(QStringLiteral("options.airbrush")));
    button->setIconSize(QSize(20, 20));
    button->setToolButtonStyle(Qt::ToolButtonIconOnly);
    button->setToolTip(QCoreApplication::translate("PicturaUi", "Build up paint while the mouse button is held"));
    button->setCheckable(true);
    button->setChecked(on);
    button->setAutoRaise(true);
    layout->addWidget(button);
    connect(button, &QToolButton::toggled, page, std::move(setter));
    return button;
}

// A 0-100 % field wired to a controller setter; returns it.
NumericField* OptionsBar::addPercentField(QHBoxLayout* layout, QWidget* page,
                                          const QString& label, const QString& name, int value,
                                          std::function<void(int)> setter)
{
    auto* field = new NumericField(
        label, numericConfig(0, 100, 1, 0, QStringLiteral("%"), true, name), page);
    field->setValue(value);
    layout->addWidget(field);
    if (controller_) {
        connect(field, &NumericField::valueChanged, this,
                [setter](double v) { setter(qRound(v)); });
    }
    return field;
}

// The Brush's tip, Mode, Opacity, and Flow, shared through the same controller
// fields. The stamps' Mode lists the Brush modes that make sense for copied
// pixels (no Clear).
void OptionsBar::addStampPaintFields(QHBoxLayout* layout, QWidget* page)
{
    addBrushTipFields(layout, page);

    layout->addWidget(new QLabel(QCoreApplication::translate("PicturaUi", "Mode:"), page));
    auto* mode = new QComboBox(page);
    mode->setObjectName(QStringLiteral("optionsStampMode"));
    mode->addItem(QCoreApplication::translate("PicturaUi", "Normal"), QStringLiteral("normal"));
    mode->addItem(QCoreApplication::translate("PicturaUi", "Dissolve"), QStringLiteral("dissolve"));
    mode->addItem(QCoreApplication::translate("PicturaUi", "Behind"), QStringLiteral("behind"));
    layout->addWidget(mode);

    addPercentField(layout, page, QCoreApplication::translate("PicturaUi", "Opacity:"), QStringLiteral("optionsStampOpacity"),
                    controller_ ? paint_->opacity() : 100,
                    [this](int v) { paint_->setOpacity(v); });
    addPercentField(layout, page, QCoreApplication::translate("PicturaUi", "Flow:"), QStringLiteral("optionsStampFlow"),
                    controller_ ? paint_->flow() : 100, [this](int v) { paint_->setFlow(v); });

    if (controller_) {
        mode->setCurrentIndex(std::max(0, mode->findData(paint_->mode())));
        connect(mode, &QComboBox::currentIndexChanged, this, [this, mode](int) {
            paint_->setMode(mode->currentData().toString());
        });
    }
}

// CS6's Clone Stamp and Pattern Stamp bars: the paint fields plus Aligned and
// Sample (with Ignore Adjustment Layers beside All Layers), or the pattern
// picker, Aligned, and Impressionist.
QWidget* OptionsBar::buildStampPage(ToolId id)
{
    auto* page = new QWidget(stack_);
    auto* layout = new QHBoxLayout(page);
    layout->setContentsMargins(4, 2, 4, 2);
    layout->addWidget(toolButton(id, page));
    addStampPaintFields(layout, page);

    const StampOptions initial = controller_ ? stamp_->get() : StampOptions{};
    const auto update = [this](auto edit) {
        if (controller_) {
            StampOptions o = stamp_->get();
            edit(o);
            stamp_->set(o);
        }
    };
    const bool clone = id == ToolId::CloneStamp;
    QToolButton* airbrush =
        addAirbrushToggle(layout, page,
                          clone ? QStringLiteral("optionsCloneAirbrush")
                                : QStringLiteral("optionsPatternAirbrush"),
                          clone ? initial.cloneAirbrush : initial.patternAirbrush,
                          [update, clone](bool on) {
                              update([on, clone](StampOptions& o) {
                                  (clone ? o.cloneAirbrush : o.patternAirbrush) = on;
                              });
                          });
    if (controller_) {
        // `Shift+Alt+P` toggles the model; the bar follows it.
        connect(controller_, &ToolController::stampOptionsChanged, airbrush, [this, clone, airbrush] {
            const StampOptions o = stamp_->get();
            const QSignalBlocker block(airbrush);
            airbrush->setChecked(clone ? o.cloneAirbrush : o.patternAirbrush);
        });
    }
    if (clone) {
        // CS6 puts the Brush and Clone Source panel toggles right after the tip.
        auto addToggle = [&](const char* iconId, const QString& tip, const QString& name,
                             const QString& panel) {
            auto* button = new QToolButton(page);
            button->setObjectName(name);
            button->setIcon(pictura::icon(QString::fromLatin1(iconId)));
            button->setToolTip(tip);
            button->setAutoRaise(true);
            layout->insertWidget(3, button);
            connect(button, &QToolButton::clicked, this,
                    [this, panel] { emit panelToggleRequested(panel); });
        };
        addToggle(command_ids::WindowPanelsCloneSource, QCoreApplication::translate("PicturaUi", "Toggle the Clone Source panel"),
                  QStringLiteral("optionsToggleCloneSourcePanel"),
                  QStringLiteral("cloneSourcePanel"));
        addToggle(command_ids::WindowPanelsBrush, QCoreApplication::translate("PicturaUi", "Toggle the Brush panel"),
                  QStringLiteral("optionsToggleBrushPanel"), QStringLiteral("brushPanel"));
    }

    if (!clone) {
        auto* pattern = new QComboBox(page);
        pattern->setObjectName(QStringLiteral("optionsPatternStampPattern"));
        pattern->setToolTip(QCoreApplication::translate("PicturaUi", "Pattern"));
        pattern->setIconSize(QSize(20, 20));
        auto& store = PresetStore::current();
        auto rebuild = [pattern, this, &store] {
            const QSignalBlocker block(pattern);
            pattern->clear();
            const auto selection = stamp_->get();
            int current = -1;
            for (const auto& item : store.rows(PresetType::Patterns)) {
                const int index = item.values.value(QStringLiteral("index")).toInt(-1);
                if ((index >= 0 && selection.patternPreset.isEmpty() && index == selection.pattern)
                    || (index < 0 && selection.patternPreset == item.native)) {
                    current = pattern->count();
                }
                pattern->addItem(index >= 0 ? patternIcon(index) : QIcon(QPixmap::fromImage(item.preview)),
                                 item.name, index);
                if (index < 0) { pattern->setItemData(pattern->count() - 1, item.native, Qt::UserRole + 1); }
            }
            pattern->setCurrentIndex(current);
        };
        rebuild();
        layout->addWidget(pattern);
        connect(pattern, &QComboBox::currentIndexChanged, this,
                [update, pattern](int i) {
                    if (i >= 0) {
                        const int index = pattern->itemData(i).toInt();
                        const auto data = pattern->itemData(i, Qt::UserRole + 1).toByteArray();
                        update([index, data](StampOptions& o) { o.pattern = qMax(0, index); o.patternPreset = data; });
                    }
                });
        connect(&store, &PresetStore::changed, this, [rebuild](int kind) {
            if (kind == int(PresetType::Patterns)) { rebuild(); }
        });
    }

    auto* aligned = new QCheckBox(QCoreApplication::translate("PicturaUi", "Aligned"), page);
    aligned->setObjectName(clone ? QStringLiteral("optionsCloneAligned")
                                 : QStringLiteral("optionsPatternAligned"));
    aligned->setChecked(clone ? initial.cloneAligned : initial.patternAligned);
    layout->addWidget(aligned);
    connect(aligned, &QCheckBox::toggled, this, [update, clone](bool on) {
        update([on, clone](StampOptions& o) { (clone ? o.cloneAligned : o.patternAligned) = on; });
    });

    if (clone) {
        layout->addWidget(new QLabel(QCoreApplication::translate("PicturaUi", "Sample:"), page));
        auto* sample = new QComboBox(page);
        sample->setObjectName(QStringLiteral("optionsCloneSample"));
        sample->addItems({QCoreApplication::translate("PicturaUi", "Current Layer"), QCoreApplication::translate("PicturaUi", "Current & Below"),
                          QCoreApplication::translate("PicturaUi", "All Layers")});
        sample->setCurrentIndex(initial.cloneSample);
        layout->addWidget(sample);
        auto* ignore = new QCheckBox(QCoreApplication::translate("PicturaUi", "Ignore Adjustment Layers"), page);
        ignore->setObjectName(QStringLiteral("optionsCloneIgnoreAdjustments"));
        ignore->setChecked(initial.ignoreAdjustments);
        ignore->setVisible(initial.cloneSample == 2);
        layout->addWidget(ignore);
        connect(sample, &QComboBox::currentIndexChanged, this, [update, ignore](int i) {
            ignore->setVisible(i == 2);
            update([i](StampOptions& o) { o.cloneSample = i; });
        });
        connect(ignore, &QCheckBox::toggled, this,
                [update](bool on) { update([on](StampOptions& o) { o.ignoreAdjustments = on; }); });
    } else {
        auto* impressionist = new QCheckBox(QCoreApplication::translate("PicturaUi", "Impressionist"), page);
        impressionist->setObjectName(QStringLiteral("optionsPatternImpressionist"));
        impressionist->setChecked(initial.impressionist);
        connect(impressionist, &QCheckBox::toggled, this, [update](bool on) {
            update([on](StampOptions& o) { o.impressionist = on; });
        });
        if (controller_) {
            connect(controller_, &ToolController::stampOptionsChanged, impressionist,
                    [this, impressionist] {
                        const QSignalBlocker block(impressionist);
                        impressionist->setChecked(stamp_->get().impressionist);
                    });
        }
        layout->addWidget(impressionist);
    }

    layout->addStretch(1);
    return page;
}

// CS6's History Brush bar: the paint fields. The source is chosen in the
// History panel.
QWidget* OptionsBar::buildHistoryBrushPage(ToolId id)
{
    auto* page = new QWidget(stack_);
    auto* layout = new QHBoxLayout(page);
    layout->setContentsMargins(4, 2, 4, 2);
    layout->addWidget(toolButton(id, page));
    addStampPaintFields(layout, page);
    QToolButton* airbrush =
        addAirbrushToggle(layout, page, QStringLiteral("optionsHistoryAirbrush"),
                          controller_ && stamp_->get().historyAirbrush, [this](bool on) {
                              if (controller_) {
                                  StampOptions o = stamp_->get();
                                  o.historyAirbrush = on;
                                  stamp_->set(o);
                              }
                          });
    if (controller_) {
        connect(controller_, &ToolController::stampOptionsChanged, airbrush, [this, airbrush] {
            const QSignalBlocker block(airbrush);
            airbrush->setChecked(stamp_->get().historyAirbrush);
        });
    }
    layout->addStretch(1);
    return page;
}

// CS6's Art History Brush bar: the tip, Mode, Opacity, Style, Area, and
// Tolerance. The source is the History Brush's, chosen in the History panel.
QWidget* OptionsBar::buildArtHistoryBrushPage(ToolId id)
{
    auto* page = new QWidget(stack_);
    auto* layout = new QHBoxLayout(page);
    layout->setContentsMargins(4, 2, 4, 2);
    layout->addWidget(toolButton(id, page));
    addBrushTipFields(layout, page);

    layout->addWidget(new QLabel(QCoreApplication::translate("PicturaUi", "Mode:"), page));
    auto* mode = new QComboBox(page);
    mode->setObjectName(QStringLiteral("optionsArtHistoryMode"));
    mode->addItem(QCoreApplication::translate("PicturaUi", "Normal"));
    mode->setToolTip(QCoreApplication::translate("PicturaUi", "Blending modes: not implemented yet"));
    mode->setEnabled(false);
    layout->addWidget(mode);
    addPercentField(layout, page, QCoreApplication::translate("PicturaUi", "Opacity:"),
                    QStringLiteral("optionsArtHistoryOpacity"),
                    controller_ ? paint_->opacity() : 100,
                    [this](int v) { paint_->setOpacity(v); });

    const ArtHistoryOptions initial =
        controller_ ? artHistory_->get() : ArtHistoryOptions{};
    const auto update = [this](auto edit) {
        if (controller_) {
            ArtHistoryOptions o = artHistory_->get();
            edit(o);
            artHistory_->set(o);
        }
    };
    layout->addWidget(new QLabel(QCoreApplication::translate("PicturaUi", "Style:"), page));
    auto* style = new QComboBox(page);
    style->setObjectName(QStringLiteral("optionsArtHistoryStyle"));
    for (int i = 0; i < art_history_style_count(); ++i) {
        style->addItem(art_history_style_name(i));
    }
    style->setCurrentIndex(initial.style);
    layout->addWidget(style);
    connect(style, &QComboBox::currentIndexChanged, this,
            [update](int i) { update([i](ArtHistoryOptions& o) { o.style = i; }); });

    auto* area = new NumericField(
        QCoreApplication::translate("PicturaUi", "Area:"),
        numericConfig(0, 500, 1, 0, QStringLiteral("px"), true,
                      QStringLiteral("optionsArtHistoryArea")),
        page);
    area->setValue(initial.area);
    layout->addWidget(area);
    connect(area, &NumericField::valueChanged, this, [update](double v) {
        update([v](ArtHistoryOptions& o) { o.area = qRound(v); });
    });
    auto* tolerance = new NumericField(
        QCoreApplication::translate("PicturaUi", "Tolerance:"),
        numericConfig(0, 100, 1, 0, QStringLiteral("%"), true,
                      QStringLiteral("optionsArtHistoryTolerance")),
        page);
    tolerance->setValue(initial.tolerance);
    layout->addWidget(tolerance);
    connect(tolerance, &NumericField::valueChanged, this, [update](double v) {
        update([v](ArtHistoryOptions& o) { o.tolerance = qRound(v); });
    });

    layout->addStretch(1);
    return page;
}

// CS6's Eraser bar: the tip, Mode (Brush / Pencil / Block), Opacity, Flow, and
// Erase To History. Block is a fixed square with no Opacity or Flow.
QWidget* OptionsBar::buildEraserPage(ToolId id)
{
    auto* page = new QWidget(stack_);
    auto* layout = new QHBoxLayout(page);
    layout->setContentsMargins(4, 2, 4, 2);
    layout->addWidget(toolButton(id, page));
    addBrushTipFields(layout, page);

    const EraserOptions initial = controller_ ? eraser_->get() : EraserOptions{};
    const auto update = [this](auto edit) {
        if (controller_) {
            EraserOptions o = eraser_->get();
            edit(o);
            eraser_->set(o);
        }
    };
    layout->addWidget(new QLabel(QCoreApplication::translate("PicturaUi", "Mode:"), page));
    auto* mode = new QComboBox(page);
    mode->setObjectName(QStringLiteral("optionsEraserMode"));
    mode->addItems({QCoreApplication::translate("PicturaUi", "Brush"), QCoreApplication::translate("PicturaUi", "Pencil"), QCoreApplication::translate("PicturaUi", "Block")});
    mode->setCurrentIndex(initial.mode);
    layout->addWidget(mode);

    NumericField* opacity = addPercentField(
        layout, page, QCoreApplication::translate("PicturaUi", "Opacity:"), QStringLiteral("optionsEraserOpacity"),
        controller_ ? paint_->opacity() : 100, [this](int v) { paint_->setOpacity(v); });
    NumericField* flow = addPercentField(
        layout, page, QCoreApplication::translate("PicturaUi", "Flow:"), QStringLiteral("optionsEraserFlow"),
        controller_ ? paint_->flow() : 100, [this](int v) { paint_->setFlow(v); });
    const auto strengthFor = [opacity, flow](int m) {
        opacity->setEnabled(m != 2);
        flow->setEnabled(m != 2);
    };
    strengthFor(initial.mode);
    connect(mode, &QComboBox::currentIndexChanged, this, [update, strengthFor](int i) {
        strengthFor(i);
        update([i](EraserOptions& o) { o.mode = i; });
    });

    auto* toHistory = new QCheckBox(QCoreApplication::translate("PicturaUi", "Erase to History"), page);
    toHistory->setObjectName(QStringLiteral("optionsEraseToHistory"));
    toHistory->setChecked(initial.toHistory);
    layout->addWidget(toHistory);
    connect(toHistory, &QCheckBox::toggled, this,
            [update](bool on) { update([on](EraserOptions& o) { o.toHistory = on; }); });

    layout->addStretch(1);
    return page;
}

} // namespace pictura
