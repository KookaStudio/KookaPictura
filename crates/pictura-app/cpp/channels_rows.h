#pragma once

#include <QtCore/QList>
#include <QtCore/QString>

namespace pictura {

struct ChannelRowDef {
    const char* name;
    const char* shortcut;
};

// CS3's channel keys for Use Legacy Channel Shortcuts: a composite that heads
// several rows is Ctrl+~ and the channels count from Ctrl+1; a lone composite
// is Ctrl+1.
// ponytail: the single-channel modes (Gray, Index, Bitmap, Duotone) get the
// lone Ctrl+1 and alphas from Ctrl+2; CS3's own table for them is not documented here.
inline const char* legacyChannelShortcut(int row, int rows)
{
    static const char* const digits[] = {"Ctrl+1", "Ctrl+2", "Ctrl+3", "Ctrl+4", "Ctrl+5"};
    if (rows == 1) {
        return digits[0];
    }
    return row == 0 ? "Ctrl+~" : digits[row - 1];
}

// CS6's rows per mode: the composite on Ctrl+2, the channels from Ctrl+3
// (Multichannel has no composite and starts at Ctrl+1). Shared by the Channels
// panel and the Load Selection dialog so the two colour-row lists cannot drift.
inline QList<ChannelRowDef> standardChannelsForMode(const QString& mode, bool storedPlates)
{
    if (storedPlates) {
        return {};
    }
    if (mode == QLatin1String("grayscale")) {
        return {{"Gray", "Ctrl+2"}};
    }
    if (mode == QLatin1String("cmyk")) {
        return {{"CMYK", "Ctrl+2"},    {"Cyan", "Ctrl+3"},  {"Magenta", "Ctrl+4"},
                {"Yellow", "Ctrl+5"},  {"Black", "Ctrl+6"}};
    }
    if (mode == QLatin1String("lab")) {
        return {{"Lab", "Ctrl+2"}, {"Lightness", "Ctrl+3"}, {"a", "Ctrl+4"}, {"b", "Ctrl+5"}};
    }
    if (mode == QLatin1String("multichannel")) {
        return {{"Cyan", "Ctrl+1"}, {"Magenta", "Ctrl+2"}, {"Yellow", "Ctrl+3"}};
    }
    if (mode == QLatin1String("indexed")) {
        return {{"Index", "Ctrl+2"}};
    }
    if (mode == QLatin1String("bitmap")) {
        return {{"Bitmap", "Ctrl+2"}};
    }
    if (mode == QLatin1String("duotone")) {
        return {{"Duotone", "Ctrl+2"}};
    }
    return {{"RGB", "Ctrl+2"}, {"Red", "Ctrl+3"}, {"Green", "Ctrl+4"}, {"Blue", "Ctrl+5"}};
}

inline QList<ChannelRowDef> channelsForMode(const QString& mode, bool storedPlates = false,
                                            bool legacy = false)
{
    QList<ChannelRowDef> rows = standardChannelsForMode(mode, storedPlates);
    if (legacy && mode != QLatin1String("multichannel")) {
        for (int i = 0; i < rows.size(); ++i) {
            rows[i].shortcut = legacyChannelShortcut(i, int(rows.size()));
        }
    }
    return rows;
}

} // namespace pictura
