#pragma once

// The Layer Style dialog's row keys: "<effect>" or "<effect>#<n>" for an
// effect instance, "" for Blending Options, "@…" for the fixed and sub pages.

#include <QtCore/QString>

namespace pictura::layer_style_keys {

inline QString effectKind(const QString& key)
{
    return key.section(QLatin1Char('#'), 0, 0);
}

inline int effectIndex(const QString& key)
{
    return key.section(QLatin1Char('#'), 1, 1).toInt();
}

inline QString instanceKey(const QString& kind, int index)
{
    return index == 0 ? kind : kind + QLatin1Char('#') + QString::number(index);
}

// The value key a row's checkbox stands for, or empty when it has none.
inline QString enabledKey(const QString& row)
{
    if (row == QLatin1String("@contour")) return QStringLiteral("bevel.edgeContourOn");
    if (row == QLatin1String("@texture")) return QStringLiteral("bevel.textureOn");
    return row.isEmpty() || row.startsWith(QLatin1Char('@')) ? QString()
                                                           : row + QStringLiteral(".on");
}

} // namespace pictura::layer_style_keys
