// Type > Browse Google Fonts…: the family list, its filters and previews, and
// the install row. Downloads, the cache, and the font database belong to
// GoogleFontsStore.

#include "google_fonts_dialog.h"

#include "google_fonts_store.h"

#include <QtCore/QPointer>
#include <QtCore/QSignalBlocker>
#include <QtCore/QTimer>
#include <QtGui/QGlyphRun>
#include <QtGui/QPainter>
#include <QtWidgets/QApplication>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QDialogButtonBox>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QLabel>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QListView>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QScrollBar>
#include <QtWidgets/QStyledItemDelegate>
#include <QtWidgets/QVBoxLayout>

#include <algorithm>

namespace pictura {

namespace {

constexpr qreal kPreviewPx = 20.0;

QString categoryLabel(const QString& code)
{
    if (code == QStringLiteral("SERIF")) {
        return GoogleFontsDialog::tr("Serif");
    }
    if (code == QStringLiteral("SANS_SERIF")) {
        return GoogleFontsDialog::tr("Sans Serif");
    }
    if (code == QStringLiteral("DISPLAY")) {
        return GoogleFontsDialog::tr("Display");
    }
    if (code == QStringLiteral("HANDWRITING")) {
        return GoogleFontsDialog::tr("Handwriting");
    }
    if (code == QStringLiteral("MONOSPACE")) {
        return GoogleFontsDialog::tr("Monospace");
    }
    return code;
}

// "latin-ext" -> "Latin Extended".
QString subsetLabel(const QString& subset)
{
    QStringList words;
    for (const QString& part : subset.split(QLatin1Char('-'), Qt::SkipEmptyParts)) {
        const QString word = part == QStringLiteral("ext") ? QStringLiteral("extended") : part;
        words.append(word.left(1).toUpper() + word.mid(1));
    }
    return words.join(QLatin1Char(' '));
}

QString licenseLabel(const QString& license)
{
    if (license == QStringLiteral("OFL")) {
        return GoogleFontsDialog::tr("SIL Open Font License 1.1");
    }
    if (license == QStringLiteral("APACHE2")) {
        return GoogleFontsDialog::tr("Apache License 2.0");
    }
    if (license == QStringLiteral("UFL")) {
        return GoogleFontsDialog::tr("Ubuntu Font Licence 1.0");
    }
    return license;
}

bool covers(const QRawFont& font, const QString& text)
{
    for (const QChar c : text) {
        if (!c.isSpace() && !font.supportsCharacter(c)) {
            return false;
        }
    }
    return true;
}

// Each row draws the family name in its own face once the store has fetched
// it, from a QRawFont, so a preview never enters the font database.
class PreviewDelegate : public QStyledItemDelegate {
public:
    explicit PreviewDelegate(GoogleFontsModel* model, QObject* parent)
        : QStyledItemDelegate(parent), model_(model)
    {
    }

    void paint(QPainter* painter, const QStyleOptionViewItem& option,
               const QModelIndex& index) const override
    {
        QStyleOptionViewItem opt(option);
        initStyleOption(&opt, index);
        const QString name = opt.text;
        opt.text.clear();
        QStyle* style = opt.widget ? opt.widget->style() : QApplication::style();
        style->drawControl(QStyle::CE_ItemViewItem, &opt, painter, opt.widget);

        painter->save();
        const bool selected = opt.state & QStyle::State_Selected;
        painter->setPen(opt.palette.color(selected ? QPalette::HighlightedText : QPalette::Text));
        const QRect rect = opt.rect.adjusted(8, 0, -8, 0);
        const QString category = index.data(GoogleFontsModel::CategoryRole).toString();
        const int categoryWidth = opt.fontMetrics.horizontalAdvance(category) + 12;
        painter->drawText(rect, Qt::AlignVCenter | Qt::AlignRight, category);
        const QRect text = rect.adjusted(0, 0, -categoryWidth, 0);
        painter->setClipRect(text);
        const GoogleFontFamily* family = model_->family(index.row());
        const QRawFont face = family ? model_->preview(family->dir) : QRawFont();
        if (face.isValid() && covers(face, name)) {
            const QList<quint32> glyphs = face.glyphIndexesForString(name);
            const QList<QPointF> advances = face.advancesForGlyphIndexes(glyphs);
            QList<QPointF> positions;
            positions.reserve(glyphs.size());
            qreal x = 0.0;
            for (const QPointF& advance : advances) {
                positions.append(QPointF(x, 0.0));
                x += advance.x();
            }
            QGlyphRun run;
            run.setRawFont(face);
            run.setGlyphIndexes(glyphs);
            run.setPositions(positions);
            const qreal baseline = text.center().y() + (face.ascent() - face.descent()) / 2.0;
            painter->drawGlyphRun(QPointF(text.left(), baseline), run);
        } else {
            painter->drawText(text, Qt::AlignVCenter | Qt::AlignLeft, name);
        }
        painter->restore();
    }

