#include "pictura_raw_dialog.h"
#include "acr/acr_library_panels.h"
#include "acr/acr_preview_pane.h"
#include "api/document_bridge.h"
#include "busy_job.h"
#include "frame.h"
#include "merge_to_hdr_dialog.h"
#include "photomerge_dialog.h"
#include "raw_save_options_dialog.h"
#include "raw_workflow.h"
#include <QCheckBox>
#include <QComboBox>
#include <QDateTime>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QJsonDocument>
#include <QLabel>
#include <QMessageBox>
#include <QInputDialog>
#include <algorithm>
#include <numeric>
#include <array>
#include <vector>
#include <QListWidget>
#include <QMenu>
#include <QPushButton>
#include <QDir>
#include <QScopeGuard>
#include <QTabBar>
#include <QTemporaryDir>
#include <QToolButton>
#include <QVBoxLayout>

namespace pictura {

AcrSettings PicturaRawDialog::cameraDefaults() const
{
    const auto text = rawDefault(rawInfo(view_));
    auto result = AcrSettings::decode(text);
    if (asShot_) {
        if (result.raw(acr::Temp).isEmpty())
            result.setInt(acr::Temp, asShot_->temperature);
        if (result.raw(acr::Tint).isEmpty())
            result.setInt(acr::Tint, asShot_->tint);
    }
    return result;
}

void PicturaRawDialog::showRawPreferences()
{
    QDialog d(this);
    d.setWindowTitle(tr("Camera Raw Preferences"));
    auto* layout = new QFormLayout(&d);
    auto* autoDevelop = new QCheckBox(tr("Open JPEG and TIFF with saved edits in Pictura Raw"), &d);
    autoDevelop->setChecked(rawPreferences().value("PicturaRaw/autoRendered", false).toBool());
    layout->addRow(autoDevelop);
    auto* object = new QCheckBox(tr("Open as Smart Objects by default (8-bit sRGB)"), &d);
    object->setChecked(objectDefault_);
    layout->addRow(object);
    const auto info = rawInfo(view_);
    auto* scope = new QComboBox(&d);
    scope->addItem(tr("Master"), 0);
    if (!info.value("camera").isEmpty()) {
        scope->addItem(tr("Camera model %1").arg(info.value("camera")), 1);
        if (!info.value("serial").isEmpty())
            scope->addItem(tr("Serial %1").arg(info.value("serial")), 2);
        if (!info.value("iso").isEmpty())
            scope->addItem(tr("%1 at ISO %2").arg(info.value("camera"), info.value("iso")), 3);
    }
    layout->addRow(tr("Raw Defaults"), scope);
    auto* action = new QComboBox(&d);
    action->addItems({ tr("Leave unchanged"), tr("Use current settings"), tr("Remove override") });
    layout->addRow(tr("Action"), action);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &d);
    layout->addRow(buttons);
    connect(buttons, &QDialogButtonBox::accepted, &d, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &d, &QDialog::reject);
    if (!(runner_ ? runner_(d) : d.exec() == QDialog::Accepted))
        return;
    auto prefs = rawPreferences();
    prefs.setValue("PicturaRaw/autoRendered", autoDevelop->isChecked());
    prefs.setValue("PicturaRaw/object", objectDefault_ = object->isChecked());
    updateOpenButton({ });
    if (action->currentIndex() != 0)
        saveRawDefault(
            info, scope->currentData().toInt(), action->currentIndex() == 1 ? settings_.encode() : QString());
}

