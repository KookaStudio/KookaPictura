#pragma once

#include <QtCore/QByteArray>
#include <QtCore/QList>
#include <QtCore/QString>
#include <cstdarg>

namespace workflow {

// The checks share one live window. A diagnostic can precede the assertion,
// so publish the rows to Qt only after the ordered run returns.
struct Outcome {
    QByteArray name;
    QByteArray diagnostic;
    QByteArray failure;
    QByteArray skipped;
};

inline QList<Outcome> outcomes;

inline void begin(const char* name)
{
    outcomes.append(Outcome{name, {}, {}, {}});
}

inline void detail(const char* format, ...)
{
    va_list args;
    va_start(args, format);
    outcomes.last().diagnostic = QString::vasprintf(format, args).toUtf8();
    va_end(args);
}

inline int fail(const char* format, ...)
{
    va_list args;
    va_start(args, format);
    auto& row = outcomes.last();
    row.failure = QString::vasprintf(format, args).toUtf8();
    va_end(args);
    if (!row.diagnostic.isEmpty()) row.failure += " (" + row.diagnostic + ')';
    return 1;
}

inline void skip(const char* reason)
{
    outcomes.last().skipped = reason;
}

} // namespace workflow
