#pragma once

// The styles of a Type session's text, and the edits the options bar, the
// Character panel, and the menus make to them.

#include <QtCore/QList>
#include <QtCore/QString>

#include <functional>

#include "api/type_api.h"

namespace pictura {

struct TypeOptions;

// One style of text: its font family and character attributes.
struct TypeStyle {
    QString family;
    CharacterSetting character;

    bool operator==(const TypeStyle& other) const
    {
        return family == other.family && character == other.character;
    }
};

// A change to a style. It sets only the attributes the user changed, so
// applying it to every run keeps their other differences.
using TypeStyleEdit = std::function<void(TypeStyle&)>;

// Consecutive runs of styled text covering a text of `length()` UTF-16 units.
// There is always one run, which holds the style of an empty text.
class TypeStyleRuns {
public:
    TypeStyleRuns() = default;
    TypeStyleRuns(const TypeStyle& style, int length);
    explicit TypeStyleRuns(const type_api::TypeSpec& spec);

    int length() const;
    // The style of the character at `index`, or of the nearest one.
    const TypeStyle& at(int index) const;
    // The styles in [from, to), equal neighbours once; never empty.
    QList<TypeStyle> styles(int from, int to) const;

    // `removed` units at `at` became `inserted` units in `style`.
    void splice(int at, int removed, int inserted, const TypeStyle& style);
    // Edit [from, to). Anti-aliasing and Fractional Widths belong to the whole
    // layer, so a change to them reaches every run.
    void edit(int from, int to, const TypeStyleEdit& edit);
    void shareLayerAttributes(const TypeStyle& style);

    // Write the font, character set, and runs of `spec`.
    void store(type_api::TypeSpec& spec) const;

private:
    struct Run {
        int length = 0;
        TypeStyle style;
    };

    // Make a run start at `index` and return its position in the list.
    int split(int index);
    void merge();

    QList<Run> runs_{Run{}};
};

// Edit every run of `spec`.
void editTypeStyle(type_api::TypeSpec& spec, const TypeStyleEdit& edit);

// The styles of `spec`, equal neighbours once.
QList<TypeStyle> typeStyles(const type_api::TypeSpec& spec);

// `base` showing `styles`, sizes measured at `scale`; an attribute that differs
// between them is marked mixed and holds the first one's value.
TypeOptions typeOptionsFor(TypeOptions base, const QList<TypeStyle>& styles, double scale);

// The style edit that takes the bar from `was` to `now`; null for none.
TypeStyleEdit typeOptionsEdit(const TypeOptions& was, const TypeOptions& now, double scale);

} // namespace pictura
