#pragma once

#include <QtCore/QString>

#include <optional>

class QWidget;

namespace pictura {

struct WebOutputSettings {
    int layout = 0;
    int cssReference = 0;
    int tagCase = 0;
    int attributeCase = 0;
    int indentation = 2;
    int lineEnding = 0;
    int emptyCells = 2;
    int tdDimensions = 0;
    int spacerCells = 4;
    bool xhtml = false;
    bool comments = true;
    bool alwaysAlt = true;
    bool quoteAttributes = true;
    bool closeTags = false;
    bool zeroMargins = true;
    bool tileBackground = false;
    bool copyBackground = false;
    bool windowsNames = true;
    bool macNames = false;
    bool unixNames = false;
    bool putImagesInFolder = true;
    QString sliceNaming = QStringLiteral("{document}_{number}");
    QString fileNaming = QStringLiteral("{slice}.{extension}");
    QString imageFolder = QStringLiteral("images");
    QString backgroundColor = QStringLiteral("#FFFFFF");
    QString backgroundImage;

    bool operator==(const WebOutputSettings&) const = default;
};

WebOutputSettings currentWebOutputSettings();
bool rememberWebOutputSettings(const WebOutputSettings& settings);
std::optional<WebOutputSettings> readWebOutputSettings(const QString& path);
bool writeWebOutputSettings(const QString& path, const WebOutputSettings& settings);
std::optional<WebOutputSettings> editWebOutputSettings(QWidget* parent,
                                                     const WebOutputSettings& current);

} // namespace pictura