    QSize sizeHint(const QStyleOptionViewItem& option, const QModelIndex&) const override
    {
        return {200, qMax(36, option.fontMetrics.height() + 16)};
    }

private:
    GoogleFontsModel* model_;
};

} // namespace

GoogleFontsModel::GoogleFontsModel(const GoogleFontsCatalogue& catalogue, QObject* parent)
    : QAbstractListModel(parent), catalogue_(catalogue), rows_(catalogue.filter({}))
{
}

int GoogleFontsModel::rowCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : int(rows_.size());
}

QVariant GoogleFontsModel::data(const QModelIndex& index, int role) const
{
    const GoogleFontFamily* entry = family(index.row());
    if (!entry || !index.isValid()) {
        return {};
    }
    switch (role) {
    case Qt::DisplayRole:
    case Qt::AccessibleTextRole:
        return entry->name;
    case PreviewFontRole:
        return previews_.contains(entry->dir);
    case CategoryRole:
        return entry->categories.isEmpty() ? QString() : categoryLabel(entry->categories.first());
    default:
        return {};
    }
}

void GoogleFontsModel::setFilter(const GoogleFontsFilter& filter)
{
    beginResetModel();
    rows_ = catalogue_.filter(filter);
    endResetModel();
}

const GoogleFontFamily* GoogleFontsModel::family(int row) const
{
    if (row < 0 || row >= rows_.size()) {
        return nullptr;
    }
    return &catalogue_.families().at(rows_.at(row));
}

int GoogleFontsModel::rowOf(const QString& name) const
{
    for (int row = 0; row < rows_.size(); ++row) {
        if (catalogue_.families().at(rows_.at(row)).name == name) {
            return row;
        }
    }
    return -1;
}

void GoogleFontsModel::setPreview(const QString& dir, const QRawFont& font)
{
    previewOrder_.removeOne(dir);
    previewOrder_.append(dir);
    previews_.insert(dir, font);
    while (previewOrder_.size() > kMaxFaces) {
        previews_.remove(previewOrder_.takeFirst());
    }
    for (int row = 0; row < rows_.size(); ++row) {
        if (catalogue_.families().at(rows_.at(row)).dir == dir) {
            emit dataChanged(index(row), index(row));
        }
    }
}

