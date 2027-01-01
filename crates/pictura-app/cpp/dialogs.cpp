#include "dialogs.h"
#include "plugin_host.h"

#include "save_format_options.h"

#include "api/document_api.h"
#include "image_view.h"
#include "native_window_macos.h"
#include "preferences.h"
#include "tools.h"

#include "api/engine_bridge.h"

#include <QtCore/QCoreApplication>
#include <QtCore/QDir>
#include <QtCore/QElapsedTimer>
#include <QtCore/QEvent>
#include <QtCore/QEventLoop>
#include <QtCore/QFile>
#include <QtCore/QFileInfo>
#include <QtCore/QPointer>
#include <QtCore/QSet>
#include <QtCore/QSettings>
#include <QtCore/QStandardPaths>
#include <QtCore/QStorageInfo>
#include <QtCore/QTimer>
#include <QtCore/QXmlStreamReader>
#include <QtGui/QAction>
#include <QtGui/QImage>
#include <QtGui/QKeyEvent>
#include <QtGui/QMouseEvent>
#include <QtGui/QShortcut>
#include <QtWidgets/QAbstractButton>
#include <QtWidgets/QApplication>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QDialog>
#include <QtWidgets/QFileDialog>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QPushButton>

#include <functional>

namespace pictura {

namespace {

bool g_interactive = true;
UnsavedChoice g_nonInteractiveChoice = UnsavedChoice::Discard;
int g_nonInteractivePrompts = 0;
const UnsavedChoice* g_requestChoice = nullptr;
// Unset: interactive unless the platform is offscreen.
int g_transformInteractive = -1;
int g_cropInteractive = -1;

// A single pixel/background layer is the only shape a flat raster format can
// hold without losing the document's structure.
bool documentIsFlat(PictureView* view)
{
    if (!view || view->layer_count() != 1) {
        return false;
    }
    const QString kind = view->layer_kind(0);
    return kind == QLatin1String("pixel") || kind == QLatin1String("background");
}

// Rolling prefix type-ahead for a non-editable combo: a letter jumps to the
// next item starting with it, and repeating the same letter within Qt's
// keyboard-input interval keeps advancing (wrapping).
class RollingTypeAhead : public QObject {
public:
    explicit RollingTypeAhead(QComboBox* combo)
        : QObject(combo)
        , combo_(combo)
    {
    }

protected:
    bool eventFilter(QObject* obj, QEvent* event) override
    {
        if (event->type() != QEvent::KeyPress) {
            return QObject::eventFilter(obj, event);
        }
        auto* key = static_cast<QKeyEvent*>(event);
        const QString text = key->text();
        if (text.isEmpty() || !text.at(0).isPrint()) {
            return QObject::eventFilter(obj, event);
        }
        const QChar ch = text.at(0);
        const int count = combo_->count();
        const bool rolling = pendingKey_ == ch && rollTimer_.isValid()
            && rollTimer_.elapsed() <= QApplication::keyboardInputInterval();
        const int start = rolling ? combo_->currentIndex() + 1 : 0;
        for (int step = 0; step < count; ++step) {
            const int index = (start + step) % count;
            if (combo_->itemText(index).startsWith(ch, Qt::CaseInsensitive)) {
                combo_->setCurrentIndex(index);
                pendingKey_ = ch;
                rollTimer_.restart();
                return true;
            }
        }
        // No match: let the key through (Space, etc.) instead of swallowing it.
        return QObject::eventFilter(obj, event);
    }

private:
    QComboBox* combo_;
    QChar pendingKey_;
    QElapsedTimer rollTimer_;
};

bool isKnownImageSuffix(const QString& suffix)
{
    return saveFormatIdForSuffix(suffix) >= 0;
}

} // namespace

void setUnsavedPromptInteractive(bool interactive)
{
    g_interactive = interactive;
}

void setRequestUnsavedChoice(const UnsavedChoice* choice)
{
    g_requestChoice = choice;
}

void setNonInteractiveUnsavedChoice(UnsavedChoice choice)
{
    g_nonInteractiveChoice = choice;
}

int nonInteractiveUnsavedPromptCount()
{
    return g_nonInteractivePrompts;
}

QImage documentPreviewImage(PictureView* view, int minEdge)
{
    if (!view || !view->has_document()) {
        return QImage();
    }
    int best = -1;
    QSize size;
    const QVector<document_api::CanvasSize> levels = document_api::pyramidSizes(*view);
    for (int level = 0; level < levels.size(); ++level) {
        const QSize levelSize(levels.at(level).width, levels.at(level).height);
        if (level > 0 && qMax(levelSize.width(), levelSize.height()) < minEdge) {
            break;
        }
        best = level;
        size = levelSize;
    }
    return best < 0 ? QImage() : view->display_image(best, 0, 0, size.width(), size.height());
}

UnsavedChoice askUnsaved(QWidget* parent, const QString& documentName)
{
    if (g_requestChoice) {
        return *g_requestChoice;
    }
    if (!g_interactive) {
        ++g_nonInteractivePrompts;
        return g_nonInteractiveChoice;
    }

    QMessageBox box(QMessageBox::Warning, QStringLiteral("Kooka Pictura"),
                    QCoreApplication::translate("PicturaUi", "Save changes to \"%1\"?").arg(documentName),
                    QMessageBox::NoButton, parent);
    box.setTextFormat(Qt::PlainText);
    QPushButton* saveButton = box.addButton(QCoreApplication::translate("PicturaUi", "Save"),
                                           QMessageBox::AcceptRole);
    box.addButton(QCoreApplication::translate("PicturaUi", "Discard"), QMessageBox::DestructiveRole);
    QPushButton* cancelButton = box.addButton(QCoreApplication::translate("PicturaUi", "Cancel"),
                                             QMessageBox::RejectRole);
    box.setDefaultButton(saveButton);
    box.exec();

    const QAbstractButton* clicked = box.clickedButton();
    if (clicked == saveButton) {
        return UnsavedChoice::Save;
    }
    if (clicked == cancelButton || !clicked) {
        return UnsavedChoice::Cancel;
    }
    return UnsavedChoice::Discard;
}

void setTransformPromptInteractive(bool interactive)
{
    g_transformInteractive = interactive ? 1 : 0;
}

TransformDecision askApplyTransform(QWidget* parent)
{
    const bool interactive = g_transformInteractive < 0
        ? QGuiApplication::platformName() != QLatin1String("offscreen")
        : g_transformInteractive == 1;
    if (!interactive) {
        return TransformDecision::DontApply;
    }
    QMessageBox box(QMessageBox::Warning, QStringLiteral("Kooka Pictura"),
                    QCoreApplication::translate("PicturaUi", "Apply the transformation?"), QMessageBox::NoButton, parent);
    QPushButton* apply = box.addButton(QStringLiteral("Apply"), QMessageBox::AcceptRole);
    QPushButton* cancel = box.addButton(QStringLiteral("Cancel"), QMessageBox::RejectRole);
    box.addButton(QStringLiteral("Don't Apply"), QMessageBox::DestructiveRole);
    box.setDefaultButton(apply);
    box.setEscapeButton(cancel);
    box.exec();
    const QAbstractButton* clicked = box.clickedButton();
    if (clicked == apply) {
        return TransformDecision::Apply;
    }
    if (clicked == cancel || !clicked) {
        return TransformDecision::Cancel;
    }
    return TransformDecision::DontApply;
}

void setCropPromptInteractive(bool interactive)
{
    g_cropInteractive = interactive ? 1 : 0;
}

CropDecision askCropImage(QWidget* parent)
{
    const bool interactive = g_cropInteractive < 0
        ? QGuiApplication::platformName() != QLatin1String("offscreen")
        : g_cropInteractive == 1;
    if (!interactive) {
        return CropDecision::DontCrop;
    }
    QMessageBox box(QMessageBox::Warning, QStringLiteral("Kooka Pictura"),
                    QCoreApplication::translate("PicturaUi", "Crop the image?"), QMessageBox::NoButton, parent);
    QPushButton* crop = box.addButton(QStringLiteral("Crop"), QMessageBox::AcceptRole);
    QPushButton* cancel = box.addButton(QStringLiteral("Cancel"), QMessageBox::RejectRole);
    box.addButton(QStringLiteral("Don't Crop"), QMessageBox::DestructiveRole);
    box.setDefaultButton(crop);
    box.setEscapeButton(cancel);
    box.exec();
    const QAbstractButton* clicked = box.clickedButton();
    if (clicked == crop) {
        return CropDecision::Crop;
    }
    if (clicked == cancel || !clicked) {
        return CropDecision::Cancel;
    }
    return CropDecision::DontCrop;
}

QStringList saveFileFilters()
{
    QStringList filters;
    QString eps;
    for (const SaveFormatRow& row : saveFormatRows()) {
        QString label = QCoreApplication::translate("PicturaFiles", row.label);
        if (row.kind == SaveFormatKind::Eps) {
            eps = label;
        } else if (row.kind == SaveFormatKind::Dcs && label == eps) {
            label += QStringLiteral(" (DCS)");
        }
        filters.append(label + row.pattern);
    }
    filters.append(pluginFormatFilters());
    filters.removeAll(QString());
    filters.append(QCoreApplication::translate("PicturaFiles", "All Formats")
                   + QStringLiteral(" (*.PSD *.PSB *.PNG *.JPG *.JPEG *.JPE *.TIF *.TIFF "
                                    "*.WEBP *.JP2 *.JPF *.JPX *.JPM *.J2K *.J2C *.JPC *.BMP *.PDF *.PDP *.GIF *.EPS *.RAW *.TGA *.VDA *.ICB "
                                    "*.VST *.CIN *.PCT *.PIC *.PICT *.PCX *.AVIF *.IFF *.LBM *.ILBM *.EXR)"));
    return filters;
}

QStringList openFileFilters()
{
    QStringList filters = {
        QCoreApplication::translate("PicturaFiles", "All Formats") + QStringLiteral(" (*.PSD *.PSB *.PNG *.JPG *.JPEG *.JPE *.GIF *.BMP "
                       "*.TIF *.TIFF *.WEBP *.JP2 *.JPF *.JPX *.JPM *.J2K *.J2C *.JPC *.PDF *.PDP *.AI *.EPS *.EPSF *.PS *.DNG *.CR2 *.CR3 *.NEF *.ARW *.ORF *.ORI *.RW2 *.RWL *.RAW *.RAF *.PCT *.PIC *.PICT *.PCX *.AVIF *.IFF *.LBM *.ILBM *.EXR *.SVG)"),
        QCoreApplication::translate("PicturaFiles", "Photoshop") + QStringLiteral(" (*.PSD)"),
        QCoreApplication::translate("PicturaFiles", "Photoshop Large Format") + QStringLiteral(" (*.PSB)"),
        QCoreApplication::translate("PicturaFiles", "Images") + QStringLiteral(" (*.PNG *.JPG *.JPEG *.JPE *.GIF *.BMP *.TIF *.TIFF *.WEBP *.JP2 *.JPF *.JPX *.JPM *.J2K *.J2C *.JPC *.PCT *.PIC *.PICT *.PCX *.AVIF *.IFF *.LBM *.ILBM *.EXR)"),
        QCoreApplication::translate("PicturaFiles", "PNG") + QStringLiteral(" (*.PNG)"),
        QCoreApplication::translate("PicturaFiles", "JPEG") + QStringLiteral(" (*.JPG *.JPEG *.JPE)"),
        QCoreApplication::translate("PicturaFiles", "TIFF") + QStringLiteral(" (*.TIF *.TIFF)"),
        QCoreApplication::translate("PicturaFiles", "WebP") + QStringLiteral(" (*.WEBP)"),
        QCoreApplication::translate("PicturaFiles", "JPEG 2000") + QStringLiteral(" (*.JP2 *.JPF *.JPX *.JPM *.J2K *.J2C *.JPC)"),
        QCoreApplication::translate("PicturaFiles", "GIF") + QStringLiteral(" (*.GIF)"),
        QCoreApplication::translate("PicturaFiles", "BMP") + QStringLiteral(" (*.BMP)"),
        QCoreApplication::translate("PicturaFiles", "PICT") + QStringLiteral(" (*.PCT *.PIC *.PICT)"),
        QCoreApplication::translate("PicturaFiles", "Photoshop PDF") + QStringLiteral(" (*.PDF *.PDP)"),
        QCoreApplication::translate("PicturaFiles", "Generic PDF") + QStringLiteral(" (*.PDF *.PDP *.AI)"),
        QCoreApplication::translate("PicturaFiles", "Generic EPS") + QStringLiteral(" (*.EPS *.EPSF *.PS)"),
        QCoreApplication::translate("PicturaFiles", "SVG") + QStringLiteral(" (*.SVG)"),
        QCoreApplication::translate("PicturaFiles", "Camera Raw") + QStringLiteral(" (*.DNG *.CR2 *.CR3 *.NEF *.ARW *.ORF *.ORI *.RW2 *.RWL *.RAW *.RAF)"),
        QCoreApplication::translate("PicturaFiles", "PCX") + QStringLiteral(" (*.PCX)"),
        QCoreApplication::translate("PicturaFiles", "AVIF") + QStringLiteral(" (*.AVIF)"),
        QCoreApplication::translate("PicturaFiles", "IFF") + QStringLiteral(" (*.IFF *.LBM *.ILBM)"),
        QCoreApplication::translate("PicturaFiles", "OpenEXR") + QStringLiteral(" (*.EXR)"),
        QCoreApplication::translate("PicturaFiles", "All files") + QStringLiteral(" (*)"),
    };
    const QString allFiles = filters.takeLast();
    for (const QString& pluginFilter : pluginFormatFilters()) {
        if (!pluginFilter.isEmpty()) {
            filters.append(pluginFilter);
        }
    }
    filters.append(allFiles);
    return filters;
}

bool documentRequiresLayers(PictureView* view)
{
    return !documentIsFlat(view);
}

bool savePathNeedsFormatDialog(const QString& path, PictureView* view, bool pathIsNative,
                               bool rememberedDcs)
{
    if (path.isEmpty()) {
        return true;
    }
    if (!view || pathIsNative) {
        return false;
    }
    const QString suffix = QFileInfo(path).suffix().toLower();
    const int id = saveFormatIdForSuffix(suffix);
    // A misnamed file opened with Open As: nothing can be written to its name.
    if (id < 0) {
        return true;
    }
    if (!documentRequiresLayers(view)) {
        return false;
    }
    // A TIFF keeps its layer section unless the options discard it, and the
    // remembered DCS kind is what makes a shared .eps path a separation set.
    if (saveFormatKeepsLayers(suffix)) {
        return false;
    }
    return !(id >= 0 && rememberedDcs && id == saveFormatIdForKind(SaveFormatKind::Eps));
}

int defaultSaveFilterIndex(PictureView* view)
{
    if (!view || documentRequiresLayers(view)) {
        return 0; // Photoshop (*.PSD)
    }
    // Source names are catalog aliases, so "pdp" selects the PDF filter; PDF
    // opens record source_format = "pdf", so this is only reachable via aliases.
    const int id = saveFormatIdForSourceName(output_format(*view).toLower());
    const int index = saveFormatFilterIndexForId(id);
    return index < 0 ? 0 : index;
}

bool isRasterImageSuffix(const QString& suffix) { return saveFormatIsRasterSuffix(suffix); }

bool saveAsNeedsFeatureWarning(const QString& path, PictureView* view)
{
    const QString suffix = QFileInfo(path).suffix().toLower();
    const int id = saveFormatIdForSuffix(suffix);
    // TIFF keeps the layer section unless its dialog selects Discard; that is
    // a user choice, not a silent flatten.
    if (id < 0 || !saveFormatHasFlag(id, kSaveFormatRaster)
        || saveFormatHasFlag(id, kSaveFormatKeepsLayers)) {
        return false;
    }
    return documentRequiresLayers(view);
}

QString defaultSuffixForFilter(int filterIndex)
{
    const QVector<SaveFormatRow>& rows = saveFormatRows();
    return filterIndex >= 0 && filterIndex < rows.size() ? rows.at(filterIndex).canonicalSuffix
                                                         : QStringLiteral(".psd");
}

QString lowercasedImageSuffix(const QString& path)
{
    const QString suffix = QFileInfo(path).suffix();
    if (suffix.isEmpty() || !isKnownImageSuffix(suffix.toLower())) {
        return path;
    }
    QString base = path;
    base.chop(suffix.size());
    return base + suffix.toLower();
}

namespace {

// A known image extension in the case chosen in Preferences > File Handling.
QString casedImageSuffix(const QString& path)
{
    const QString lower = lowercasedImageSuffix(path);
    const QString suffix = QFileInfo(lower).suffix();
    if (!loadPreferences().upperCaseExtension || !isKnownImageSuffix(suffix)) {
        return lower;
    }
    return lower.chopped(suffix.size()) + suffix.toUpper();
}

} // namespace

QString pathForSaveFilter(const QString& path, int chosenFilter, int fallbackFilter)
{
    const QStringList& filters = saveFileFilters();
    const int allFormats = filters.size() - 1;
    if (chosenFilter == allFormats && !QFileInfo(path).suffix().isEmpty()) {
        return casedImageSuffix(path);
    }
    const int effective =
        chosenFilter >= 0 && chosenFilter < filters.size() ? chosenFilter : fallbackFilter;
    const QString suffix = chosenFilter == allFormats
                               ? defaultSuffixForFilter(fallbackFilter)
                               : defaultSuffixForFilter(effective);
    const QFileInfo info(path);
    const QString name = info.suffix().isEmpty() ? info.fileName() : info.completeBaseName();
    const QString dir = info.path() == QStringLiteral(".") ? QString() : info.path();
    const QString joined = dir.isEmpty() ? name : dir + QLatin1Char('/') + name;
    return casedImageSuffix(joined + suffix);
}

namespace {

QStringList g_dialogRecentPaths;

// Qt's sidebar accepts only browsable directories; everything else is dropped.
// Dedup is by canonical path so a symlink or bind-mount alias collapses.
void addPlace(QList<QUrl>& urls, QSet<QString>& seen, const QString& path)
{
    if (path.isEmpty()) {
        return;
    }
    const QFileInfo info(QDir::cleanPath(path));
    if (!info.exists() || !info.isDir()) {
        return;
    }
    const QString canonical = info.canonicalFilePath();
    const QString key = canonical.isEmpty() ? info.absoluteFilePath() : canonical;
    if (key.isEmpty() || seen.contains(key)) {
        return;
    }
    seen.insert(key);
    urls.append(QUrl::fromLocalFile(key));
}

void addMountedVolumes(QList<QUrl>& urls, QSet<QString>& seen)
{
    static const QSet<QString> pseudo = {
        QStringLiteral("proc"),       QStringLiteral("sysfs"),
        QStringLiteral("tmpfs"),      QStringLiteral("devtmpfs"),
        QStringLiteral("devpts"),     QStringLiteral("cgroup"),
        QStringLiteral("cgroup2"),    QStringLiteral("overlay"),
        QStringLiteral("squashfs"),   QStringLiteral("ramfs"),
        QStringLiteral("securityfs"), QStringLiteral("debugfs"),
        QStringLiteral("tracefs"),    QStringLiteral("configfs"),
        QStringLiteral("fusectl"),    QStringLiteral("mqueue"),
        QStringLiteral("hugetlbfs"),  QStringLiteral("binfmt_misc"),
        QStringLiteral("pstore"),     QStringLiteral("autofs"),
        QStringLiteral("efivarfs"),   QStringLiteral("nsfs"),
    };
    for (const QStorageInfo& volume : QStorageInfo::mountedVolumes()) {
        if (!volume.isValid() || !volume.isReady()
            || pseudo.contains(QString::fromLatin1(volume.fileSystemType()))) {
            continue;
        }
        addPlace(urls, seen, volume.rootPath());
    }
}

void addStandardLocations(QList<QUrl>& urls, QSet<QString>& seen)
{
    static const QStandardPaths::StandardLocation locations[] = {
        QStandardPaths::HomeLocation,      QStandardPaths::DesktopLocation,
        QStandardPaths::DocumentsLocation, QStandardPaths::DownloadLocation,
        QStandardPaths::PicturesLocation,  QStandardPaths::MusicLocation,
        QStandardPaths::MoviesLocation,
    };
    for (QStandardPaths::StandardLocation location : locations) {
        for (const QString& path : QStandardPaths::standardLocations(location)) {
            addPlace(urls, seen, path);
        }
    }
}

// KDE Places: <bookmark href="file:///...">; the rest (trash:/, remote:/,
// recentlyused:/) are KIO URLs Qt's dialog cannot browse.
void addXbelBookmarks(QList<QUrl>& urls, QSet<QString>& seen, const QString& file)
{
    QFile xbel(file);
    if (!xbel.open(QIODevice::ReadOnly)) {
        return;
    }
    QXmlStreamReader xml(&xbel);
    while (!xml.atEnd()) {
        if (xml.readNext() != QXmlStreamReader::StartElement
            || xml.name() != QLatin1String("bookmark")) {
            continue;
        }
        const QString href = xml.attributes().value(QLatin1String("href")).toString();
        if (href.startsWith(QLatin1String("file://"))) {
            addPlace(urls, seen, QUrl(href).toLocalFile());
        }
    }
}

// GTK places: one "file:///path Label" per line.
void addGtkBookmarks(QList<QUrl>& urls, QSet<QString>& seen, const QString& file)
{
    QFile bookmarks(file);
    if (!bookmarks.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return;
    }
    while (!bookmarks.atEnd()) {
        const QString line = QString::fromUtf8(bookmarks.readLine()).trimmed();
        if (line.isEmpty() || line.startsWith(QLatin1Char('#'))) {
            continue;
        }
        const int space = line.indexOf(QLatin1Char(' '));
        const QString uri = space < 0 ? line : line.left(space);
        if (uri.startsWith(QLatin1String("file://"))) {
            addPlace(urls, seen, QUrl(uri).toLocalFile());
        }
    }
}

} // namespace

QList<QUrl> fileDialogPlaces()
{
    QList<QUrl> urls;
    QSet<QString> seen;
    addPlace(urls, seen, QStringLiteral("/"));
    addMountedVolumes(urls, seen);
    addStandardLocations(urls, seen);
    // XDG-correct lookup so a non-default XDG_DATA_HOME/XDG_CONFIG_HOME works;
    // the system data dirs are included for distribution-wide places.
    for (const QString& dir :
         QStandardPaths::standardLocations(QStandardPaths::GenericDataLocation)) {
        addXbelBookmarks(urls, seen, dir + QStringLiteral("/user-places.xbel"));
    }
    for (const QString& dir :
         QStandardPaths::standardLocations(QStandardPaths::GenericConfigLocation)) {
        addGtkBookmarks(urls, seen, dir + QStringLiteral("/gtk-3.0/bookmarks"));
    }
    for (const QString& path : g_dialogRecentPaths) {
        addPlace(urls, seen, QFileInfo(path).absolutePath());
    }
    return urls;
}

void setFileDialogRecentPaths(const QStringList& paths)
{
    g_dialogRecentPaths = paths;
}

bool usesPortalFileDialog()
{
    // A sandbox reaches host files only through the desktop portal, and the
    // built-in dialog would show the sandbox filesystem instead. The override is
    // a test/environment hook.
    return qEnvironmentVariableIsSet("FLATPAK_ID") || qEnvironmentVariableIsSet("SNAP")
        || qEnvironmentVariableIsSet("SNAP_NAME")
        || qEnvironmentVariableIsSet("PICTURA_PORTAL_FILE_DIALOG");
}

void installRollingTypeAhead(QComboBox* combo)
{
    if (!combo) {
        return;
    }
    combo->setEditable(false);
    combo->setInsertPolicy(QComboBox::NoInsert);
    combo->installEventFilter(new RollingTypeAhead(combo));
}

namespace {

// A sandbox must use the platform/portal chooser to reach host files; a native
// install uses the built-in dialog so the enriched Places sidebar and the
// rolling type combo stay under our control. `setSidebarUrls` and the rolling
// install are harmless when a native/portal helper is in use (no Qt widgets).
void configureFileDialog(QFileDialog& dialog, const QStringList& filters,
                         QString* selectedFilter)
{
    const bool portal = usesPortalFileDialog();
    dialog.setOption(QFileDialog::DontUseNativeDialog, !portal);
    dialog.setNameFilters(filters);
    if (!portal) {
        // The platform/portal chooser owns its own places; only the built-in
        // dialog can be populated from here.
        dialog.setSidebarUrls(fileDialogPlaces());
    }
    if (selectedFilter && !selectedFilter->isEmpty()) {
        dialog.selectNameFilter(*selectedFilter);
    }
    // Qt names its combo "fileTypeCombo"; fall back to the dialog's only combo
    // if that private name ever changes.
    QComboBox* typeCombo = dialog.findChild<QComboBox*>(QStringLiteral("fileTypeCombo"));
    if (!typeCombo) {
        typeCombo = dialog.findChild<QComboBox*>();
    }
    installRollingTypeAhead(typeCombo);
}

// KWin's "Dialog Parent" effect dims the parent of a modal window. Run the file
// dialog without Qt's modal hint (so the effect does not fire) and block the
// main window's input with an event filter instead: disabling the window would
// disable the child dialog too, and a real modal window is what triggers the
// dim. The portal chooser is a separate host window, so its modality is left
// alone.
// The canvas still takes a middle-button drag and the wheel, so the image can
// be panned (and wheel-zoomed) to look around while a dialog previews on it.
// ponytail: this only dodges the compositor effect; a user with "Dim Inactive"
// enabled would still see the blocked window dimmed on focus loss.
std::function<bool(QKeyEvent*)>& navigationKeys()
{
    static std::function<bool(QKeyEvent*)> handler;
    return handler;
}

std::function<bool()>& canvasSampling()
{
    static std::function<bool()> active;
    return active;
}

std::function<bool()>& canvasBrush()
{
    static std::function<bool()> active;
    return active;
}

std::function<void(ImageView*, const QPointF&)>& canvasHover()
{
    static std::function<void(ImageView*, const QPointF&)> hover;
    return hover;
}

using ToolHostProvider = std::function<ToolController*()>;
using ViewHostProvider = std::function<ImageView*()>;

ToolHostProvider& canvasTools()
{
    static ToolHostProvider tools;
    return tools;
}

ViewHostProvider& canvasView()
{
    static ViewHostProvider view;
    return view;
}

class DialogInputBlocker : public QObject
{
public:
    DialogInputBlocker(QWidget* blocked, QWidget* dialog, QObject* parent)
        : QObject(parent)
        , blocked_(blocked)
        , dialog_(dialog)
    {
        // Edit > Undo is application-wide, which made a dialog's own Ctrl+Z
        // ambiguous, so neither ran. It is blocked here anyway: narrow it.
        const QList<QAction*> actions = blocked ? blocked->findChildren<QAction*>() : QList<QAction*>();
        for (QAction* action : actions) {
            if (action->shortcutContext() == Qt::ApplicationShortcut) {
                action->setShortcutContext(Qt::WindowShortcut);
                narrowed_.append(action);
            }
        }
    }

