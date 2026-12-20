#include "start_screen.h"

#include "command_ids.h"
#include "commands.h"
#include "document_registry.h"
#include "fonts.h"
#include "import_save_coordinator.h"

#include <QtCore/QCoreApplication>
#include <QtCore/QEvent>
#include <QtCore/QFile>
#include <QtCore/QFileInfo>
#include <QtCore/QHash>
#include <QtCore/QPointer>
#include <QtCore/QPromise>
#include <QtGui/QFontMetricsF>
#include <QtGui/QGlyphRun>
#include <QtGui/QMouseEvent>
#include <QtGui/QPainter>
#include <QtGui/QPainterPath>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QStackedWidget>

#include <algorithm>
#include <memory>
#include <thread>
#include <utility>

namespace pictura {

namespace {

// The card is laid out in the units of the owner's 1112 × 665 mockup and scaled
// to fit the document area.
constexpr qreal kCardWidth = 1112.0;
constexpr qreal kCardHeight = 665.0;
constexpr qreal kMaxCardWidth = 1280.0;
constexpr qreal kAreaMargin = 0.05;

constexpr QColor kCardFill(0xf7, 0xf7, 0xf7);
constexpr QColor kArcFill(0xe1, 0xe1, 0xe1);
constexpr QColor kStudioColor(0xc8, 0x86, 0x6c);
constexpr QColor kTitleColor(0x1e, 0x24, 0x33);
constexpr QColor kHeadingColor(0x8a, 0x8a, 0x8a);

// The right-hand arc: a circle cut by the card's edges.
constexpr QPointF kArcCentre(1132.0, 332.0);
constexpr qreal kArcRadius = 577.0;
const QRectF kLogo(626.0, 56.0, 422.0, 422.0);
constexpr qreal kWordmarkCentreX = 837.0;
constexpr qreal kStudioWidth = 226.0;
constexpr qreal kStudioBaseline = 531.0;
constexpr qreal kTitleWidth = 365.0;
constexpr qreal kTitleBaseline = 603.0;

constexpr qreal kColumnX = 28.0;
constexpr qreal kColumnWidth = 480.0;
constexpr qreal kButtonWidth = 134.0;
constexpr qreal kButtonHeight = 33.0;
constexpr qreal kNewY = 46.0;
constexpr qreal kOpenY = 97.0;
constexpr qreal kButtonText = 19.0;
constexpr qreal kHeadingX = 30.0;
constexpr qreal kHeadingBaseline = 193.0;
constexpr qreal kHeadingText = 30.0;
constexpr qreal kRecentY = 212.0;
constexpr qreal kRecentRow = 28.0;
constexpr qreal kRecentText = 15.0;

QRawFont bundledFace(const char* resource, qreal pixelSize)
{
    static QHash<const char*, QByteArray> data;
    auto it = data.find(resource);
    if (it == data.end()) {
        QFile file(QString::fromLatin1(resource));
        it = data.insert(resource, file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray());
    }
    return QRawFont(*it, pixelSize, QFont::PreferNoHinting);
}

// One line of `text` in `face`, kerned, with its pen starting at the origin.
QGlyphRun glyphRun(const QRawFont& face, const QString& text, qreal* advance)
{
    const QList<quint32> glyphs = face.glyphIndexesForString(text);
    const QList<QPointF> advances = face.advancesForGlyphIndexes(glyphs, QRawFont::KernedAdvances);
    QList<QPointF> positions;
    QPointF pen;
    for (const QPointF& step : advances) {
        positions.append(pen);
        pen += step;
    }
    *advance = pen.x();
    QGlyphRun run;
    run.setRawFont(face);
    run.setGlyphIndexes(glyphs);
    run.setPositions(positions);
    return run;
}

// Draws `text` at the size where it spans `width`, centred on `centreX`.
void drawFitted(QPainter& painter, QRawFont face, const QString& text, qreal width,
                qreal centreX, qreal baseline)
{
    if (!face.isValid()) {
        return;
    }
    constexpr qreal kProbe = 100.0;
    qreal advance = 0.0;
    face.setPixelSize(kProbe);
    glyphRun(face, text, &advance);
    if (advance <= 0.0) {
        return;
    }
    face.setPixelSize(kProbe * width / advance);
    const QGlyphRun run = glyphRun(face, text, &advance);
    // Filled outlines rather than drawGlyphRun: above Qt's glyph-cache size the
    // raster engine's outline fallback draws nothing for a raw font, which
    // dropped the title on a large card (#1816).
    const QList<quint32> glyphs = run.glyphIndexes();
    const QList<QPointF> positions = run.positions();
    QPainterPath outline;
    // Glyph contours may overlap (Cinzel's A), which odd-even filling would hollow.
    outline.setFillRule(Qt::WindingFill);
    for (qsizetype i = 0; i < glyphs.size(); ++i) {
        outline.addPath(face.pathForGlyph(glyphs[i]).translated(positions[i]));
    }
    painter.fillPath(outline.translated(centreX - advance / 2.0, baseline), painter.pen().color());
}

} // namespace

QRawFont StartScreen::studioFace(qreal pixelSize)
{
    return bundledFace(":/fonts/Cantarell-Light.otf", pixelSize);
}

QRawFont StartScreen::titleFace(qreal pixelSize)
{
    return bundledFace(":/fonts/Cinzel-Black.ttf", pixelSize);
}

bool StartScreen::ownsFocus(const QWidget* widget)
{
    for (const QWidget* w = widget; w; w = w->parentWidget()) {
        if (qobject_cast<const StartScreen*>(w)) {
            return true;
        }
    }
    return false;
}

StartScreen::StartScreen(QWidget* area)
    : QWidget(area)
    , logo_(QStringLiteral(":/icons/app.png"))
    , existing_(new QFutureWatcher<QStringList>(this))
{
    setObjectName(QStringLiteral("startScreen"));

    newButton_ = new QPushButton(this);
    newButton_->setObjectName(QStringLiteral("startNew"));
    openButton_ = new QPushButton(this);
    openButton_->setObjectName(QStringLiteral("startOpen"));
    connect(newButton_, &QPushButton::clicked, this, &StartScreen::newRequested);
    connect(openButton_, &QPushButton::clicked, this, &StartScreen::openRequested);

    for (int row = 0; row < kRecentShown; ++row) {
        auto* entry = new QPushButton(this);
        entry->setObjectName(QStringLiteral("startRecent%1").arg(row));
        entry->setProperty("startRecent", true);
        entry->setProperty("picturaUserLabel", true);
        entry->hide();
        connect(entry, &QPushButton::clicked, this, [this, row]() {
            if (row < shown_.size()) {
                // A copy: the open below may reset the list.
                const QString path = shown_.at(row);
                emit recentRequested(path);
            }
        });
        recentRows_.append(entry);
    }
    for (QPushButton* button : findChildren<QPushButton*>()) {
        button->setCursor(Qt::PointingHandCursor);
        button->setFocusPolicy(Qt::StrongFocus);
        button->setAutoDefault(false);
    }

    connect(existing_, &QFutureWatcher<QStringList>::finished, this, [this]() {
        if (existing_->future().resultCount() > 0) {
            shown_ = existing_->result();
            updateRecentRows();
        }
    });

    retranslate();
    area->installEventFilter(this);
    setGeometry(area->rect());
}

void StartScreen::setRecentFiles(const QStringList& files)
{
    auto promise = std::make_shared<QPromise<QStringList>>();
    promise->start();
    existing_->setFuture(promise->future());
    // Detached, so neither the window nor application exit waits on a stat that
    // hangs; the promise outlives whichever side finishes last.
    std::thread([promise, files]() {
        QStringList found;
        for (const QString& path : files) {
            if (found.size() == kRecentShown) {
                break;
            }
            if (!path.isEmpty() && QFileInfo::exists(path)) {
                found.append(path);
            }
        }
        promise->addResult(found);
        promise->finish();
    }).detach();
}

QRectF StartScreen::cardRect() const
{
    const QRectF area = QRectF(rect()).adjusted(width() * kAreaMargin, height() * kAreaMargin,
                                                -width() * kAreaMargin, -height() * kAreaMargin);
    const qreal cardWidth = std::max(
        0.0, std::min({area.width(), area.height() * kCardWidth / kCardHeight, kMaxCardWidth}));
    const qreal cardHeight = cardWidth * kCardHeight / kCardWidth;
    return QRectF(area.center().x() - cardWidth / 2.0, area.center().y() - cardHeight / 2.0,
                  cardWidth, cardHeight);
}

bool StartScreen::eventFilter(QObject* watched, QEvent* event)
{
    if (watched == parentWidget() && event->type() == QEvent::Resize) {
        setGeometry(parentWidget()->rect());
    }
    return QWidget::eventFilter(watched, event);
}

QList<QWidget*> StartScreen::focusChain() const
{
    QList<QWidget*> chain{newButton_, openButton_};
    for (QPushButton* entry : recentRows_) {
        if (entry->isVisible()) {
            chain.append(entry);
        }
    }
    return chain;
}

bool StartScreen::focusNextPrevChild(bool next)
{
    // Tab and Shift+Tab cycle inside the card instead of leaving for the panels.
    const QList<QWidget*> chain = focusChain();
    const qsizetype at = chain.indexOf(focusWidget());
    const qsizetype count = chain.size();
    const qsizetype to = at < 0 ? (next ? 0 : count - 1) : (at + (next ? 1 : count - 1)) % count;
    chain.at(to)->setFocus(next ? Qt::TabFocusReason : Qt::BacktabFocusReason);
    return true;
}

void StartScreen::paintEvent(QPaintEvent*)
{
    const QRectF card = cardRect();
    if (card.isEmpty()) {
        return;
    }
    const qreal s = card.width() / kCardWidth;
    QPainter painter(this);
    painter.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform
                           | QPainter::TextAntialiasing);
    painter.translate(card.topLeft());