GoogleFontsDialog::GoogleFontsDialog(GoogleFontsStore& store, QWidget* parent)
    : QDialog(parent), store_(store)
{
    setObjectName(QStringLiteral("googleFontsDialog"));
    setWindowTitle(tr("Google Fonts"));
    const GoogleFontsCatalogue& catalogue = store_.catalogue();
    model_ = new GoogleFontsModel(catalogue, this);

    auto* outer = new QVBoxLayout(this);
    outer->setContentsMargins(12, 12, 12, 12);
    auto* filters = new QHBoxLayout;
    search_ = new QLineEdit(this);
    search_->setObjectName(QStringLiteral("googleFontsSearch"));
    search_->setPlaceholderText(tr("Search families or designers"));
    search_->setClearButtonEnabled(true);
    filters->addWidget(search_, 1);
    category_ = new QComboBox(this);
    category_->setObjectName(QStringLiteral("googleFontsCategory"));
    category_->addItem(tr("All Categories"), QString());
    for (const char* code : {"SERIF", "SANS_SERIF", "DISPLAY", "HANDWRITING", "MONOSPACE"}) {
        category_->addItem(categoryLabel(QString::fromLatin1(code)), QString::fromLatin1(code));
    }
    filters->addWidget(category_);
    language_ = new QComboBox(this);
    language_->setObjectName(QStringLiteral("googleFontsLanguage"));
    language_->addItem(tr("All Languages"), QString());
    for (const QString& subset : catalogue.subsets()) {
        language_->addItem(subsetLabel(subset), subset);
    }
    filters->addWidget(language_);
    style_ = new QComboBox(this);
    style_->setObjectName(QStringLiteral("googleFontsStyle"));
    style_->addItem(tr("Any Style"), int(GoogleFontsFilter::Style::Any));
    style_->addItem(tr("Has Italic"), int(GoogleFontsFilter::Style::Italic));
    style_->addItem(tr("Variable"), int(GoogleFontsFilter::Style::Variable));
    style_->addItem(tr("Static"), int(GoogleFontsFilter::Style::Static));
    filters->addWidget(style_);
    outer->addLayout(filters);

    list_ = new QListView(this);
    list_->setObjectName(QStringLiteral("googleFontsList"));
    list_->setModel(model_);
    list_->setItemDelegate(new PreviewDelegate(model_, list_));
    list_->setUniformItemSizes(true);
    list_->setSelectionMode(QAbstractItemView::SingleSelection);
    outer->addWidget(list_, 1);

    auto* installRow = new QHBoxLayout;
    installRow->addWidget(new QLabel(tr("Style:"), this));
    variant_ = new QComboBox(this);
    variant_->setObjectName(QStringLiteral("googleFontsVariant"));
    variant_->setMinimumContentsLength(14);
    installRow->addWidget(variant_);
    license_ = new QLabel(this);
    license_->setObjectName(QStringLiteral("googleFontsLicense"));
    installRow->addWidget(license_, 1);
    install_ = new QPushButton(tr("Install"), this);
    install_->setObjectName(QStringLiteral("googleFontsInstall"));
    install_->setEnabled(false);
    installRow->addWidget(install_);
    outer->addLayout(installRow);

    status_ = new QLabel(this);
    status_->setObjectName(QStringLiteral("googleFontsStatus"));
    status_->setWordWrap(true);
    outer->addWidget(status_);
    auto* source = new QLabel(
        tr("Families from github.com/google/fonts at %1, each installed with its licence.")
            .arg(catalogue.commit().left(7)),
        this);
    source->setObjectName(QStringLiteral("googleFontsSource"));
    outer->addWidget(source);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close, this);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    outer->addWidget(buttons);

    previewTimer_ = new QTimer(this);
    previewTimer_->setSingleShot(true);
    previewTimer_->setInterval(30);
    connect(previewTimer_, &QTimer::timeout, this, &GoogleFontsDialog::requestVisiblePreviews);
    connect(list_->verticalScrollBar(), &QScrollBar::valueChanged, previewTimer_,
            qOverload<>(&QTimer::start));
    connect(search_, &QLineEdit::textChanged, this, &GoogleFontsDialog::applyFilter);
    for (QComboBox* combo : {category_, language_, style_}) {
        connect(combo, &QComboBox::currentIndexChanged, this, &GoogleFontsDialog::applyFilter);
    }
    connect(list_->selectionModel(), &QItemSelectionModel::currentChanged, this,
            &GoogleFontsDialog::currentFamilyChanged);
    connect(model_, &QAbstractItemModel::modelReset, this,
            &GoogleFontsDialog::currentFamilyChanged);
    connect(install_, &QPushButton::clicked, this, &GoogleFontsDialog::install);
    connect(&store_, &GoogleFontsStore::installFinished, this,
            [this](const QString& family, const QString& variant, const QString& error) {
                install_->setEnabled(model_->family(list_->currentIndex().row()) != nullptr);
                status_->setText(error.isEmpty()
                                     ? tr("%1 %2 is installed. Choose it from the font menus.")
                                           .arg(family, variant)
                                     : tr("Could not install %1 %2: %3").arg(family, variant, error));
                emit installFinished(error);
            });
    resize(760, 560);
    applyFilter();
}

GoogleFontsDialog::~GoogleFontsDialog()
{
    store_.cancelQueuedPreviews();
}

void GoogleFontsDialog::setSearch(const QString& text)
{
    for (QComboBox* combo : {category_, language_, style_}) {
        const QSignalBlocker block(combo);
        combo->setCurrentIndex(0);
    }
    if (search_->text() == text) {
        applyFilter();
    } else {
        search_->setText(text);
    }
}

void GoogleFontsDialog::applyFilter()
{
    GoogleFontsFilter filter;
    filter.search = search_->text();
    filter.category = category_->currentData().toString();
    filter.subset = language_->currentData().toString();
    filter.style = GoogleFontsFilter::Style(style_->currentData().toInt());
    model_->setFilter(filter);
    if (model_->rowCount() > 0) {
        list_->setCurrentIndex(model_->index(0));
    }
    previewTimer_->start();
}

void GoogleFontsDialog::showEvent(QShowEvent* event)
{
    QDialog::showEvent(event);
    previewTimer_->start();
}

void GoogleFontsDialog::resizeEvent(QResizeEvent* event)
{
    QDialog::resizeEvent(event);
    previewTimer_->start();
}

