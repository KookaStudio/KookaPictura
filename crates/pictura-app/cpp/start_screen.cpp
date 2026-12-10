#include "start_screen.h"

#include "fonts.h"

#include <QtCore/QCoreApplication>
#include <QtCore/QEvent>
#include <QtCore/QFileInfo>
#include <QtCore/QHash>
#include <QtGui/QFontDatabase>
#include <QtGui/QFontMetricsF>
#include <QtGui/QMouseEvent>
#include <QtGui/QPainter>
#include <QtGui/QPainterPath>
#include <QtWidgets/QLabel>
#include <QtWidgets/QPushButton>

#include <algorithm>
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
constexpr qreal kRecentTitleY = 160.0;
constexpr qreal kRecentTitleHeight = 44.0;
constexpr qreal kRecentTitleText = 30.0;
constexpr qreal kRecentY = 212.0;
constexpr qreal kRecentRow = 28.0;
constexpr qreal kRecentText = 15.0;

QFont bundledFace(const QString& resource, const QString& fallback, QFont::Weight weight)
{
    static QHash<QString, QString> families;
    auto it = families.find(resource);
    if (it == families.end()) {
        const int id = QFontDatabase::addApplicationFont(resource);
        it = families.insert(
            resource, id >= 0 ? QFontDatabase::applicationFontFamilies(id).value(0, fallback) : fallback);
    }
    QFont font(*it);
    font.setWeight(weight);
    return font;
}

// The pixel size at which `text` spans `width`.
QFont fitted(QFont font, const QString& text, qreal width)
{
    constexpr int kProbe = 100;
    font.setPixelSize(kProbe);
    const qreal advance = QFontMetricsF(font).horizontalAdvance(text);
    if (advance > 0.0) {
        font.setPixelSize(std::max(1, qRound(kProbe * width / advance)));
    }
    return font;
}

void drawCentred(QPainter& painter, const QFont& font, const QString& text, qreal centreX,
                 qreal baseline)
{
    painter.setFont(font);
    const qreal advance = QFontMetricsF(font).horizontalAdvance(text);
    painter.drawText(QPointF(centreX - advance / 2.0, baseline), text);
}

} // namespace

QFont StartScreen::studioFont()
{
    return bundledFace(QStringLiteral(":/fonts/Cantarell-Light.otf"), QStringLiteral("Cantarell"),
                       QFont::Light);
}

QFont StartScreen::titleFont()
{
    return bundledFace(QStringLiteral(":/fonts/Cinzel-Black.ttf"), QStringLiteral("Cinzel"),
                       QFont::Black);
}

StartScreen::StartScreen(QWidget* area)
    : QWidget(area)
    , logo_(QStringLiteral(":/icons/app.png"))
{
    setObjectName(QStringLiteral("startScreen"));
    setAttribute(Qt::WA_StyledBackground, false);

    newButton_ = new QPushButton(this);
    newButton_->setObjectName(QStringLiteral("startNew"));
    openButton_ = new QPushButton(this);
    openButton_->setObjectName(QStringLiteral("startOpen"));
    for (QPushButton* button : {newButton_, openButton_}) {
        button->setCursor(Qt::PointingHandCursor);
        button->setFocusPolicy(Qt::TabFocus);
    }
    connect(newButton_, &QPushButton::clicked, this, &StartScreen::newRequested);
    connect(openButton_, &QPushButton::clicked, this, &StartScreen::openRequested);

    recentTitle_ = new QLabel(this);
    recentTitle_->setObjectName(QStringLiteral("startRecentTitle"));

    for (int row = 0; row < kRecentShown; ++row) {
        auto* entry = new QPushButton(this);
        entry->setObjectName(QStringLiteral("startRecent%1").arg(row));
        entry->setProperty("startRecent", true);
        entry->setCursor(Qt::PointingHandCursor);
        entry->setFocusPolicy(Qt::TabFocus);
        entry->hide();
        connect(entry, &QPushButton::clicked, this, [this, row]() {
            if (row < shown_.size()) {
                emit recentRequested(shown_.at(row));
            }
        });
        recentRows_.append(entry);
    }

    retranslate();
    area->installEventFilter(this);
    setGeometry(area->rect());
}

void StartScreen::setRecentFiles(const QStringList& files)
{
    shown_.clear();
    for (const QString& path : files) {
        if (shown_.size() == kRecentShown) {
            break;
        }
        if (!path.isEmpty() && QFileInfo::exists(path)) {
            shown_.append(path);
        }
    }
    updateRecentRows();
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

    const QString studio = QStringLiteral("Kooka Studio");
    const QString title = QStringLiteral("Pictura");
    painter.setPen(kStudioColor);
    drawCentred(painter, fitted(studioFont(), studio, kStudioWidth * s), studio,
                kWordmarkCentreX * s, kStudioBaseline * s);
    painter.setPen(kTitleColor);
    drawCentred(painter, fitted(titleFont(), title, kTitleWidth * s), title,
                kWordmarkCentreX * s, kTitleBaseline * s);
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
    recentTitle_->setText(QCoreApplication::translate("PicturaUi", "Recent Files"));
    relayout();
}

void StartScreen::relayout()
{
    const QRectF card = cardRect();
    const qreal s = card.width() / kCardWidth;
    const auto px = [s](qreal units) { return std::max(1, qRound(units * s)); };
    const QString ui = QString::fromLatin1(kBundledUiFamily);
    const QString studio = studioFont().family();

    // A style sheet of its own, so the application chrome rules for buttons
    // and labels do not restyle the card.
    const QString sheet = QStringLiteral(
        "QPushButton#startNew, QPushButton#startOpen {"
        " background: #000000; color: #ffffff; border: none; border-radius: %1px;"
        " font-family: \"%2\"; font-size: %3px; padding: 0px; }"
        "QPushButton#startNew:hover, QPushButton#startOpen:hover { background: #333333; }"
        "QPushButton#startNew:focus, QPushButton#startOpen:focus { border: 1px solid #c8866c; }"
        "QPushButton[startRecent=\"true\"] {"
        " background: transparent; color: #2b2b2b; border: none; text-align: left;"
        " font-family: \"%2\"; font-size: %4px; padding: 0px; }"
        "QPushButton[startRecent=\"true\"]:hover, QPushButton[startRecent=\"true\"]:focus {"
        " color: #b5694f; text-decoration: underline; }"
        "QLabel#startRecentTitle {"
        " background: transparent; color: #8a8a8a; font-family: \"%5\"; font-weight: 300;"
        " font-size: %6px; }")
                              .arg(px(7.0))
                              .arg(ui)
                              .arg(px(kButtonText))
                              .arg(px(kRecentText))
                              .arg(studio)
                              .arg(px(kRecentTitleText));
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
    place(recentTitle_, kColumnX + 2.0, kRecentTitleY, kColumnWidth, kRecentTitleHeight);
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

} // namespace pictura

#include "moc_start_screen.cpp"