    QPainterPath shape;
    shape.addRoundedRect(QRectF(0.0, 0.0, card.width(), card.height()), 8.0 * s, 8.0 * s);
    painter.fillPath(shape, kCardFill);
    painter.setClipPath(shape);
    painter.setPen(Qt::NoPen);
    painter.setBrush(kArcFill);
    painter.drawEllipse(kArcCentre * s, kArcRadius * s, kArcRadius * s);
    painter.setClipping(false);

    if (!logo_.isNull()) {
        const QRectF target(kLogo.topLeft() * s, kLogo.size() * s);
        painter.drawPixmap(target, logo_, QRectF(logo_.rect()));
    }

    painter.setPen(kStudioColor);
    drawFitted(painter, studioFace(kHeadingText), QStringLiteral("Kooka Studio"),
               kStudioWidth * s, kWordmarkCentreX * s, kStudioBaseline * s);
    painter.setPen(kTitleColor);
    drawFitted(painter, titleFace(kHeadingText), QStringLiteral("Pictura"), kTitleWidth * s,
               kWordmarkCentreX * s, kTitleBaseline * s);

    if (const QRawFont heading = studioFace(kHeadingText * s); heading.isValid()) {
        qreal advance = 0.0;
        const QGlyphRun run = glyphRun(heading, recentTitle_, &advance);
        painter.setPen(kHeadingColor);
        painter.drawGlyphRun(QPointF(kHeadingX * s, kHeadingBaseline * s), run);
    }
}

