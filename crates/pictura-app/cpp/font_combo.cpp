#include "font_combo.h"

#include <QtCore/QByteArray>
#include <QtCore/QEvent>
#include <QtCore/QHash>
#include <QtCore/QPointer>
#include <QtGui/QFontDatabase>
#include <QtGui/QFontInfo>
#include <QtGui/QFontMetrics>
#include <QtGui/QIcon>
#include <QtGui/QKeyEvent>
#include <QtGui/QPainter>
#include <QtGui/QRawFont>
#include <QtWidgets/QFontComboBox>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QStyledItemDelegate>

namespace pictura {

namespace {

// Type > Font Preview Size: 0 None, 1 Small, 2 Medium, 3 Large, 4 Extra
// Large, 5 Huge. None skips the sample; the rest add pixels over the UI font.
int g_fontPreviewSize = 2;
bool g_showFontNamesInEnglish = false;

QString englishNameFromTable(const QByteArray& table)
{
    if (table.size() < 6) {
        return {};
    }
    const auto u16 = [&table](int at) {
        return (quint8(table.at(at)) << 8) | quint8(table.at(at + 1));
    };
    const int count = u16(2);
    const int stringOffset = u16(4);
    QString best;
    int bestScore = -1;
    for (int i = 0; i < count; ++i) {
        const int record = 6 + i * 12;
        if (record + 12 > table.size()) {
            break;
        }
        const int platform = u16(record);
        const int language = u16(record + 4);
        const int nameId = u16(record + 6);
        if (nameId != 1 && nameId != 16) {
            continue;
        }
        const int length = u16(record + 8);
        const int offset = u16(record + 10);
        if (length <= 0 || stringOffset + offset + length > table.size()) {
            continue;
        }
        int score = -1;
        if (platform == 3 && (language & 0x3ff) == 0x09) {
            score = 4;
        } else if (platform == 0) {
            score = 3;
        } else if (platform == 1 && language == 0) {
            score = 2;
        } else if (platform == 3 && language == 0) {
            score = 1;
        }
        if (score < 0 || (nameId == 16 && score < 4)) {
            continue;
        }
        if (nameId == 16) {
            score += 1;
        }
        if (score <= bestScore) {
            continue;
        }
        QString text;
        if (platform == 3 || platform == 0) {
            text.reserve(length / 2);
            for (int j = 0; j + 1 < length; j += 2) {
                const ushort unit = ushort((quint8(table.at(stringOffset + offset + j)) << 8)
                                           | quint8(table.at(stringOffset + offset + j + 1)));
                text.append(QChar(unit));
            }
        } else {
            text = QString::fromLatin1(table.constData() + stringOffset + offset, length);
        }
        if (!text.isEmpty()) {
            best = text;
            bestScore = score;
        }
    }
    return best;
}

int previewExtra()
{
    switch (fontPreviewSize()) {
    case 0:
    case 1:
        return 0;
    case 3:
        return 4;
    case 4:
        return 6;
    case 5:
        return 10;
    default:
        return 2;
    }
}

bool hasColorGlyphs(const QRawFont& raw)
{
    for (const char* tag : {"COLR", "CBDT", "sbix", "SVG "}) {
        if (!raw.fontTable(tag).isEmpty()) {
            return true;
        }
    }
    return false;
}

// CS6's font menu row: the family name in the UI font, so a thin or dotted face
// reads as clearly as any other, then a short sample in the face itself.
// The sample size follows Type > Font Preview Size.
class FontRowDelegate : public QStyledItemDelegate {
public:
    explicit FontRowDelegate(QObject* parent)
        : QStyledItemDelegate(parent)
        , scalable_(
              QStringLiteral(":/qt-project.org/styles/commonstyle/images/fonttruetype-16.png"))
    {
    }

    void paint(QPainter* painter, const QStyleOptionViewItem& option,
               const QModelIndex& index) const override
    {
        const QString family = index.data(Qt::DisplayRole).toString();
        const QString shown = showFontNamesInEnglish() ? englishFamilyName(family) : family;
        const QFont& ui = option.font;
        painter->save();
        if (option.state & QStyle::State_Selected) {
            painter->fillRect(option.rect, option.palette.highlight());
            painter->setPen(option.palette.highlightedText().color());
        } else {
            painter->setPen(option.palette.text().color());
        }
        QRect rect = option.rect.adjusted(2, 0, -kGap, 0);
        const QSize iconSize = scalable_.actualSize(rect.size());
        scalable_.paint(painter, rect, Qt::AlignLeft | Qt::AlignVCenter);
        rect.setLeft(rect.left() + iconSize.width() + 4);
        painter->setFont(ui);
        const int nameWidth = QFontMetrics(ui).horizontalAdvance(shown);
        painter->drawText(rect, Qt::AlignVCenter | Qt::TextSingleLine, shown);

        const QString sample = fontPreviewSize() == 0 ? QString() : sampleFor(family);
        if (!sample.isEmpty()) {
            const QFont face = sampleFont(family, ui);
            const int sampleWidth = QFontMetrics(face).horizontalAdvance(sample);
            rect.setLeft(rect.left() + nameWidth + kGap);
            if (rect.width() >= sampleWidth) {
                painter->setFont(face);
                painter->setClipRect(option.rect);
                painter->drawText(rect, Qt::AlignRight | Qt::AlignVCenter | Qt::TextSingleLine,
                                  sample);
            }
        }
        painter->restore();
    }