void PicturaRawDialog::fillSettingsMenu(QMenu* menu)
{
    auto* image = menu->addAction(tr("Image Settings"), this, [this] {
        settings_ = opening_;
        syncPanels();
    });
    image->setObjectName("rawImageSettings");
    auto* defaults = menu->addAction(tr("Camera Raw Defaults"), this, [this] {
        settings_ = cameraDefaults();
        syncPanels();
    });
    defaults->setObjectName("rawDefaults");
    auto* previous = menu->addAction(tr("Previous Conversion"), this, [this] {
        settings_ = AcrSettings::decode(rawPreferences().value("PicturaRaw/previous").toString());
        syncPanels();
    });
    auto* custom = menu->addAction(tr("Custom"));
    previous->setObjectName("rawPreviousConversion");
    custom->setObjectName("rawCustomSettings");
    custom->setEnabled(false);
    for (auto* a : { image, defaults, previous, custom })
        a->setCheckable(true);
    connect(menu, &QMenu::aboutToShow, this, [this, image, defaults, previous, custom] {
        auto prefs = rawPreferences();
        const auto text = settings_.encode();
        previous->setEnabled(prefs.contains("PicturaRaw/previous"));
        image->setChecked(text == opening_.encode());
        defaults->setChecked(!image->isChecked() && text == cameraDefaults().encode());
        previous->setChecked(previous->isEnabled() && !image->isChecked() && !defaults->isChecked()
            && text == prefs.value("PicturaRaw/previous").toString());
        custom->setChecked(!image->isChecked() && !defaults->isChecked() && !previous->isChecked());
    });
    auto* preset = menu->addMenu(tr("Apply Preset"));
    auto* panel = findChild<AcrPresetsPanel*>();
    for (const auto& name : panel->presetNames())
        preset->addAction(name, this, [panel, name] { panel->applyPreset(name); });
    menu->addAction(
        tr("Load Settings…"), panel->findChild<QPushButton*>("acrLoadPreset"), &QPushButton::click);
    menu->addAction(
        tr("Save Settings…"), panel->findChild<QPushButton*>("acrSavePreset"), &QPushButton::click);
    menu->addAction(tr("Preferences…"), this, &PicturaRawDialog::showRawPreferences);
    menu->addSeparator();
}

QString PicturaRawDialog::workflowText() const
{
    auto copy = workflow_;
    if (copy.isEmpty())
        return QStringLiteral(
            R"({"profile":"sRGB","depth":16,"width":0,"height":0,"ppi":0,"target":0,"amount":2,"enhance":false})");
    copy.remove("object");
    return QString::fromUtf8(QJsonDocument(copy).toJson(QJsonDocument::Compact));
}

void PicturaRawDialog::configureWorkflow()
{
    RawWorkflowDialog d(workflow_, this);
    if (!(runner_ ? runner_(d) : d.exec() == QDialog::Accepted))
        return;
    auto o = d.options();
    const bool object = o.take("object").toBool();
    if (view_
        && !raw_set_workflow(*view_, QString::fromUtf8(QJsonDocument(o).toJson(QJsonDocument::Compact)))) {
        saveStatus_->setText(tr("Unsupported output profile or dimensions."));
        return;
    }
    workflow_ = o;
    objectDefault_ = object;
    auto prefs = rawPreferences();
    prefs.setValue("PicturaRaw/object", objectDefault_);
    prefs.setValue("PicturaRaw/workflow", workflowText().toUtf8());
    updateOpenButton({ });
}

static bool renderedSource(const QString& path)
{
    // Open As also accepts misnamed files. Treat only confirmed camera files as raw.
    return !raw_sniff_path(path);
}

bool PicturaRawDialog::supportsOpenObject() const
{
    const auto paths = selectedRawPaths();
    if (paths.contains(activePath_) && rawInfo(view_).value("rendered") == "1")
        return false;
    return workflow_.value("profile").toString("sRGB") == "sRGB"
        && !workflow_.value("width").toInt() && !workflow_.value("height").toInt()
        && !workflow_.value("target").toInt() && !workflow_.value("enhance").toBool()
        && std::none_of(paths.begin(), paths.end(), renderedSource);
}

void PicturaRawDialog::updateWorkflowLabel(bool object)
{
    const auto profile = QFileInfo(workflow_.value("profile").toString("sRGB")).fileName();
    const auto width = workflow_.value("width").toInt();
    const auto ppi = workflow_.value("ppi").toInt();
    QString label = tr("%1 · %2 bit · %3")
                        .arg(profile)
                        .arg(object ? 8 : workflow_.value("depth").toInt(16))
                        .arg(width ? tr("%1 × %2").arg(width).arg(workflow_.value("height").toInt())
                                   : tr("Original size"));
    if (ppi)
        label += tr(" · %1 ppi").arg(ppi);
    workflowLink_->setText(label);
    workflowLink_->setToolTip(tr("Workflow Options…"));
}