void StartScreen::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    relayout();
}

void StartScreen::mouseDoubleClickEvent(QMouseEvent* event)
{
    // The empty workspace's double-click Open gesture keeps working under the
    // card.
    if (event->button() == Qt::LeftButton) {
        emit openRequested();
        event->accept();
        return;
    }
    QWidget::mouseDoubleClickEvent(event);
}

void StartScreen::changeEvent(QEvent* event)
{
    if (event->type() == QEvent::LanguageChange) {
        retranslate();
    }
    QWidget::changeEvent(event);
}

void StartScreen::retranslate()
{
    newButton_->setText(QCoreApplication::translate("PicturaUi", "New..."));
    openButton_->setText(QCoreApplication::translate("PicturaUi", "Open..."));
    recentTitle_ = QCoreApplication::translate("PicturaUi", "Recent Files");
    setAccessibleName(recentTitle_);
    relayout();
}

void StartScreen::relayout()
{
    const QRectF card = cardRect();
    const qreal s = card.width() / kCardWidth;
    const auto px = [s](qreal units) { return std::max(1, qRound(units * s)); };
    const QString ui = QString::fromLatin1(kBundledUiFamily);

    // A style sheet of its own, so the application chrome rules for buttons do
    // not restyle the card.
    const QString sheet =
        QStringLiteral(
            "QPushButton#startNew, QPushButton#startOpen {"
            " background: #000000; color: #ffffff; border: none; border-radius: %1px;"
            " font-family: \"%2\"; font-size: %3px; padding: 0px; }"
            "QPushButton#startNew:hover, QPushButton#startOpen:hover { background: #333333; }"
            "QPushButton#startNew:focus, QPushButton#startOpen:focus {"
            " border: 2px solid #c8866c; }"
            "QPushButton[startRecent=\"true\"] {"
            " background: transparent; color: #2b2b2b; border: none; text-align: left;"
            " font-family: \"%2\"; font-size: %4px; padding: 0px; }"
            "QPushButton[startRecent=\"true\"]:hover, QPushButton[startRecent=\"true\"]:focus {"
            " color: #b5694f; text-decoration: underline; }")
            .arg(px(7.0))
            .arg(ui)
            .arg(px(kButtonText))
            .arg(px(kRecentText));
    if (styleSheet() != sheet) {
        setStyleSheet(sheet);
    }

    const QPointF origin = card.topLeft();
    const auto place = [&](QWidget* widget, qreal x, qreal y, qreal w, qreal h) {
        widget->setGeometry(QRectF(origin + QPointF(x * s, y * s), QSizeF(w * s, h * s)).toRect());
    };
    QFont buttonFont(ui);
    buttonFont.setPixelSize(px(kButtonText));
    const QFontMetricsF buttonMetrics(buttonFont);
    for (const auto& [button, y] : {std::pair{newButton_, kNewY}, std::pair{openButton_, kOpenY}}) {
        const qreal textWidth = buttonMetrics.horizontalAdvance(button->text()) / std::max(s, 0.01);
        place(button, kColumnX, y, std::max(kButtonWidth, textWidth + 28.0), kButtonHeight);
    }
    for (int row = 0; row < recentRows_.size(); ++row) {
        place(recentRows_.at(row), kColumnX + 4.0, kRecentY + row * kRecentRow, kColumnWidth,
              kRecentRow);
    }
    updateRecentRows();
    update();
}