void GoogleFontsDialog::requestVisiblePreviews()
{
    if (!isVisible() || model_->rowCount() == 0) {
        return;
    }
    // Only the rows on screen wait for a preview; rows scrolled past give up
    // their queue places.
    store_.cancelQueuedPreviews();
    const QRect viewport = list_->viewport()->rect();
    const QModelIndex top = list_->indexAt(viewport.topLeft() + QPoint(1, 1));
    const QModelIndex bottom = list_->indexAt(QPoint(1, viewport.bottom() - 1));
    const int first = top.isValid() ? top.row() : 0;
    const int last = bottom.isValid() ? bottom.row() : model_->rowCount() - 1;
    QPointer<GoogleFontsDialog> self(this);
    for (int row = first; row <= last; ++row) {
        const GoogleFontFamily* family = model_->family(row);
        if (!family || model_->preview(family->dir).isValid()) {
            continue;
        }
        const QString dir = family->dir;
        const QString file = family->previewFile();
        store_.fetch(dir, file, [self, dir, file](const QString& error) {
            if (self && error.isEmpty()) {
                self->loadPreview(dir, file);
            }
        });
    }
}

void GoogleFontsDialog::loadPreview(const QString& dir, const QString& file)
{
    const QRawFont face(store_.cachedPath(dir, file), kPreviewPx);
    if (face.isValid()) {
        model_->setPreview(dir, face);
    }
}

void GoogleFontsDialog::currentFamilyChanged()
{
    const GoogleFontFamily* family = model_->family(list_->currentIndex().row());
    variant_->clear();
    install_->setEnabled(family != nullptr);
    if (!family) {
        license_->clear();
        return;
    }
    int regular = 0;
    for (const GoogleFontVariant& variant : family->variants()) {
        if (variant.name == QStringLiteral("Regular")) {
            regular = variant_->count();
        }
        variant_->addItem(variant.name, variant.file);
    }
    variant_->setCurrentIndex(regular);
    const QString license = licenseLabel(family->license);
    license_->setText(family->designer.isEmpty() ? license
                                                 : tr("%1 · %2").arg(family->designer, license));
}

void GoogleFontsDialog::install()
{
    const GoogleFontFamily* family = model_->family(list_->currentIndex().row());
    if (!family || variant_->currentIndex() < 0) {
        return;
    }
    const QList<GoogleFontVariant> variants = family->variants();
    const auto chosen = std::find_if(variants.cbegin(), variants.cend(), [this](const auto& v) {
        return v.name == variant_->currentText();
    });
    if (chosen == variants.cend()) {
        return;
    }
    install_->setEnabled(false);
    status_->setText(tr("Installing %1 %2…").arg(family->name, chosen->name));
    store_.install(*family, *chosen);
}

QStringList GoogleFontsDialog::listedFamilies() const
{
    QStringList out;
    for (int row = 0; row < model_->rowCount(); ++row) {
        out.append(model_->family(row)->name);
    }
    return out;
}

QString GoogleFontsDialog::currentFamily() const
{
    const GoogleFontFamily* family = model_->family(list_->currentIndex().row());
    return family ? family->name : QString();
}

QRawFont GoogleFontsDialog::previewFace(const QString& family) const
{
    const GoogleFontFamily* entry = model_->family(model_->rowOf(family));
    return entry ? model_->preview(entry->dir) : QRawFont();
}

bool GoogleFontsDialog::selectFamily(const QString& family)
{
    const int row = model_->rowOf(family);
    if (row < 0) {
        return false;
    }
    list_->setCurrentIndex(model_->index(row));
    return true;
}

bool GoogleFontsDialog::selectVariant(const QString& variant)
{
    const int index = variant_->findText(variant);
    if (index < 0) {
        return false;
    }
    variant_->setCurrentIndex(index);
    return true;
}

GoogleFontsDialog* showGoogleFontsDialog(QWidget* parent, const QString& search)
{
    auto* dialog = parent ? parent->findChild<GoogleFontsDialog*>(QString(),
                                                                   Qt::FindDirectChildrenOnly)
                          : nullptr;
    if (!dialog) {
        dialog = new GoogleFontsDialog(GoogleFontsStore::instance(), parent);
        dialog->setAttribute(Qt::WA_DeleteOnClose);
    }
    if (!search.isEmpty()) {
        dialog->setSearch(search);
        // The search also matches designers and longer names, so the row a
        // caller named is chosen rather than the first match.
        dialog->selectFamily(search);
    }
    dialog->show();
    dialog->raise();
    dialog->activateWindow();
    return dialog;
}

} // namespace pictura

#include "moc_google_fonts_dialog.cpp"