void PicturaRawDialog::buildFilmstrip(QHBoxLayout* outer)
{
    auto* column = new QWidget(this);
    auto* layout = new QVBoxLayout(column);
    layout->setContentsMargins(0, 0, 0, 0);
    auto* add = new QPushButton(tr("Add Files…"), column);
    connect(add, &QPushButton::clicked, this, &PicturaRawDialog::selectRawFiles);
    layout->addWidget(add);
    files_ = new QListWidget(column);
    files_->setObjectName("rawFilmstrip");
    files_->setSelectionMode(QAbstractItemView::ExtendedSelection);
    files_->setIconSize(QSize(96, 72));
    files_->setFixedWidth(148);
    layout->addWidget(files_, 1);
    auto* all = new QPushButton(tr("Select All"), column);
    connect(all, &QPushButton::clicked, files_, &QListWidget::selectAll);
    layout->addWidget(all);
    auto* sync = new QPushButton(tr("Synchronize…"), column);
    connect(sync, &QPushButton::clicked, this, [this] { syncRawSelection(chooseRawGroups(this)); });
    layout->addWidget(sync);
    auto* merge = new QToolButton(column);
    merge->setText(tr("Merge…"));
    merge->setPopupMode(QToolButton::InstantPopup);
    auto* menu = new QMenu(merge);
    auto* hdr = menu->addAction(tr("Merge to HDR…"), this, [this] { mergeFiles(true); });
    auto* panorama = menu->addAction(tr("Panorama…"), this, [this] { mergeFiles(false); });
    auto* combined = menu->addAction(tr("HDR Panorama…"), this, [this] { mergeFiles(true, true); });
    combined->setObjectName("rawHdrPanorama");
    hdr->setObjectName("rawHdr");
    panorama->setObjectName("rawPanorama");
    merge->setMenu(menu);
    layout->addWidget(merge);
    outer->addWidget(column);
    auto update = [this, sync, hdr, panorama, combined] {
        const int n = files_->selectedItems().size();
        sync->setEnabled(n > 1);
        hdr->setEnabled(n >= 3 && n <= 32);
        combined->setEnabled(!rawBracketSizes(n).isEmpty());
        panorama->setEnabled(n > 1 && n <= 12);
    };
    connect(files_, &QListWidget::itemSelectionChanged, this, update);
    update();
    connect(files_, &QListWidget::currentRowChanged, this, &PicturaRawDialog::switchRawSource);
}

void PicturaRawDialog::selectRawFiles()
{
    if (!files_)
        return;
    addRawFiles(QFileDialog::getOpenFileNames(this, tr("Add Files"), QFileInfo(activePath_).absolutePath()));
}

void PicturaRawDialog::addRawFiles(const QStringList& paths)
{
    if (!files_)
        return;
    QSet<QString> seen;
    for (const auto& existing : entries_.keys())
        seen.insert(QFileInfo(existing).canonicalFilePath());
    for (const auto& path : paths) {
        QFileInfo info(path);
        if (path.isEmpty() || !info.isFile() || entries_.contains(path) || seen.contains(info.canonicalFilePath()))
            continue;
        seen.insert(info.canonicalFilePath());
        Entry entry;
        entry.size = info.size();
        entry.modified = info.lastModified().toMSecsSinceEpoch();
        entries_.insert(path, entry);
        auto* item = new QListWidgetItem(info.fileName(), files_);
        item->setData(Qt::UserRole, path);
        item->setToolTip(path);
    }
}

QStringList PicturaRawDialog::selectedRawPaths() const
{
    QStringList paths;
    if (files_)
        for (int i = 0; i < files_->count(); ++i)
            if (files_->item(i)->isSelected())
                paths << files_->item(i)->data(Qt::UserRole).toString();
    if (paths.isEmpty() && !activePath_.isEmpty())
        paths << activePath_;
    return paths;
}

void PicturaRawDialog::initializeRawSource()
{
    addRawFiles({ activePath_ });
    findChild<AcrSnapshotsPanel*>()->load(activePath_);
    stashCurrent();
    if (files_->count())
        files_->setCurrentRow(0);
}