    // Rows are sized from the UI font alone, so opening the list loads no face
    // just to measure it.
    QSize sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const override
    {
        const QFontMetrics metrics(option.font);
        const QString family = index.data(Qt::DisplayRole).toString();
        const QString shown = showFontNamesInEnglish() ? englishFamilyName(family) : family;
        const int base = qMax(1, QFontInfo(option.font).pixelSize());
        const int samplePx = base + previewExtra();
        const int width = 2 + scalable_.actualSize(QSize(16, 16)).width() + 4
            + metrics.horizontalAdvance(shown) + kGap
            + (fontPreviewSize() == 0
                   ? 0
                   : metrics.horizontalAdvance(QStringLiteral("Sample")) * samplePx / base)
            + kGap;
        return QSize(width, qMax(metrics.height() * 3 / 2, samplePx + 4));
    }

private:
    static constexpr int kGap = 12;

    static QFont sampleFont(const QString& family, const QFont& ui)
    {
        QFont face(family);
        face.setPixelSize(QFontInfo(ui).pixelSize() + previewExtra());
        return face;
    }

    // "Sample" for a face with Latin letters, its own script's sample otherwise,
    // and nothing for a color face (previewing one costs ~400 ms per repaint)
    // or a face that lacks the sample's glyphs, which would draw fallback junk.
    QString sampleFor(const QString& family) const
    {
        auto it = samples_.constFind(family);
        if (it == samples_.constEnd()) {
            QString sample;
            const QRawFont raw = QRawFont::fromFont(QFont(family));
            if (raw.isValid() && !hasColorGlyphs(raw)) {
                const QList<QFontDatabase::WritingSystem> systems =
                    QFontDatabase::writingSystems(family);
                sample = systems.isEmpty() || systems.contains(QFontDatabase::Latin)
                    ? QStringLiteral("Sample")
                    : QFontDatabase::writingSystemSample(systems.first());
                for (const QChar c : std::as_const(sample)) {
                    if (!c.isSpace() && !raw.supportsCharacter(c)) {
                        sample.clear();
                        break;
                    }
                }
            }
            it = samples_.insert(family, sample);
        }
        return *it;
    }

    QIcon scalable_;
    mutable QHash<QString, QString> samples_;
};

// Caret movement and editing stay a precise edit; a modifier key does not.
bool disarmsFreshSearch(int key)
{
    switch (key) {
    case Qt::Key_Backspace:
    case Qt::Key_Delete:
    case Qt::Key_Left:
    case Qt::Key_Right:
    case Qt::Key_Up:
    case Qt::Key_Down:
    case Qt::Key_Home:
    case Qt::Key_End:
    case Qt::Key_PageUp:
    case Qt::Key_PageDown:
        return true;
    default:
        return false;
    }
}

// Typing a family name starts a new search. Without this the field appends to
// the family it shows, and the completer's whole-text prefix never matches.
class FreshFamilySearch : public QObject {
public:
    explicit FreshFamilySearch(QFontComboBox* combo)
        : QObject(combo)
        , combo_(combo)
        , line_(combo->lineEdit())
    {
        combo_->installEventFilter(this);
        if (line_) {
            line_->installEventFilter(this);
            connect(line_, &QLineEdit::textEdited, this, [this]() { fresh_ = false; });
            connect(line_, &QLineEdit::editingFinished, this, [this]() { fresh_ = true; });
        }
        // A popup pick or an unblocked index change starts a new search; the
        // guarded option/session syncs keep the current search.
        connect(combo_, qOverload<int>(&QComboBox::currentIndexChanged), this,
                [this](int) { fresh_ = true; });
        connect(combo_, qOverload<int>(&QComboBox::activated), this,
                [this](int) { fresh_ = true; });
    }

    bool eventFilter(QObject*, QEvent* event) override
    {
        if (event->type() == QEvent::FocusIn) {
            fresh_ = true;
        } else if (event->type() == QEvent::KeyPress && line_) {
            auto* key = static_cast<QKeyEvent*>(event);
            const bool printable = !key->text().isEmpty() && key->text().at(0).isPrint()
                && !(key->modifiers() & (Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier));
            if (printable && fresh_) {
                line_->selectAll();
                fresh_ = false;
            } else if (!printable && disarmsFreshSearch(key->key())) {
                fresh_ = false;
            }
        } else if (event->type() == QEvent::InputMethod && line_ && fresh_) {
            line_->selectAll();
            fresh_ = false;
        }
        return false;
    }

private:
    QFontComboBox* combo_;
    QPointer<QLineEdit> line_;
    bool fresh_ = true;
};

} // namespace

bool isColorFont(const QString& family)
{
    const QRawFont raw = QRawFont::fromFont(QFont(family));
    return raw.isValid() && hasColorGlyphs(raw);
}

void useFastFontPreviews(QFontComboBox* combo)
{
    combo->setItemDelegate(new FontRowDelegate(combo));
    new FreshFamilySearch(combo);
}

int fontPreviewSize()
{
    return g_fontPreviewSize;
}

void setFontPreviewSize(int size)
{
    g_fontPreviewSize = qBound(0, size, 5);
}

void setShowFontNamesInEnglish(bool on)
{
    g_showFontNamesInEnglish = on;
}

bool showFontNamesInEnglish()
{
    return g_showFontNamesInEnglish;
}

QString englishFamilyName(const QString& family)
{
    static QHash<QString, QString> cache;
    const auto cached = cache.constFind(family);
    if (cached != cache.constEnd()) {
        return *cached;
    }
    QString english = family;
    if (QFontDatabase::hasFamily(family)) {
        const QRawFont raw = QRawFont::fromFont(QFont(family));
        if (raw.isValid()) {
            const QString fromTable = englishNameFromTable(raw.fontTable("name"));
            if (!fromTable.isEmpty()) {
                english = fromTable;
            } else if (!raw.familyName().isEmpty()) {
                english = raw.familyName();
            }
        }
    }
    cache.insert(family, english);
    return english;
}

} // namespace pictura