void StartScreen::updateRecentRows()
{
    QFont rowFont(QString::fromLatin1(kBundledUiFamily));
    rowFont.setPixelSize(std::max(1, qRound(kRecentText * cardRect().width() / kCardWidth)));
    const QFontMetrics metrics(rowFont);
    for (int row = 0; row < recentRows_.size(); ++row) {
        QPushButton* entry = recentRows_.at(row);
        if (row >= shown_.size()) {
            entry->hide();
            continue;
        }
        const QString path = shown_.at(row);
        const QString name = QFileInfo(path).fileName();
        // The name alone is ambiguous across folders, so the full path is the
        // tooltip, as in File > Open Recent.
        entry->setText(metrics.elidedText(name, Qt::ElideMiddle, entry->width())
                           .replace(QLatin1Char('&'), QStringLiteral("&&")));
        entry->setToolTip(path);
        entry->setAccessibleName(name);
        entry->show();
    }
}

StartScreen* installStartScreen(DocumentRegistry& documents, ImportSaveCoordinator& importSave,
                                CommandRegistry& commands)
{
    QStackedWidget* area = documents.documentArea();
    auto* screen = new StartScreen(area);
    QObject::connect(screen, &StartScreen::newRequested, &commands,
                     [&commands]() { commands.dispatch(QString::fromLatin1(command_ids::FileNew)); });
    QObject::connect(screen, &StartScreen::openRequested, &commands, [&commands]() {
        commands.dispatch(QString::fromLatin1(command_ids::FileOpen));
    });
    QObject::connect(screen, &StartScreen::recentRequested, &importSave,
                     [&importSave](const QString& path) { importSave.openRecent(path); });
    // The coordinator can go before the document area during teardown.
    const QPointer<ImportSaveCoordinator> save(&importSave);
    // An open hides the card at once, including a PDF probe that has no tab
    // yet, so a second click cannot start the same open again.
    const auto sync = [screen, &documents, save]() {
        const bool empty = documents.count() == 0 && save && !save->opensPending();
        if (empty) {
            screen->raise();
        }
        screen->setVisible(empty);
    };
    const auto refresh = [screen, save, sync]() {
        if (save) {
            screen->setRecentFiles(save->recentFiles());
        }
        sync();
    };
    // Recheck the files when the last document closes; they may have moved.
    QObject::connect(&documents, &DocumentRegistry::documentsChanged, screen,
                     [&documents, sync, refresh]() { documents.count() == 0 ? refresh() : sync(); });
    QObject::connect(&importSave, &ImportSaveCoordinator::opensPendingChanged, screen, sync);
    QObject::connect(&importSave, &ImportSaveCoordinator::recentFilesChanged, screen, refresh);
    // A page change raises the new page; the card stays above the empty pane.
    QObject::connect(area, &QStackedWidget::currentChanged, screen, [screen]() {
        if (screen->isVisible()) {
            screen->raise();
        }
    });
    refresh();
    return screen;
}

} // namespace pictura

#include "moc_start_screen.cpp"
