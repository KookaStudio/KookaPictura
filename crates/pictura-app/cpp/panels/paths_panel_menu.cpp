// The Paths panel menu and its dialogs: New / Duplicate / Save Path names,
// Make Selection's feather, Make Work Path's tolerance, Fill Path and Stroke
// Path (#1764), Clipping Path, and Panel Options' thumbnail size.

#include "paths_panel.h"

#include "dialogs.h"
#include "fill_dialog.h"
#include "paths_panel_internal.h"
#include "tools.h"
#include "api/layers_bridge.h"
#include "api/paint_bridge.h"

#include <QtCore/QCoreApplication>
#include <QtCore/QLocale>
#include <QtGui/QAction>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QDialog>
#include <QtWidgets/QDialogButtonBox>
#include <QtWidgets/QDoubleSpinBox>
#include <QtWidgets/QFormLayout>
#include <QtWidgets/QInputDialog>
#include <QtWidgets/QLabel>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QMenu>
#include <QtWidgets/QPushButton>

#include <functional>
#include <utility>

namespace pictura {

namespace {

QDialogButtonBox* okCancel(QDialog& dialog)
{
    auto* buttons =
        new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    return buttons;
}

// A one-field name dialog; `ok` reports OK, and the name is returned trimmed.
QString askName(QWidget* parent, const QString& title, const QString& objectName,
                const QString& initial, bool* ok)
{
    QDialog dialog(parent);
    dialog.setObjectName(objectName);
    dialog.setWindowTitle(title);
    auto* form = new QFormLayout(&dialog);
    auto* name = new QLineEdit(initial, &dialog);
    name->setObjectName(QStringLiteral("pathName"));
    name->selectAll();
    form->addRow(QCoreApplication::translate("PathsPanel", "Name:"), name);
    QDialogButtonBox* buttons = okCancel(dialog);
    QObject::connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    form->addRow(buttons);
    *ok = runDialog(dialog, parent) == QDialog::Accepted;
    return name->text().trimmed();
}

} // namespace

void PathsPanel::openNewPathDialog()
{
    if (!view_ || !view_->has_document()) {
        return;
    }
    bool ok = false;
    const QString name = askName(this, tr("New Path"), QStringLiteral("newPathDialog"),
                                 paths_next_name(*view_), &ok);
    if (ok) {
        newPath(name);
    }
}

void PathsPanel::openDuplicatePathDialog()
{
    const int row = selectedRow();
    if (!view_ || row < 0) {
        return;
    }
    bool ok = false;
    const QString name =
        askName(this, tr("Duplicate Path"), QStringLiteral("duplicatePathDialog"),
                tr("%1 copy").arg(paths_saved_name(*view_, row)), &ok);
    if (ok) {
        duplicatePath(name);
    }
}

void PathsPanel::openSavePathDialog()
{
    if (!view_ || !paths_has_work_path(*view_)) {
        return;
    }
    bool ok = false;
    const QString name = askName(this, tr("Save Path"), QStringLiteral("savePathDialog"),
                                 paths_next_name(*view_), &ok);
    if (ok) {
        saveWorkPath(name);
    }
}

void PathsPanel::openMakeSelectionDialog()
{
    bool ok = false;
    const double feather = QInputDialog::getDouble(
        this, tr("Make Selection"), tr("Feather Radius (pixels):"), 0.0, 0.0, 250.0, 1, &ok);
    if (ok) {
        loadSelection(feather);
    }
}

void PathsPanel::openFillPathDialog(bool subpath)
{
    if (!view_ || !view_->has_document() || selectedRow() == -2
        || (subpath && selectedSubpaths().isEmpty())) {
        return;
    }
    FillDialog dialog(tools_ ? tools_->foreground() : QColor(Qt::black),
                      tools_ ? tools_->background() : QColor(Qt::white), this, true);
    dialog.setObjectName(QStringLiteral("fillPathDialog"));
    dialog.setWindowTitle(subpath ? tr("Fill Subpath") : tr("Fill Path"));
    if (runDialog(dialog, this) != QDialog::Accepted) {
        return;
    }
    FillSettings settings;
    settings.contents = dialog.isHistoryFill() ? 2 : dialog.isPatternFill() ? 1 : 0;
    settings.foreground = settings.contents == 0 && dialog.usesForeground();
    settings.color = dialog.fillColor();
    if (settings.contents == 1) {
        const QByteArray selected = dialog.selectedPatternBytes();
        const auto snapshot = pattern_preset_snapshot(::rust::Slice<const std::uint8_t>(
            reinterpret_cast<const std::uint8_t*>(selected.constData()), size_t(selected.size())));
        settings.pattern = QByteArray(reinterpret_cast<const char*>(snapshot.data()),
                                      qsizetype(snapshot.size()));
        settings.script = dialog.script();
    }
    settings.mode = dialog.blendMode();
    settings.opacity = dialog.opacity();
    settings.preserveTransparency = dialog.preserveTransparency();
    settings.feather = dialog.feather();
    settings.antiAlias = dialog.antiAlias();
    fillSettings_ = settings;
    fillPath(settings, subpath);
}

void PathsPanel::openStrokePathDialog(bool subpath)
{
    if (!view_ || !view_->has_document() || selectedRow() == -2
        || (subpath && selectedSubpaths().isEmpty())) {
        return;
    }
    QDialog dialog(this);
    dialog.setObjectName(QStringLiteral("strokePathDialog"));
    dialog.setWindowTitle(subpath ? tr("Stroke Subpath") : tr("Stroke Path"));
    auto* form = new QFormLayout(&dialog);
    auto* tool = new QComboBox(&dialog);
    tool->setObjectName(QStringLiteral("strokePathTool"));
    const std::pair<ToolId, const char*> tools[] = {
        {ToolId::Pencil, QT_TR_NOOP("Pencil")},
        {ToolId::Brush, QT_TR_NOOP("Brush")},
        {ToolId::Eraser, QT_TR_NOOP("Eraser")},
        {ToolId::BackgroundEraser, QT_TR_NOOP("Background Eraser")},
        {ToolId::CloneStamp, QT_TR_NOOP("Clone Stamp")},
        {ToolId::PatternStamp, QT_TR_NOOP("Pattern Stamp")},
        {ToolId::HistoryBrush, QT_TR_NOOP("History Brush")},
        {ToolId::ArtHistoryBrush, QT_TR_NOOP("Art History Brush")},
        {ToolId::Smudge, QT_TR_NOOP("Smudge")},
        {ToolId::Blur, QT_TR_NOOP("Blur")},
        {ToolId::Sharpen, QT_TR_NOOP("Sharpen")},
        {ToolId::Dodge, QT_TR_NOOP("Dodge")},
        {ToolId::Burn, QT_TR_NOOP("Burn")},
        {ToolId::Sponge, QT_TR_NOOP("Sponge")},
        {ToolId::MixerBrush, QT_TR_NOOP("Mixer Brush")},
    };
    for (const auto& [id, name] : tools) {
        tool->addItem(tr(name), int(id));
    }
    tool->setCurrentIndex(tool->findData(int(strokeTool_)));
    form->addRow(tr("Tool:"), tool);
    auto* simulate = new QCheckBox(tr("Simulate Pressure"), &dialog);
    simulate->setObjectName(QStringLiteral("strokeSimulatePressure"));
    simulate->setChecked(simulatePressure_);
    form->addRow(simulate);
    QDialogButtonBox* buttons = okCancel(dialog);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    form->addRow(buttons);
    if (runDialog(dialog, this) != QDialog::Accepted) {
        return;
    }
    strokeTool_ = static_cast<ToolId>(tool->currentData().toInt());
    simulatePressure_ = simulate->isChecked();
    strokePath(strokeTool_, simulatePressure_, subpath);
}

void PathsPanel::openMakeWorkPathDialog()
{
    if (!view_ || !view_->has_document() || !view_->has_selection()) {
        return;
    }
    QDialog dialog(this);
    dialog.setObjectName(QStringLiteral("makeWorkPathDialog"));
    dialog.setWindowTitle(tr("Make Work Path"));
    auto* form = new QFormLayout(&dialog);
    auto* tolerance = new QDoubleSpinBox(&dialog);
    tolerance->setObjectName(QStringLiteral("workPathTolerance"));
    tolerance->setRange(kMinWorkPathTolerance, kMaxWorkPathTolerance);
    tolerance->setDecimals(1);
    tolerance->setSingleStep(0.5);
    tolerance->setSuffix(tr(" pixels"));
    tolerance->setValue(tolerance_);
    form->addRow(tr("Tolerance:"), tolerance);
    QDialogButtonBox* buttons = okCancel(dialog);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    form->addRow(buttons);
    if (runDialog(dialog, this) == QDialog::Accepted) {
        makeWorkPath(tolerance->value());
    }
}

void PathsPanel::openClippingPathDialog()
{
    if (!view_ || !view_->has_document() || paths_saved_count(*view_) == 0) {
        return;
    }
    PictureView& v = *view_;
    QDialog dialog(this);
    dialog.setObjectName(QStringLiteral("clippingPathDialog"));
    dialog.setWindowTitle(tr("Clipping Path"));
    auto* form = new QFormLayout(&dialog);
    auto* path = new QComboBox(&dialog);
    path->setObjectName(QStringLiteral("clippingPathChoice"));
    path->addItem(tr("None"), -1);
    const int saved = paths_saved_count(v);
    for (int i = 0; i < saved; ++i) {
        path->addItem(paths_saved_name(v, i), i);
    }
    const int current = paths_clipping_index(v);
    path->setCurrentIndex(path->findData(current));
    if (current < 0 && selectedRow() >= 0) {
        // CS6 offers the selected saved path when none is designated yet.
        path->setCurrentIndex(path->findData(selectedRow()));
    }
    auto* flatness = new QLineEdit(&dialog);
    flatness->setObjectName(QStringLiteral("clippingFlatness"));
    const double stored = paths_clipping_flatness(v);
    if (current >= 0 && stored > 0.0) {
        flatness->setText(QLocale().toString(stored));
    }
    flatness->setPlaceholderText(tr("device default"));
    auto* error = new QLabel(&dialog);
    error->setObjectName(QStringLiteral("clippingFlatnessError"));
    error->setVisible(false);
    form->addRow(tr("Path:"), path);
    form->addRow(tr("Flatness:"), flatness);
    form->addRow(new QLabel(tr("device pixels (blank or 0.2-100)"), &dialog));
    form->addRow(error);
    QDialogButtonBox* buttons = okCancel(dialog);
    form->addRow(buttons);
    double chosen = 0.0;
    // A flatness outside CS6's range is refused and the dialog stays open.
    connect(buttons, &QDialogButtonBox::accepted, &dialog, [&]() {
        const QString text = flatness->text().trimmed();
        bool number = true;
        double value = 0.0;
        if (!text.isEmpty()) {
            value = QLocale().toDouble(text, &number);
            if (!number) {
                value = text.toDouble(&number);
            }
        }
        const bool valid = text.isEmpty()
                           || (number && value >= kMinClipFlatness && value <= kMaxClipFlatness);
        if (!valid) {
            error->setText(tr("Flatness must be blank or between 0.2 and 100."));
            error->setVisible(true);
            flatness->setFocus();
            return;
        }
        chosen = value;
        dialog.accept();
    });
    if (runDialog(dialog, this) != QDialog::Accepted) {
        return;
    }
    paths_set_clipping(v, path->currentData().toInt(), chosen);
    refresh();
}

void PathsPanel::openPanelOptions()
{
    QDialog dialog(this);
    dialog.setObjectName(QStringLiteral("pathsPanelOptionsDialog"));
    dialog.setWindowTitle(tr("Paths Panel Options"));
    auto* form = new QFormLayout(&dialog);
    auto* size = new QComboBox(&dialog);
    size->setObjectName(QStringLiteral("pathsThumbnailSize"));
    size->addItems({tr("None"), tr("Small"), tr("Medium"), tr("Large")});
    size->setCurrentIndex(thumbSizeIndex_);
    form->addRow(tr("Thumbnail Size"), size);
    QDialogButtonBox* buttons = okCancel(dialog);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    form->addRow(buttons);
    if (runDialog(dialog, this) == QDialog::Accepted) {
        setThumbnailSizeIndex(size->currentIndex());
    }
}

QAction* PathsPanel::panelAction(QMenu* menu, const char* label) const
{
    const QString text = QCoreApplication::translate("PicturaUi", label);
    for (QAction* action : menu->actions()) {
        if (action->text() == text) {
            return action;
        }
    }
    return nullptr;
}

void PathsPanel::updatePanelMenu(QMenu* menu)
{
    if (!menu) {
        return;
    }
    const bool has = view_ && view_->has_document();
    const int row = selectedRow();
    const bool anyRow = has && row != -2;
    const bool subpaths = anyRow && !selectedSubpaths().isEmpty();
    struct Entry {
        const char* label;
        bool enabled;
        std::function<void()> run;
    };
    const Entry entries[] = {
        {"New Path…", has, [this] { openNewPathDialog(); }},
        {"Duplicate Path…", has && row >= 0, [this] { openDuplicatePathDialog(); }},
        {"Delete Path", has && (row >= 0 || row == kWorkRow || row == kMaskRow),
         [this] { deletePath(); }},
        {"Save Path…", has && row == kWorkRow, [this] { openSavePathDialog(); }},
        {"Make Work Path…", has && view_->has_selection(), [this] { openMakeWorkPathDialog(); }},
        {"Make Selection…", anyRow, [this] { openMakeSelectionDialog(); }},
        {"Fill Path…", anyRow, [this] { openFillPathDialog(false); }},
        {"Fill Subpath…", subpaths, [this] { openFillPathDialog(true); }},
        {"Stroke Path…", anyRow, [this] { openStrokePathDialog(false); }},
        {"Stroke Subpath…", subpaths, [this] { openStrokePathDialog(true); }},
        {"Clipping Path…", has && paths_saved_count(*view_) > 0,
         [this] { openClippingPathDialog(); }},
        {"Panel Options…", true, [this] { openPanelOptions(); }},
    };
    for (const Entry& entry : entries) {
        QAction* action = panelAction(menu, entry.label);
        if (!action) {
            continue;
        }
        action->setEnabled(entry.enabled);
        action->setToolTip(QString());
        // The header menu is built once per group, so bind on first show only.
        if (!action->property("pathsBound").toBool()) {
            action->setProperty("pathsBound", true);
            connect(action, &QAction::triggered, this, entry.run);
        }
    }
}

} // namespace pictura
