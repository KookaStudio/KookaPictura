// Liquify's Advanced options that act on the whole mesh: Save and Load Mesh,
// the mask source buttons, Show Guides, and the Revert Reconstruction prompt.

#include "liquify_dialog.h"

#include "dialogs.h"
#include "liquify_canvas.h"
#include "panels/jump_slider.h"
#include "preferences.h"

#include <QtCore/QCoreApplication>
#include <QtCore/QFileInfo>
#include <QtGui/QAction>
#include <QtGui/QPainter>
#include <QtGui/QPainterPath>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QLabel>
#include <QtWidgets/QMenu>
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QSpinBox>
#include <QtWidgets/QToolButton>
#include <QtWidgets/QVBoxLayout>

#include "api/filters_bridge.h"

namespace pictura {

namespace {

QStringList meshFilters()
{
    return {QCoreApplication::translate("PicturaUi", "Liquify Mesh (*.msh)")};
}

// Two overlapping circles, the frozen area on the left and the source on the
// right, with what stays frozen filled in.
QIcon combineIcon(int combine, const QColor& ink)
{
    QPixmap pixmap(48, 40);
    pixmap.fill(Qt::transparent);
    QPainter p(&pixmap);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.scale(2.0, 2.0);
    QPainterPath frozen;
    frozen.addEllipse(QPointF(9, 10), 6.5, 6.5);
    QPainterPath source;
    source.addEllipse(QPointF(15, 10), 6.5, 6.5);
    QPainterPath result;
    switch (combine) {
    case 0:
        result = source;
        break;
    case 1:
        result = frozen.united(source);
        break;
    case 2:
        result = frozen.subtracted(source);
        break;
    case 3:
        result = frozen.intersected(source);
        break;
    default:
        result = frozen.united(source).subtracted(frozen.intersected(source));
        break;
    }
    p.fillPath(result, ink);
    p.setPen(QPen(ink, 1.0));
    p.drawPath(frozen);
    p.drawPath(source);
    p.end();
    pixmap.setDevicePixelRatio(2.0);
    return QIcon(pixmap);
}

} // namespace

void LiquifyDialog::addMaskSources(QBoxLayout* layout)
{
    const QString combines[] = {
        QCoreApplication::translate("PicturaUi", "Replace"),
        QCoreApplication::translate("PicturaUi", "Add To"),
        QCoreApplication::translate("PicturaUi", "Subtract From"),
        QCoreApplication::translate("PicturaUi", "Intersect With"),
        QCoreApplication::translate("PicturaUi", "Invert"),
    };
    const QString sources[] = {
        QCoreApplication::translate("PicturaUi", "Selection"),
        QCoreApplication::translate("PicturaUi", "Layer Mask"),
        QCoreApplication::translate("PicturaUi", "Transparency"),
        QCoreApplication::translate("PicturaUi", "Quick Mask"),
    };
    auto* row = new QHBoxLayout;
    for (int combine = 0; combine < 5; ++combine) {
        auto* button = new QToolButton(this);
        button->setObjectName(QStringLiteral("liquifyMaskCombine%1").arg(combine));
        button->setIcon(combineIcon(combine, palette().color(QPalette::WindowText)));
        button->setIconSize(QSize(24, 20));
        button->setToolTip(combines[combine]);
        button->setAccessibleName(combines[combine]);
        button->setPopupMode(QToolButton::InstantPopup);
        auto* menu = new QMenu(button);
        for (int source = 0; source < 4; ++source) {
            QAction* action = menu->addAction(sources[source]);
            action->setEnabled(ready_ && liquify_mask_source_available(*view_, source));
            connect(action, &QAction::triggered, this, [this, source, combine] {
                if (hasActiveOrigin() && liquify_mask_from(*view_, source, combine)) {
                    canvas_->refreshAll();
                }
            });
        }
        button->setMenu(menu);
        row->addWidget(button);
    }
    row->addStretch(1);
    layout->addLayout(row);
}

void LiquifyDialog::guidesChanged()
{
    QList<LiquifyCanvas::Guide> guides;
    if (showGuides_->isChecked() && hasActiveOrigin()) {
        const ::rust::Vec<double> flat = liquify_guides(*view_);
        for (size_t i = 0; i + 1 < flat.size(); i += 2) {
            guides.append({flat[i] != 0.0, flat[i + 1]});
        }
    }
    const Preferences prefs = loadPreferences();
    canvas_->setGuides(guides, QColor(prefs.guideColor), prefs.guideDashed);
}

bool LiquifyDialog::saveMeshFile(const QString& path)
{
    return ready_ && liquify_save_mesh(path);
}

QString LiquifyDialog::loadMeshFile(const QString& path)
{
    switch (ready_ ? liquify_open_mesh(path) : 1) {
    case 0:
        canvas_->refreshAll();
        return QString();
    case 2:
        return QCoreApplication::translate("PicturaUi",
            "The file is not a Kooka Pictura Liquify mesh. Meshes saved by Photoshop cannot be read.");
    case 3:
        return QCoreApplication::translate("PicturaUi", "The mesh was saved by a newer version of Kooka Pictura.");
    case 4:
        return QCoreApplication::translate("PicturaUi", "The mesh file is damaged.");
    default:
        return QCoreApplication::translate("PicturaUi", "The mesh file could not be read.");
    }
}

void LiquifyDialog::saveMesh()
{
    const QStringList filters = meshFilters();
    QString filter = filters.first();
    const QString path = pictura::getSaveFileName(
        this, QCoreApplication::translate("PicturaUi", "Save Mesh"), QString(), filters, &filter,
        true, QStringLiteral("msh"));
    if (path.isEmpty()) {
        return;
    }
    if (!saveMeshFile(path)) {
        QMessageBox::warning(this, QStringLiteral("Liquify"),
                             QCoreApplication::translate("PicturaUi", "Could not save the mesh."));
    }
}

void LiquifyDialog::openMesh()
{
    const QString path =
        pictura::getOpenFileName(this, QCoreApplication::translate("PicturaUi", "Load Mesh"), QString(), meshFilters());
    if (path.isEmpty()) {
        return;
    }
    if (const QString error = loadMeshFile(path); !error.isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("Liquify"), error);
    }
}