    ~DialogInputBlocker() override
    {
        for (const QPointer<QAction>& action : narrowed_) {
            if (action) {
                action->setShortcutContext(Qt::ApplicationShortcut);
            }
        }
    }

protected:
    bool eventFilter(QObject* watched, QEvent* event) override
    {
        switch (event->type()) {
        case QEvent::Shortcut: {
            // The frame's menu shortcuts stay blocked; a QShortcut the dialog
            // itself owns (its preview zoom keys) still fires.
            auto* shortcut = qobject_cast<QShortcut*>(watched);
            auto* owner = shortcut ? qobject_cast<QWidget*>(shortcut->parent()) : nullptr;
            return !owner || !blocked_ || owner->window() == blocked_;
        }
        case QEvent::KeyPress:
        case QEvent::KeyRelease:
        case QEvent::ShortcutOverride:
        case QEvent::MouseButtonPress:
        case QEvent::MouseButtonRelease:
        case QEvent::MouseButtonDblClick:
        case QEvent::MouseMove:
        case QEvent::Wheel:
        case QEvent::ContextMenu:
        case QEvent::TouchBegin:
        case QEvent::TouchUpdate:
        case QEvent::TouchEnd:
            break;
        default:
            return QObject::eventFilter(watched, event);
        }
        auto* widget = qobject_cast<QWidget*>(watched);
        if (!widget || !blocked_) {
            return QObject::eventFilter(watched, event);
        }
        // A key the dialog's own shortcuts did not take may be a canvas zoom.
        if (event->type() == QEvent::KeyPress && widget->window() != blocked_
            && navigationKeys() && navigationKeys()(static_cast<QKeyEvent*>(event))) {
            return true;
        }
        if (widget->window() != blocked_) {
            return QObject::eventFilter(watched, event);
        }
        if (isCanvasNavigation(widget, event) || isCanvasSample(widget, event)
            || isCanvasBrush(widget, event)) {
            if (event->type() == QEvent::MouseButtonPress && dialog_) {
                dialog_->raise();
                dialog_->activateWindow();
                QPointer<QWidget> dialog(dialog_);
                QTimer::singleShot(0, dialog_, [dialog]() {
                    if (dialog) {
                        dialog->raise();
                        dialog->activateWindow();
                    }
                });
            }
            return QObject::eventFilter(watched, event);
        }
        reportHover(widget, event);
        // Swallow only input addressed to the blocked top-level window; the
        // dialog and its popups are separate windows and pass through. A click
        // there brings the dialog forward, as a modal one would: on macOS it
        // can fall behind the frame when a native file panel closes, and the
        // frame then looked dead (#1784).
        if (event->type() == QEvent::MouseButtonPress && dialog_) {
            dialog_->raise();
            dialog_->activateWindow();
        }
        return true;
    }

private:
    // A middle-button press / drag / release or a wheel turn over a canvas.
    static bool isCanvasNavigation(QWidget* widget, QEvent* event)
    {
        bool navigation = event->type() == QEvent::Wheel;
        if (auto* mouse = dynamic_cast<QMouseEvent*>(event)) {
            navigation = event->type() != QEvent::MouseButtonDblClick
                         && (mouse->button() == Qt::MiddleButton
                             || (event->type() == QEvent::MouseMove
                                 && mouse->buttons() == Qt::MiddleButton));
        }
        return navigation && overCanvas(widget);
    }