void PicturaRawDialog::stashCurrent()
{
    if (activePath_.isEmpty())
        return;
    auto& e = entries_[activePath_];
    e.settings = settings_.encode();
    e.opening = opening_.encode();
    e.comparison = comparisonSettings_.encode();
    e.snapshots = findChild<AcrSnapshotsPanel*>()->serialize();
    e.loaded = true;
    updatePreviewIcon();
}

void PicturaRawDialog::updatePreviewIcon()
{
    if (files_ && !preview_->image().isNull())
        for (int i = 0; i < files_->count(); ++i) {
            auto* item = files_->item(i);
            if (item->data(Qt::UserRole) == activePath_) {
                item->setIcon(QIcon(QPixmap::fromImage(preview_->image().scaled(
                    files_->iconSize(), Qt::KeepAspectRatio, Qt::SmoothTransformation))));
                break;
            }
        }
}

void PicturaRawDialog::switchRawSource(int row)
{
    if (row < 0)
        return;
    const auto path = files_->item(row)->data(Qt::UserRole).toString();
    if (path != activePath_)
        restoreSource(path);
}

bool PicturaRawDialog::restoreSource(const QString& path)
{
    if (activateSource(path))
        return true;
    for (int i = 0; i < files_->count(); ++i) {
        if (files_->item(i)->data(Qt::UserRole) == activePath_) {
            files_->setCurrentRow(i, QItemSelectionModel::ClearAndSelect);
            break;
        }
    }
    return false;
}

bool PicturaRawDialog::activateSource(const QString& path)
{
    if (!entries_.contains(path))
        return false;
    auto& e = entries_[path];
    const auto info = QFileInfo(path);
    if (info.size() != e.size || info.lastModified().toMSecsSinceEpoch() != e.modified) {
        saveStatus_->setText(tr("The file changed after it was opened. Reopen %1.").arg(info.fileName()));
        return false;
    }
    if (path == activePath_)
        return true;
    PictureView* next = origin_;
    if (path != originalPath_) {
        next = new PictureView(this);
        bool pending = true;
        QString status;
        const auto connection = connect(next, &PictureView::openFinished, this,
            [&](const QString& result, const QStringList&, quint32, bool) {
                status = result;
                pending = false;
            });
        const bool ok = runCancellableJob(
            this, tr("Pictura Raw"), tr("Reading %1…").arg(info.fileName()),
            [&] {
                open_raw_start(*next, path, store_, ignoreSidecar_);
                return true;
            },
            [&] { return pending; }, [] { return -1; },
            [&] {
                pending = false;
                open_cancel(*next);
            },
            [&] { return status == "raw"; });
        disconnect(connection);
        if (!ok) {
            delete next;
            saveStatus_->setText(tr("Could not read %1. %2").arg(info.fileName(), status));
            return false;
        }
    }
    stashCurrent();
    view_ = next;
    activePath_ = path;
    documentName_ = info.fileName();
    preview_->resetSource(view_, { }, true);
    // Analysis must never use the previous file while the opening frame is pending.
    findChild<AcrBasicPanel*>()->setSourceImage({});
    findChild<AcrTransformPanel*>()->setSourceImage({});
    if (scratch_)
        delete scratch_;
    scratch_ = next == origin_ ? nullptr : next;
    asShot_ = AcrAsShot { raw_as_shot_temperature(*view_), raw_as_shot_tint(*view_) };
    auto* snapshots = findChild<AcrSnapshotsPanel*>();
    if (e.loaded) {
        opening_ = AcrSettings::decode(e.opening);
        settings_ = AcrSettings::decode(e.settings);
        snapshots->deserialize(e.snapshots);
    } else {
        settings_ = AcrSettings::decode(raw_seed_settings(*view_));
        const auto metadata = rawInfo(view_);
        if (metadata.value("saved") == "0" && !rawDefault(metadata).isEmpty())
            settings_ = cameraDefaults();
        opening_ = settings_;
        snapshots->load(path);
    }
    beforeCaptured_ = false;
    comparisonSettings_ = e.loaded ? AcrSettings::decode(e.comparison) : opening_;
    updatePhotoInfo();
    updateWindowTitle();
    const auto edited = settings_;
    settings_ = opening_;
    syncPanels();
    if (comparisonSettings_.encode() != opening_.encode()) {
        preview_->setBeforeSettings(comparisonSettings_.encode());
    }
    settings_ = edited;
    syncPanels();
    return true;
}