void LiquifyDialog::reconstructWithAmount()
{
    QDialog prompt(this);
    prompt.setWindowTitle(QCoreApplication::translate("PicturaUi", "Revert Reconstruction"));
    auto* amount = new QSpinBox(&prompt);
    amount->setObjectName(QStringLiteral("liquifyReconstructAmount"));
    amount->setRange(0, 100);
    amount->setValue(100);
    auto* slider = new JumpSlider(Qt::Horizontal, &prompt);
    slider->setRange(0, 100);
    slider->setValue(100);
    connect(slider, &QSlider::valueChanged, amount, &QSpinBox::setValue);
    connect(amount, &QSpinBox::valueChanged, slider, &QSlider::setValue);
    const auto preview = [this](int value) {
        liquify_reconstruct_preview(value);
        canvas_->refreshAll();
    };
    connect(amount, &QSpinBox::valueChanged, this, preview);
    auto* ok = new QPushButton(QCoreApplication::translate("PicturaUi", "OK"), &prompt);
    ok->setDefault(true);
    auto* cancel = new QPushButton(QCoreApplication::translate("PicturaUi", "Cancel"), &prompt);
    connect(ok, &QPushButton::clicked, &prompt, &QDialog::accept);
    connect(cancel, &QPushButton::clicked, &prompt, &QDialog::reject);
    auto* row = new QHBoxLayout;
    row->addWidget(new QLabel(QCoreApplication::translate("PicturaUi", "Amount:"), &prompt));
    row->addWidget(amount);
    auto* buttons = new QVBoxLayout;
    buttons->addWidget(ok);
    buttons->addWidget(cancel);
    auto* left = new QVBoxLayout;
    left->addLayout(row);
    left->addWidget(slider);
    auto* layout = new QHBoxLayout(&prompt);
    layout->addLayout(left);
    layout->addLayout(buttons);
    preview(amount->value());
    liquify_reconstruct_finish(runDialog(prompt, this) == QDialog::Accepted);
    canvas_->refreshAll();
}

} // namespace pictura