    // A left-button press / release or a hover over a canvas while a dialog's
    // eyedropper has armed the canvas sampler.
    static bool isCanvasSample(QWidget* widget, QEvent* event)
    {
        auto* mouse = dynamic_cast<QMouseEvent*>(event);
        if (!mouse || event->type() == QEvent::MouseButtonDblClick || !canvasSampling()
            || !canvasSampling()()) {
            return false;
        }
        const bool left = event->type() == QEvent::MouseMove
                              ? !(mouse->buttons() & ~Qt::LeftButton)
                              : mouse->button() == Qt::LeftButton;
        // A press on another tile would activate it before the sampler runs.
        auto* canvas = dialogCanvasView();
        return left && canvas && (widget == canvas || canvas->isAncestorOf(widget));
    }

    static ImageView* canvasOf(QWidget* widget)
    {
        for (QWidget* w = widget; w; w = w->parentWidget()) {
            if (auto* canvas = qobject_cast<ImageView*>(w)) {
                return canvas;
            }
        }
        return nullptr;
    }

    static bool overCanvas(QWidget* widget) { return canvasOf(widget) != nullptr; }

    static void reportHover(QWidget* widget, QEvent* event)
    {
        if (event->type() != QEvent::MouseMove || !canvasHover()) {
            return;
        }
        auto* mouse = static_cast<QMouseEvent*>(event);
        ImageView* canvas = canvasOf(widget);
        if (canvas && mouse->buttons() == Qt::NoButton) {
            canvasHover()(canvas,
                          canvas->widgetToImage(widget->mapTo(canvas, mouse->position())));
        }
    }