void PicturaRawDialog::syncRawSelection(const QSet<int>& groups)
{
    if (groups.isEmpty())
        return;
    const auto current = activePath_;
    const auto source = settings_;
    for (const auto& path : selectedRawPaths()) {
        if (path == current)
            continue;
        if (!activateSource(path))
            break;
        copyRawGroups(settings_, source, groups);
        syncPanels();
    }
    restoreSource(current);
}

void PicturaRawDialog::saveSelection(const std::function<bool(QDialog&)>& run)
{
    const auto paths = selectedRawPaths();
    if (paths.isEmpty())
        return;
    const auto current = activePath_;
    RawSaveOptionsDialog options(raw_dng_default_path(*view_), this, paths.size());
    if (std::any_of(paths.begin(), paths.end(), renderedSource))
        options.setRenderedOnly();
    if (!run(options))
        return;
    if (!options.safeTargets(entries_.keys())) {
        saveStatus_->setText(tr("Choose an existing folder and a file name that does not overwrite a source or symbolic link."));
        return;
    }
    for (int i = 0; i < paths.size(); ++i) {
        if (!activateSource(paths.at(i)))
            break;
        if (!options.dng() && !raw_set_workflow(*view_, workflowText())) {
            saveStatus_->setText(tr("Invalid workflow options."));
            break;
        }
        bool saved = false;
        saveStatus_->setText(saveRawTarget(this, view_, settings_.encode(), run, options, i, saved));
        if (!saved)
            break;
    }
    restoreSource(current);
}

QString PicturaRawDialog::sourceSettings(const QString& path) const
{
    return path == activePath_ ? settings_.encode() : entries_.value(path).settings;
}

bool PicturaRawDialog::prepareOutput(bool saveOnly)
{
    const auto paths = selectedRawPaths();
    const auto current = activePath_;
    if (!copy_ && store_ == 1) {
        QSet<QString> destinations;
        for (const auto& path : paths) {
            const QFileInfo file(path);
            if (file.suffix().compare("dng", Qt::CaseInsensitive) == 0)
                continue;
            const auto target = file.canonicalPath() + "/" + file.completeBaseName() + ".xmp";
            if (destinations.contains(target)) {
                saveStatus_->setText(tr("Multiple files share %1. Save them separately or use Open Copy.")
                                         .arg(QFileInfo(target).fileName()));
                return false;
            }
            destinations.insert(target);
        }
    }
    auto restore = qScopeGuard([&] {
        if (activePath_ != current)
            restoreSource(current);
    });
    for (const auto& path : paths) {
        if (!activateSource(path))
            return false;
        if (!saveOnly && !raw_set_workflow(*view_, workflowText())) {
            saveStatus_->setText(tr("Invalid workflow options."));
            return false;
        }
        if (!copy_) {
            if (raw_source_is_dng(*view_)) {
                if (!embedSettings())
                    return false;
                const QFileInfo info(path);
                entries_[path].size = info.size();
                entries_[path].modified = info.lastModified().toMSecsSinceEpoch();
            } else if (path != originalPath_) {
                const auto status = raw_save_settings(*view_, settings_.encode(), store_);
                if (status.startsWith("error:")) {
                    saveStatus_->setText(status.mid(6));
                    return false;
                }
            }
            if (path != originalPath_ || raw_source_is_dng(*view_))
                findChild<AcrSnapshotsPanel*>()->persist(path);
        }
        stashCurrent();
    }
    restore.dismiss();
    return restoreSource(current);
}

void PicturaRawDialog::rememberConversion()
{
    if (!copy_) {
        rawPreferences().setValue("PicturaRaw/previous", settings_.encode());
        if (selectedRawPaths().contains(originalPath_)) {
            auto* snapshots = findChild<AcrSnapshotsPanel*>();
            snapshots->deserialize(entries_.value(originalPath_).snapshots);
            snapshots->persist(originalPath_);
        }
    }
}

