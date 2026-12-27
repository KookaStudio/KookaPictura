#include "save_for_web_dialog.h"

#include "dialogs.h"
#include "protected_output.h"
#include "save_optimized_dialog.h"

#include <QtCore/QDate>
#include <QtCore/QDir>
#include <QtCore/QFile>
#include <QtCore/QFileInfo>
#include <QtCore/QSet>
#include <QtCore/QSignalBlocker>
#include <QtCore/QTemporaryFile>
#include <QtCore/QUrl>
#include <QtGui/QColor>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QLabel>
#include <QtWidgets/QListWidget>
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QVBoxLayout>

#include <algorithm>
#include <limits>
#include <utility>

namespace pictura {
namespace {

constexpr int noSelection = std::numeric_limits<int>::max();

bool indexed(int format)
{
    return format == SaveForWebDialog::Gif || format == SaveForWebDialog::Png8;
}

QString qtString(const ::rust::String& value)
{
    return QString::fromUtf8(value.data(), qsizetype(value.size()));
}

::rust::String rustString(const QString& value)
{
    return ::rust::String(value.toStdString());
}

QRect scaleBounds(const ExportSlice& slice, const QSize& source, const QSize& target)
{
    const double sx = source.width() > 0 ? double(target.width()) / source.width() : 1.0;
    const double sy = source.height() > 0 ? double(target.height()) / source.height() : 1.0;
    const int left = qRound(slice.x * sx);
    const int top = qRound(slice.y * sy);
    const int right = qRound((slice.x + slice.width) * sx);
    const int bottom = qRound((slice.y + slice.height) * sy);
    return QRect(left, top, right - left, bottom - top);
}

QString safeComponent(QString source, const WebOutputSettings& options)
{
    source = source.normalized(options.macNames ? QString::NormalizationForm_D
                                                 : QString::NormalizationForm_C);
    source = source.left(75).trimmed();
    for (QChar& ch : source) {
        const auto code = ch.unicode();
        const bool common = code < 32 || code == 127 || QStringView(u"/\\:").contains(ch);
        const bool windows = options.windowsNames && QStringView(u"<>?\"|*").contains(ch);
        const bool unixRestricted = options.unixNames && !(ch.isLetterOrNumber() || QStringView(u"._-").contains(ch));
        if (common || windows || unixRestricted) {
            ch = u'_';
        }
    }
    while (source.startsWith(u'.')) {
        source.remove(0, 1);
    }
    if (options.windowsNames || options.macNames) {
        while (source.endsWith(u'.') || source.endsWith(u' ')) {
            source.chop(1);
        }
    }
    if (source.isEmpty()) {
        source = QStringLiteral("slice");
    }
    if (options.windowsNames) {
        const QString head = source.section(u'.', 0, 0).trimmed().toUpper();
        const bool device = head == QStringLiteral("CON") || head == QStringLiteral("PRN")
            || head == QStringLiteral("AUX") || head == QStringLiteral("NUL")
            || (head.size() == 4 && (head.startsWith(QStringLiteral("COM"))
                                    || head.startsWith(QStringLiteral("LPT")))
                && head.back().isDigit());
        if (device) {
            source.prepend(u'_');
        }
    }
    return source;
}

QString uniqueName(QString name, QSet<QString>& used)
{
    const QString stem = QFileInfo(name).completeBaseName();
    const QString suffix = QFileInfo(name).suffix();
    int sequence = 2;
    while (used.contains(name.toCaseFolded())) {
        name = QStringLiteral("%1_%2").arg(stem).arg(sequence++);
        if (!suffix.isEmpty()) {
            name += u'.' + suffix;
        }
    }
    used.insert(name.toCaseFolded());
    return name;
}

QString alphaNumber(int number)
{
    QString result;
    for (; number > 0; number = (number - 1) / 26) {
        result.prepend(QChar(static_cast<char16_t>(u'a' + (number - 1) % 26)));
    }
    return result;
}

QString templateName(const QString& pattern, const QString& document, const QString& slice,
                     int number, const QString& suffix, const QString& date)
{
    QString output;
    for (qsizetype pos = 0; pos < pattern.size();) {
        if (pattern[pos] != u'{') {
            output += pattern[pos++];
            continue;
        }
        const qsizetype end = pattern.indexOf(u'}', pos + 1);
        if (end < 0) {
            output += pattern.mid(pos);
            break;
        }
        const QStringView token = QStringView(pattern).mid(pos + 1, end - pos - 1);
        if (token == u"document") {
            output += document;
        } else if (token == u"slice") {
            output += slice;
        } else if (token == u"word") {
            output += QStringLiteral("slice");
        } else if (token == u"number") {
            output += QStringLiteral("%1").arg(number, 2, 10, QLatin1Char('0'));
        } else if (token == u"letter") {
            output += alphaNumber(number);
        } else if (token == u"date") {
            output += date;
        } else if (token == u"extension") {
            output += suffix;
        } else {
            output += pattern.mid(pos, end - pos + 1);
        }
        pos = end + 1;
    }
    return output;
}

bool safeOutputPath(const QString& path)
{
    const QFileInfo target(path);
    return !target.isSymLink() && (!target.exists() || target.isFile())
        && !output_path_protected(path);
}

bool writeOutput(const QString& path, const QByteArray& data, bool replace)
{
    if (data.isEmpty() || !safeOutputPath(path)) {
        return false;
    }
    if (replace) {
        ProtectedOutput file(path);
        return file.open(QIODevice::WriteOnly) && file.write(data) == data.size()
            && file.commit();
    }
    QTemporaryFile file(QFileInfo(path).absoluteDir().filePath(QStringLiteral(".pictura-export-XXXXXX")));
    if (!file.open() || file.write(data) != data.size() || !file.flush()
        || !safeOutputPath(path) || !file.rename(path)) {
        return false;
    }
    file.setAutoRemove(false);
    return true;
}

QString percentPath(const QString& path)
{
    return QString::fromLatin1(QUrl::toPercentEncoding(path, QByteArrayLiteral("/")));
}

QByteArray spacerGif()
{
    return QByteArray::fromHex(
        "47494638396101000100800000000000ffffff21f90401000000002c00000000010001000002024401003b");
}

WebSliceHtmlSettings markupSettings(const WebOutputSettings& output, const QString& background)
{
    WebSliceHtmlSettings settings{};
    settings.layout = output.layout;
    settings.xhtml = output.xhtml;
    settings.tag_case = output.tagCase;
    settings.attribute_case = output.attributeCase;
    settings.indentation = output.indentation;
    settings.line_ending = output.lineEnding;
    settings.comments = output.comments;
    settings.always_alt = output.alwaysAlt;
    settings.quote_attributes = output.quoteAttributes;
    settings.close_tags = output.closeTags;
    settings.zero_margins = output.zeroMargins;
    settings.empty_cells = output.emptyCells;
    settings.td_dimensions = output.tdDimensions;
    settings.spacer_cells = output.spacerCells;
    settings.css_reference = output.cssReference;
    settings.background_color = rustString(QColor(output.backgroundColor).name());
    settings.background_image = rustString(background);
    settings.tile_background = output.tileBackground;
    return settings;
}

} // namespace

void SaveForWebDialog::buildSliceControls(QVBoxLayout* layout)
{
    sliceControls_ = new QWidget(this);
    auto* panel = new QVBoxLayout(sliceControls_);
    panel->setContentsMargins(0, 0, 0, 0);
    auto* label = new QLabel(tr("Slices"), sliceControls_);
    sliceList_ = new QListWidget(sliceControls_);
    sliceList_->setObjectName(QStringLiteral("saveForWebSlices"));
    sliceList_->setSelectionMode(QAbstractItemView::ExtendedSelection);
    sliceList_->setMaximumHeight(110);
    label->setBuddy(sliceList_);
    panel->addWidget(label);
    panel->addWidget(sliceList_);
    auto* buttons = new QHBoxLayout;
    link_ = new QPushButton(tr("Link Slices"), sliceControls_);
    link_->setObjectName(QStringLiteral("saveForWebLinkSlices"));
    unlink_ = new QPushButton(tr("Unlink Slice"), sliceControls_);
    unlink_->setObjectName(QStringLiteral("saveForWebUnlinkSlice"));
    unlinkAll_ = new QPushButton(tr("Unlink All Slices"), sliceControls_);
    unlinkAll_->setObjectName(QStringLiteral("saveForWebUnlinkAll"));
    auto* clear = new QPushButton(tr("Clear Selection"), sliceControls_);
    for (QPushButton* button : {link_, unlink_, unlinkAll_, clear}) {
        buttons->addWidget(button);
    }
    panel->addLayout(buttons);
    layout->addWidget(sliceControls_);
    sliceControls_->hide();

    connect(sliceList_, &QListWidget::itemSelectionChanged, this, [this] {
        applySettingsToWidgets(currentSettings(activePane_));
        refresh();
    });
    connect(link_, &QPushButton::clicked, this, [this] { linkSelectedSlices(); });
    connect(unlink_, &QPushButton::clicked, this, [this] { unlinkSlices(false); });
    connect(unlinkAll_, &QPushButton::clicked, this, [this] { unlinkSlices(true); });
    connect(clear, &QPushButton::clicked, sliceList_, &QListWidget::clearSelection);
}

void SaveForWebDialog::setExportSlices(QVector<ExportSlice> slices)
{
    exportSlices_ = std::move(slices);
    linked_.clear();
    nextLinkKey_ = -2;
    for (auto& options : slicePanes_) {
        options.clear();
    }
    {
        const QSignalBlocker block(sliceList_);
        sliceList_->clear();
        for (const ExportSlice& slice : exportSlices_) {
            const QString name = slice.name.isEmpty() ? tr("Slice %1").arg(slice.number)
                                                       : slice.name;
            sliceList_->addItem(name);
        }
    }
    sliceControls_->setVisible(!exportSlices_.isEmpty());
    applySettingsToWidgets(currentSettings(activePane_));
    refresh();
}

QList<int> SaveForWebDialog::selectedRows() const
{
    QList<int> rows;
    for (const QListWidgetItem* item : sliceList_->selectedItems()) {
        rows.append(sliceList_->row(item));
    }
    std::sort(rows.begin(), rows.end());
    return rows;
}

bool SaveForWebDialog::hasSelectedSlices() const
{
    return !selectedRows().isEmpty();
}

QList<int> SaveForWebDialog::selectedKeys() const
{
    QList<int> keys;
    for (int row : selectedRows()) {
        const int key = exportSlices_.at(row).userIndex;
        if (!keys.contains(key)) {
            keys.append(key);
        }
    }
    return keys;
}

int SaveForWebDialog::selectedKey() const
{
    const auto rows = selectedRows();
    return rows.isEmpty() ? noSelection : exportSlices_.at(rows.first()).userIndex;
}

int SaveForWebDialog::settingsKey(int key) const
{
    return linked_.value(key, key);
}

const WebSettings& SaveForWebDialog::effectiveSettings(int pane, int key) const
{
    const auto& options = slicePanes_[pane];
    const auto found = options.constFind(settingsKey(key));
    return found == options.cend() ? panes_[pane] : found.value();
}

const WebSettings& SaveForWebDialog::currentSettings(int pane) const
{
    return effectiveSettings(pane, selectedKey());
}

void SaveForWebDialog::editSelectedSettings(
    int pane, const std::function<void(WebSettings&, const ExportSlice*)>& edit)
{
    const auto rows = selectedRows();
    if (rows.isEmpty()) {
        edit(panes_[pane], nullptr);
        return;
    }
    QSet<int> edited;
    auto& options = slicePanes_[pane];
    for (int row : rows) {
        const auto& slice = exportSlices_.at(row);
        const int key = settingsKey(slice.userIndex);
        if (edited.contains(key)) {
            continue;
        }
        edited.insert(key);
        auto found = options.find(key);
        if (found == options.end()) {
            WebSettings fallback = panes_[pane];
            fallback.packed.clear();
            found = options.insert(key, fallback);
        }
        edit(found.value(), key < 0 ? nullptr : &slice);
    }
}

void SaveForWebDialog::copySettingsToSelection(int pane, const WebSettings& settings)
{
    const auto keys = selectedKeys();
    if (keys.isEmpty()) {
        panes_[pane] = settings;
        return;
    }
    for (int key : keys) {
        slicePanes_[pane].insert(settingsKey(key), settings);
    }
}

void SaveForWebDialog::linkSelectedSlices()
{
    const auto keys = selectedKeys();
    if (keys.size() < 2 || !indexed(currentSettings(activePane_).format)) {
        return;
    }
    QSet<int> oldGroups;
    for (int key : keys) {
        const int group = settingsKey(key);
        if (group < -1) {
            oldGroups.insert(group);
        }
    }
    const int group = nextLinkKey_--;
    for (int pane = 1; pane < 4; ++pane) {
        WebSettings options = currentSettings(pane);
        options.packed.clear();
        slicePanes_[pane].insert(group, options);
    }
    for (auto it = linked_.begin(); it != linked_.end(); ++it) {
        if (oldGroups.contains(it.value())) {
            it.value() = group;
        }
    }
    for (int key : keys) {
        linked_.insert(key, group);
        for (auto& options : slicePanes_) {
            options.remove(key);
        }
    }
    for (int old : oldGroups) {
        for (auto& options : slicePanes_) {
            options.remove(old);
        }
    }
    applySettingsToWidgets(currentSettings(activePane_));
    refresh();
}

void SaveForWebDialog::unlinkSlices(bool all)
{
    const QList<int> keys = all ? linked_.keys() : selectedKeys();
    QSet<int> oldGroups;
    for (int key : keys) {
        if (!linked_.contains(key)) {
            continue;
        }
        oldGroups.insert(linked_.value(key));
        for (int pane = 1; pane < 4; ++pane) {
            WebSettings options = effectiveSettings(pane, key);
            options.packed.clear();
            slicePanes_[pane].insert(key, options);
        }
        linked_.remove(key);
    }
    for (int old : oldGroups) {
        if (!linked_.values().contains(old)) {
            for (auto& options : slicePanes_) {
                options.remove(old);
            }
        }
    }
    applySettingsToWidgets(currentSettings(activePane_));
    refresh();
}

QRect SaveForWebDialog::scaledSlice(const ExportSlice& slice, const QSize& target) const
{
    return scaleBounds(slice, original_.size(), target);
}

QRect SaveForWebDialog::optimizationBounds(const QSize& size) const
{
    const QRect full(QPoint(), size);
    const auto rows = selectedRows();
    if (rows.isEmpty()) {
        return full;
    }
    const ExportSlice& slice = exportSlices_.at(rows.first());
    if (settingsKey(slice.userIndex) < 0) {
        return full;
    }
    const QRect bounds = scaledSlice(slice, size);
    return bounds.isEmpty() ? full : bounds;
}

QImage SaveForWebDialog::optimizationImage() const
{
    const QImage image = sized();
    const QRect bounds = optimizationBounds(image.size());
    return bounds == image.rect() ? image : image.copy(bounds);
}

QVector<SlicePlacement> SaveForWebDialog::buildSliceCells(
    const QVector<ExportSlice>& slices, const QSize& documentSize, const QSize& targetSize,
    const QString& base, const QString& suffix)
{
    QVector<SlicePlacement> cells;
    for (const ExportSlice& slice : slices) {
        const QRect rect = scaleBounds(slice, documentSize, targetSize);
        if (rect.isEmpty()) {
            continue;
        }
        SlicePlacement cell;
        cell.name = QStringLiteral("%1_%2.%3").arg(base)
            .arg(slice.number, 2, 10, QLatin1Char('0')).arg(suffix);
        cell.x = rect.x();
        cell.y = rect.y();
        cell.width = rect.width();
        cell.height = rect.height();
        cell.number = slice.number;
        cell.userIndex = slice.userIndex;
        cell.customName = slice.name;
        cell.url = slice.url;
        cell.target = slice.target;
        cell.message = slice.message;
        cell.alt = slice.alt;
        cell.cellText = slice.cellText;
        cell.noImage = slice.noImage;
        cells.append(cell);
    }
    return cells;
}

bool SaveForWebDialog::exportSlices(const QString& path, int format, bool selectedOnly,
                                    const QString& title) const
{
    const QString base = QFileInfo(path).completeBaseName();
    auto cells = buildSliceCells(exportSlices_, original_.size(), sized().size(),
                                 base, suffix());
    QSet<QString> used{QStringLiteral("spacer.gif")};
    const QString date = QDate::currentDate().toString(Qt::ISODate);
    for (SlicePlacement& cell : cells) {
        const QString extension = webSuffix(effectiveSettings(activePane_, cell.userIndex));
        const QString sliceName = cell.customName.isEmpty()
            ? templateName(outputSettings_.sliceNaming, base, {}, cell.number, extension, date)
            : cell.customName;
        QString name = templateName(outputSettings_.fileNaming, base, sliceName, cell.number,
                                    extension, date);
        const QString dotExtension = QStringLiteral(".") + extension;
        if (name.endsWith(dotExtension, Qt::CaseInsensitive)) {
            name.chop(dotExtension.size());
        }
        cell.name = uniqueName(safeComponent(name, outputSettings_) + dotExtension, used);
    }
    if (selectedOnly) {
        QSet<int> numbers;
        for (int row : selectedRows()) {
            numbers.insert(exportSlices_.at(row).number);
        }
        cells.erase(std::remove_if(cells.begin(), cells.end(), [&](const SlicePlacement& cell) {
            return !numbers.contains(cell.number);
        }), cells.end());
    }
    if (cells.isEmpty()) {
        return false;
    }
    return writeSliceOutput(path, format, cells, title, outputSettings_);
}

bool SaveForWebDialog::writeSlices(const QString& path, int format, int layout,
                                   const QVector<SlicePlacement>& cells,
                                   const QString& title) const
{
    WebOutputSettings output = outputSettings_;
    output.layout = layout;
    return writeSliceOutput(path, format, cells, title, output);
}

bool SaveForWebDialog::writeSliceOutput(const QString& path, int format,
                                       const QVector<SlicePlacement>& cells,
                                       const QString& title, const WebOutputSettings& output) const
{
    const QImage image = sized();
    const QDir destination = QFileInfo(path).absoluteDir();
    const QString folder = output.putImagesInFolder ? safeComponent(output.imageFolder, output)
                                                    : QString();
    const QDir images = folder.isEmpty() ? destination : QDir(destination.filePath(folder));
    if (!folder.isEmpty() && QFileInfo(images.absolutePath()).isSymLink()) {
        return false;
    }
    const bool wantImages = format != SaveOptimizedDialog::HtmlOnly;
    const bool wantHtml = format != SaveOptimizedDialog::ImagesOnly;
    QStringList destinations;
    if (wantHtml && !safeOutputPath(path)) {
        return false;
    }
    if (wantHtml) {
        destinations.append(QFileInfo(path).absoluteFilePath());
    }
    auto allowedImage = [&](const QString& name) {
        return !name.isEmpty() && !name.contains(u'/') && !name.contains(u'\\')
            && QFileInfo(images.filePath(name)).absoluteFilePath() != QFileInfo(path).absoluteFilePath()
            && safeOutputPath(images.filePath(name));
    };
    if (wantImages && (!wantHtml || !output.tileBackground)) {
        for (const SlicePlacement& cell : cells) {
            if (cell.noImage) {
                continue;
            }
            if (!allowedImage(cell.name)) {
                return false;
            }
            destinations.append(images.absoluteFilePath(cell.name));
        }
    }

    QSet<QString> used{QStringLiteral("spacer.gif")};
    for (const SlicePlacement& cell : cells) {
        used.insert(cell.name.toCaseFolded());
    }
    QByteArray backgroundData;
    QString backgroundName;
    QString backgroundPath;
    const QString configured = output.backgroundImage.trimmed();
    if (wantHtml && output.tileBackground) {
        const auto& settings = panes_[activePane_];
        backgroundName = uniqueName(QStringLiteral("background.") + webSuffix(settings), used);
        if (wantImages) {
            backgroundData = encodeWebImage(image, settings);
            if (backgroundData.isEmpty()) {
                return false;
            }
        }
    } else if (wantHtml && !configured.isEmpty()) {
        if (output.copyBackground && wantImages) {
            QFile source(configured);
            if (!source.open(QIODevice::ReadOnly) || source.size() > 128 * 1024 * 1024) {
                return false;
            }
            backgroundData = source.readAll();
            if (backgroundData.isEmpty()) {
                return false;
            }
            backgroundName = uniqueName(safeComponent(QFileInfo(configured).fileName(), output), used);
        } else if (QFileInfo(configured).isAbsolute()) {
            backgroundPath = percentPath(destination.relativeFilePath(configured));
        } else {
            backgroundPath = configured;
        }
    }
    if (!backgroundName.isEmpty()) {
        if (wantImages) {
            if (!allowedImage(backgroundName)) {
                return false;
            }
            destinations.append(images.absoluteFilePath(backgroundName));
        }
        backgroundPath = percentPath(folder.isEmpty() ? backgroundName : folder + u'/' + backgroundName);
    }

    WebSliceMarkup markup{};
    if (wantHtml) {
        ::rust::Vec<WebSliceCell> rustCells;
        for (const SlicePlacement& cell : cells) {
            WebSliceCell item{};
            item.name = rustString(cell.name);
            item.x = cell.x;
            item.y = cell.y;
            item.width = cell.width;
            item.height = cell.height;
            item.url = rustString(cell.url);
            item.target = rustString(cell.target);
            item.message = rustString(cell.message);
            item.alt = rustString(cell.alt);
            item.cell_text = rustString(cell.cellText);
            item.no_image = cell.noImage;
            rustCells.push_back(std::move(item));
        }
        markup = web_slice_html(std::move(rustCells), image.width(), image.height(), title, folder,
                                markupSettings(output, backgroundPath), rawMetadata_);
        if (wantImages && markup.needs_spacer) {
            const QString spacer = QStringLiteral("spacer.gif");
            if (!allowedImage(spacer)) {
                return false;
            }
            destinations.append(images.absoluteFilePath(spacer));
        }
    }

    QStringList existing;
    for (const QString& destinationPath : destinations) {
        if (QFileInfo::exists(destinationPath)) {
            existing.append(destinationPath);
        }
    }
    if (!existing.isEmpty()) {
        QMessageBox confirm(QMessageBox::Question, tr("Replace Existing Export Files"),
                            tr("Replace %n existing output file(s)?", nullptr, existing.size()),
                            QMessageBox::Yes | QMessageBox::Cancel,
                            parentWidget());
        confirm.setTextFormat(Qt::PlainText);
        confirm.setDetailedText(existing.join(u'\n'));
        confirm.setDefaultButton(QMessageBox::Cancel);
        if (confirm.exec() != QMessageBox::Yes) {
            return false;
        }
    }
    const auto write = [&](const QString& target, const QByteArray& data) {
        return writeOutput(target, data, existing.contains(QFileInfo(target).absoluteFilePath()));
    };

    if (wantImages && !QDir().mkpath(images.absolutePath())) {
        return false;
    }
    if (wantImages && (!wantHtml || !output.tileBackground)) {
        QHash<int, QByteArray> shared;
        for (const SlicePlacement& cell : cells) {
            if (cell.noImage) {
                continue;
            }
            const int key = settingsKey(cell.userIndex);
            const auto& settings = effectiveSettings(activePane_, cell.userIndex);
            const bool fallback = !slicePanes_[activePane_].contains(key);
            QByteArray data;
            if (indexed(settings.format) && (key < 0 || fallback)) {
                const int pass = fallback ? noSelection : key;
                auto packed = shared.constFind(pass);
                if (packed == shared.cend()) {
                    shared.insert(pass, quantizeWebImage(image, settings));
                    packed = shared.constFind(pass);
                }
                const QByteArray pixels = cropPacked(packed.value(), image.size(), cell.x, cell.y,
                                                    cell.width, cell.height);
                data = encodeIndexedWebImage(pixels, QSize(cell.width, cell.height), settings);
            } else {
                const QRect bounds(cell.x, cell.y, cell.width, cell.height);
                WebSettings options = settings;
                if (options.packedSource != bounds) {
                    options.packed.clear();
                }
                data = encodeWebImage(image.copy(bounds), options);
            }
            data = embedWebMetadata(data, webSuffix(settings), rawMetadata_, metadataLevel_);
            if (!write(images.filePath(cell.name), data)) {
                return false;
            }
        }
    }
    if (wantImages && !backgroundData.isEmpty() && !write(images.filePath(backgroundName), backgroundData)) {
        return false;
    }
    if (wantImages && markup.needs_spacer && !write(images.filePath(QStringLiteral("spacer.gif")), spacerGif())) {
        return false;
    }
    if (!wantHtml) {
        return true;
    }
    const QByteArray html(markup.html.data(), qsizetype(markup.html.size()));
    return write(path, html);
}

bool saveForWebFromView(QWidget* parent, PictureView* view, const QString& documentName,
                        QString* notice)
{
    if (!view || !view->has_document() || !pictura::compatibility_reason(*view).isEmpty()
        || !confirmCredentialLoss(parent, *view)) {
        return false;
    }
    const int w = view->document_width();
    const int h = view->document_height();
    const ::rust::Vec<std::uint8_t> rgba = web_flattened(*view);
    if (rgba.size() != std::size_t(w) * std::size_t(h) * 4) {
        return false;
    }
    const QImage image = QImage(rgba.data(), w, h, w * 4, QImage::Format_RGBA8888).copy();
    SaveForWebDialog dialog(image, web_metadata(*view), parent);
    QVector<ExportSlice> slices;
    bool hasUser = false;
    for (const auto& cell : web_resolved_slices(*view)) {
        slices.append({cell.x, cell.y, cell.width, cell.height, cell.number, cell.user_index,
                       qtString(cell.name), qtString(cell.url), qtString(cell.target),
                       qtString(cell.message), qtString(cell.alt), qtString(cell.cell_text),
                       cell.no_image});
        hasUser = hasUser || cell.user_index >= 0;
    }
    if (hasUser) {
        dialog.setExportSlices(std::move(slices));
    }
    if (runDialog(dialog, parent) != QDialog::Accepted) {
        return false;
    }
    const auto report = [&](bool saved) {
        if (saved && notice && dialog.historyLogOmitted()) {
            *notice = QObject::tr("History Log: the JPEG was exported without new history entries.");
        }
        return saved;
    };
    const QString base = QFileInfo(documentName).completeBaseName();
    if (!hasUser) {
        const QString suffix = dialog.suffix();
        QString filter;
        const QString path = getSaveFileName(
            parent, QStringLiteral("Save Optimized As"),
            defaultFileDialogDirectory() + u'/' + base + u'.' + suffix,
            {QStringLiteral("Images (*.%1)").arg(suffix)}, &filter);
        return report(!path.isEmpty() && dialog.saveTo(path));
    }
    SaveOptimizedDialog saveDialog(
        defaultFileDialogDirectory() + u'/' + base + QStringLiteral(".html"),
        parent, dialog.hasSelectedSlices(), dialog.outputSettings());
    if (runDialog(saveDialog, parent) != QDialog::Accepted) {
        return false;
    }
    dialog.setOutputSettings(saveDialog.outputSettings());
    return report(dialog.exportSlices(saveDialog.path(), saveDialog.format(),
                                      saveDialog.selectedOnly(), base));
}

} // namespace pictura