    // A hover or left-button press/drag/release over a canvas while a dialog's
    // refinement brush is armed.
    static bool isCanvasBrush(QWidget* widget, QEvent* event)
    {
        auto* mouse = dynamic_cast<QMouseEvent*>(event);
        if (!mouse || event->type() == QEvent::MouseButtonDblClick || !canvasBrush()
            || !canvasBrush()()) {
            return false;
        }
        const bool left = event->type() == QEvent::MouseMove
                              ? (mouse->buttons() & ~Qt::LeftButton) == Qt::NoButton
                              : mouse->button() == Qt::LeftButton;
        return left && overCanvas(widget);
    }

    QPointer<QWidget> blocked_;
    QPointer<QWidget> dialog_;
    QList<QPointer<QAction>> narrowed_;
};

int runFileDialog(QFileDialog& dialog, QWidget* parent)
{
    const QString before = rememberedFileDialogDirectory();
    const int result = usesPortalFileDialog() ? dialog.exec() : runDialog(dialog, parent);
    const QString chosen = result == QDialog::Accepted
        ? documentDirectory(dialog.selectedFiles().value(0)) : QString();
    // Qt's destructor stores the folder the dialog started in, so record the
    // folder the user chose after it; a cancelled dialog keeps the previous one.
    QObject::connect(&dialog, &QObject::destroyed, qApp,
                     [directory = chosen.isEmpty() ? before : chosen] {
                         QSettings settings(QSettings::UserScope, QStringLiteral("QtProject"));
                         const QString key = QStringLiteral("FileDialog/lastVisited");
                         if (directory.isEmpty()) {
                             settings.remove(key);
                         } else {
                             settings.setValue(key, QUrl::fromLocalFile(directory).toString());
                         }
                     });
    return result;
}

} // namespace

void setDialogNavigationKeys(std::function<bool(QKeyEvent*)> handler)
{
    navigationKeys() = std::move(handler);
}

void setDialogCanvasSampling(std::function<bool()> active)
{
    canvasSampling() = std::move(active);
}

void setDialogCanvasBrush(std::function<bool()> active)
{
    canvasBrush() = std::move(active);
}

void setDialogCanvasHover(std::function<void(ImageView*, const QPointF&)> hover)
{
    canvasHover() = std::move(hover);
}

void setDialogCanvasToolHosts(std::function<ToolController*()> tools,
                              std::function<ImageView*()> canvas)
{
    canvasTools() = std::move(tools);
    canvasView() = std::move(canvas);
}

ToolController* dialogCanvasTools()
{
    return canvasTools() ? canvasTools()() : nullptr;
}

ImageView* dialogCanvasView()
{
    return canvasView() ? canvasView()() : nullptr;
}

int runDialog(QDialog& dialog, QWidget* parent)
{
    if (!parent) {
        return dialog.exec();
    }
    QPointer<QWidget> blocked = parent->window();
    DialogInputBlocker blocker(blocked, &dialog, qApp);
    qApp->installEventFilter(&blocker);
    dialog.setWindowModality(Qt::NonModal);
    dialog.show();
    if (native_window::available() && blocked) {
        native_window::attachAsNormalChild(&dialog, blocked);
    }
    QEventLoop loop;
    QObject::connect(&dialog, &QDialog::finished, &loop, &QEventLoop::quit);
    loop.exec();
    qApp->removeEventFilter(&blocker);
    return dialog.result();
}

void addZoomShortcuts(QWidget* dialog, QAbstractButton* zoomIn, QAbstractButton* zoomOut)
{
    auto* in = new QShortcut(dialog);
    in->setKeys({QKeySequence(QStringLiteral("Ctrl++")), QKeySequence(QStringLiteral("Ctrl+=")),
                 QKeySequence(QStringLiteral("Ctrl+Shift+=")),
                 QKeySequence(QStringLiteral("Ctrl+Shift++"))});
    QObject::connect(in, &QShortcut::activated, zoomIn, &QAbstractButton::click);
    // The keymap can offer one press as several of these keys; all are ours.
    QObject::connect(in, &QShortcut::activatedAmbiguously, zoomIn, &QAbstractButton::click);
    auto* out = new QShortcut(QKeySequence(QStringLiteral("Ctrl+-")), dialog);
    QObject::connect(out, &QShortcut::activated, zoomOut, &QAbstractButton::click);
}

QString dialogDirectoryFromStored(const QString& stored)
{
    if (stored.isEmpty()) {
        return QString();
    }
    const QUrl url(stored);
    const QString path = url.isLocalFile() ? url.toLocalFile() : stored;
    return QFileInfo(path).isDir() ? path : QString();
}

QString documentDirectory(const QString& documentPath)
{
    // Guard the empty path: QFileInfo("").absolutePath() is the working dir.
    return documentPath.isEmpty() ? QString() : QFileInfo(documentPath).absolutePath();
}

QStringList stackSourceSuffixes()
{
    return {QStringLiteral("psd"),  QStringLiteral("psb"), QStringLiteral("png"),
            QStringLiteral("jpg"),  QStringLiteral("jpeg"), QStringLiteral("jpe"),
            QStringLiteral("gif"),  QStringLiteral("bmp"), QStringLiteral("tif"),
            QStringLiteral("tiff"), QStringLiteral("webp")};
}

QStringList stackSourceFilters()
{
    return {QStringLiteral("All Supported (*.PSD *.PSB *.PNG *.JPG *.JPEG *.JPE *.GIF "
                           "*.BMP *.TIF *.TIFF *.WEBP)"),
            QStringLiteral("Photoshop (*.PSD *.PSB)"),
            QStringLiteral("Images (*.PNG *.JPG *.JPEG *.JPE *.GIF *.BMP *.TIF *.TIFF *.WEBP)"),
            QStringLiteral("All files (*)")};
}

QString rememberedFileDialogDirectory()
{
    // Qt persists the dialog's last folder itself, but reconstructs it with
    // QUrl::fromLocalFile (it was saved as a file:// URL), which mangles the
    // path and resets an empty-dir dialog to the working directory on restart.
    // Read the same Qt-owned key with the correct conversion.
    // ponytail: depends on Qt's key name; switch to an app-owned key if it moves.
    QSettings settings(QSettings::UserScope, QStringLiteral("QtProject"));
    return dialogDirectoryFromStored(
        settings.value(QStringLiteral("FileDialog/lastVisited")).toString());
}

QString defaultFileDialogDirectory()
{
    const QString remembered = rememberedFileDialogDirectory();
    // First run, or the remembered folder was moved/deleted: start at home.
    return remembered.isEmpty() ? QDir::homePath() : remembered;
}

QString saveAsStartPath(const QString& documentPath)
{
    if (documentPath.isEmpty()) {
        return documentPath;
    }
    const Preferences prefs = loadPreferences();
    // The dialog asks about overwriting the name it shows, so propose the name
    // that will be written.
    const QString path = casedImageSuffix(documentPath);
    if (prefs.saveAsToOriginalFolder) {
        return path;
    }
    return QDir(defaultFileDialogDirectory()).filePath(QFileInfo(path).fileName());
}

namespace {

SaveFileNameProvider g_saveFileNameForTest;
OpenFileNameProvider g_openFileNameForTest;

} // namespace

void setSaveFileNameProviderForTest(SaveFileNameProvider provider)
{
    g_saveFileNameForTest = std::move(provider);
}

void setOpenFileNameProviderForTest(OpenFileNameProvider provider)
{
    g_openFileNameForTest = std::move(provider);
}

namespace {

bool confirmReplace(QWidget* parent, const QString& caption, const QString& path)
{
    QMessageBox prompt(QMessageBox::Question, caption,
        QObject::tr("%1 already exists. Do you want to replace it?").arg(QFileInfo(path).fileName()),
        QMessageBox::Yes | QMessageBox::No, parent);
    prompt.setTextFormat(Qt::PlainText);
    prompt.setDefaultButton(QMessageBox::No);
    return prompt.exec() == QMessageBox::Yes;
}

// Save As and Save a Copy change the extension after the dialog. Qt would ask
// about the name in the dialog, so this one asks about the path written.
class DocumentSaveDialog : public QFileDialog {
public:
    DocumentSaveDialog(QWidget* parent, const QString& caption, const QString& dir, int fallback)
        : QFileDialog(parent, caption, dir)
        , fallback_(fallback)
    {
    }