QStringList rawBracketSizes(int count)
{
    QStringList choices;
    for (int n = 3; n <= 32; ++n)
        if (count % n == 0 && count / n >= 2 && count / n <= 12)
            choices << QString::number(n);
    return choices;
}

static QString renderBracket(const QStringList& paths, const QString& output)
{
    auto bracket = hdr_bracket_open(paths);
    auto error = hdr_bracket_error(*bracket);
    if (!error.isEmpty())
        return error;
    auto ev = hdr_bracket_exposures(*bracket);
    std::vector<uint32_t> indices(ev.size());
    std::iota(indices.begin(), indices.end(), 0);
    auto result = hdr_bracket_merge(
        *bracket, { ev.data(), ev.size() }, { indices.data(), indices.size() }, true, -1, { });
    error = hdr_result_error(*result);
    if (!error.isEmpty())
        return error;
    const std::array<double, 12> controls { 16, 0.5, 1.0, 0, 0, 0, 0, 0, 0, 0, 0, 0 };
    std::array<int32_t, 256> bins { };
    const auto pixels = hdr_result_preview(*bracket, *result, { controls.data(), controls.size() }, { }, 0.0,
        300000, { bins.data(), bins.size() });
    return pixels.save(output) ? QString() : QObject::tr("Failed to render HDR bracket.");
}

void PicturaRawDialog::mergeFiles(bool hdr, bool panorama)
{
    auto* frame = qobject_cast<PicturaMainWindow*>(parentWidget() ? parentWidget()->window() : nullptr);
    if (!frame)
        return;
    const auto paths = selectedRawPaths();
    if (QMessageBox::question(this, tr("Merge"),
            tr("The merge tools use 8-bit sRGB inputs. Render temporary lossless PNG files for this merge?"),
            QMessageBox::Yes | QMessageBox::Cancel, QMessageBox::Cancel)
        != QMessageBox::Yes)
        return;
    int group = 0;
    if (panorama) {
        group = QInputDialog::getItem(this, tr("HDR Panorama"),
            tr("Select consecutive brackets in filmstrip order. Exposures per view"),
            rawBracketSizes(paths.size()), 0, false)
                    .toInt();
        if (group == 0)
            return;
    }
    auto output = workflow_;
    output["depth"] = 8;
    output["profile"] = "sRGB";
    const auto options = QString::fromUtf8(QJsonDocument(output).toJson(QJsonDocument::Compact));
    QTemporaryDir temp;
    if (!temp.isValid()) {
        saveStatus_->setText(tr("Could not create temporary merge folder."));
        return;
    }
    const auto current = activePath_;
    QStringList rendered;
    for (const auto& path : paths) {
        if (!activateSource(path))
            break;
        const auto target = temp.filePath(
            QString::number(rendered.size()) + "-" + QFileInfo(path).completeBaseName() + ".png");
        if (!raw_set_workflow(*view_, options)
            || !raw_save_rendered_start(*view_, target, settings_.encode())) {
            saveStatus_->setText(tr("Could not start rendering the selection."));
            break;
        }
        runCancellableJob(
            this, tr("Merge"), tr("Rendering %1…").arg(QFileInfo(path).fileName()), [] { return true; },
            [this] { return raw_save_dng_running(*view_); }, [this] { return raw_save_dng_progress(*view_); },
            [this] { raw_save_dng_cancel(*view_); }, [] { return true; });
        const auto status = raw_save_dng_finish(*view_);
        if (status != "ok") {
            saveStatus_->setText(status);
            break;
        }
        rendered << target;
    }
    if (!restoreSource(current) || rendered.size() != paths.size())
        return;
    if (group) {
        QStringList merged;
        for (int i = 0; i < rendered.size(); i += group) {
            const auto target = temp.filePath("bracket-" + QString::number(i / group + 1) + ".png");
            const auto error = renderBracket(rendered.mid(i, group), target);
            if (!error.isEmpty()) {
                saveStatus_->setText(error);
                return;
            }
            merged << target;
        }
        showPhotomergeDialog(*frame, merged);
    } else if (hdr)
        showMergeToHdrDialog(*frame, rendered);
    else
        showPhotomergeDialog(*frame, rendered);
}
}