    QString writtenPath() const
    {
        const QString path = selectedFiles().value(0);
        return path.isEmpty() ? path
                              : pathForSaveFilter(path, saveFileFilters().indexOf(selectedNameFilter()),
                                                  fallback_);
    }

    // Show the written name: selecting a type makes Qt copy the upper-case
    // suffix of its pattern into the field.
    void followWrittenName()
    {
        auto* name = findChild<QLineEdit*>(QStringLiteral("fileNameEdit"));
        if (!name) {
            return;
        }
        const auto recase = [name] {
            const QString cased = casedImageSuffix(name->text());
            if (cased != name->text()) {
                name->setText(cased);
            }
        };
        recase();
        connect(this, &QFileDialog::filterSelected, name, recase, Qt::QueuedConnection);
    }

protected:
    void accept() override
    {
        // The platform chooser has closed by now; getSaveFileName asks for it.
        const QString path = writtenPath();
        if (testOption(QFileDialog::DontUseNativeDialog) && !path.isEmpty()
            && !QFileInfo(selectedFiles().value(0)).isDir() && QFileInfo(path).isFile()
            && !confirmReplace(this, windowTitle(), path)) {
            return;
        }
        QFileDialog::accept();
    }

private:
    int fallback_;
};

QString getDocumentSaveName(QWidget* parent, const QString& caption, const QString& dir,
                            const QStringList& filters, QString* selectedFilter, int fallback)
{
    DocumentSaveDialog dialog(parent, caption, dir.isEmpty() ? defaultFileDialogDirectory() : dir,
                              fallback);
    dialog.setAcceptMode(QFileDialog::AcceptSave);
    dialog.setFileMode(QFileDialog::AnyFile);
    const bool portal = usesPortalFileDialog();
    dialog.setOption(QFileDialog::DontConfirmOverwrite, !portal);
    configureFileDialog(dialog, filters, selectedFilter);
    dialog.followWrittenName();
    if (runFileDialog(dialog, parent) != QDialog::Accepted) {
        return {};
    }
    if (selectedFilter) {
        *selectedFilter = dialog.selectedNameFilter();
    }
    const QString path = dialog.writtenPath();
    if (portal && path != dialog.selectedFiles().value(0) && QFileInfo(path).isFile()
        && !confirmReplace(parent, caption, path)) {
        return {};
    }
    return path;
}

} // namespace

QString getSaveFileName(QWidget* parent, const QString& caption, const QString& dir,
                        const QStringList& filters, QString* selectedFilter,
                        bool confirmOverwrite, const QString& defaultSuffix, int documentFallback)
{
    if (g_saveFileNameForTest) {
        return g_saveFileNameForTest(parent, caption, dir, filters, selectedFilter);
    }
    if (documentFallback >= 0) {
        return getDocumentSaveName(parent, caption, dir, filters, selectedFilter, documentFallback);
    }
    QFileDialog dialog(parent, caption,
                       dir.isEmpty() ? defaultFileDialogDirectory() : dir);
    dialog.setAcceptMode(QFileDialog::AcceptSave);
    dialog.setFileMode(QFileDialog::AnyFile);
    dialog.setOption(QFileDialog::DontConfirmOverwrite, !confirmOverwrite);
    configureFileDialog(dialog, filters, selectedFilter);
    const bool resolvePortalSuffix = !defaultSuffix.isEmpty() && usesPortalFileDialog();
    if (!resolvePortalSuffix) {
        dialog.setDefaultSuffix(defaultSuffix);
    }
    if (runFileDialog(dialog, parent) != QDialog::Accepted) {
        return QString();
    }
    if (selectedFilter) {
        *selectedFilter = dialog.selectedNameFilter();
    }
    QString path = dialog.selectedFiles().value(0);
    // A portal may check the raw name before Qt appends a native-dialog suffix.
    if (resolvePortalSuffix && !path.isEmpty() && QFileInfo(path).suffix().isEmpty()) {
        path += QLatin1Char('.') + defaultSuffix;
        if (confirmOverwrite && QFileInfo::exists(path) && !confirmReplace(parent, caption, path)) {
            return {};
        }
    }
    return path;
}

namespace {

QStringList runOpenFileDialog(QWidget* parent, const QString& caption, const QString& dir,
                              const QStringList& filters, QString* selectedFilter,
                              QFileDialog::FileMode mode)
{
    if (g_openFileNameForTest) {
        const QString selected = g_openFileNameForTest(parent, caption, dir, filters, selectedFilter);
        return selected.isEmpty() ? QStringList{} : QStringList{selected};
    }
    QFileDialog dialog(parent, caption,
                       dir.isEmpty() ? defaultFileDialogDirectory() : dir);
    dialog.setAcceptMode(QFileDialog::AcceptOpen);
    dialog.setFileMode(mode);
    configureFileDialog(dialog, filters, selectedFilter);
    if (runFileDialog(dialog, parent) != QDialog::Accepted) {
        return {};
    }
    if (selectedFilter) {
        *selectedFilter = dialog.selectedNameFilter();
    }
    return dialog.selectedFiles();
}

} // namespace

QString getOpenFileName(QWidget* parent, const QString& caption, const QString& dir,
                        const QStringList& filters, QString* selectedFilter)
{
    return runOpenFileDialog(parent, caption, dir, filters, selectedFilter,
                             QFileDialog::ExistingFile)
        .value(0);
}

QStringList getOpenFileNames(QWidget* parent, const QString& caption, const QString& dir,
                             const QStringList& filters, QString* selectedFilter)
{
    return runOpenFileDialog(parent, caption, dir, filters, selectedFilter,
                             QFileDialog::ExistingFiles);
}

} // namespace pictura
