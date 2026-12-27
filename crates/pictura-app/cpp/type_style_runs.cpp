#include "type_style_runs.h"

#include "tool_options.h"
#include "type_fonts.h"

#include <algorithm>

namespace pictura {

TypeStyleRuns::TypeStyleRuns(const TypeStyle& style, int length)
    : runs_{Run{length, style}}
{
}

TypeStyleRuns::TypeStyleRuns(const type_api::TypeSpec& spec)
    : runs_{Run{int(spec.text.size()), {familyForFontName(spec.font), spec.character}}}
{
    if (spec.setting.runs.empty()) {
        return;
    }
    runs_.clear();
    for (const TypeRun& run : spec.setting.runs) {
        runs_.append({int(run.length), {familyForFontName(run.font), run.character}});
    }
}

int TypeStyleRuns::length() const
{
    int total = 0;
    for (const Run& run : runs_) {
        total += run.length;
    }
    return total;
}

const TypeStyle& TypeStyleRuns::at(int index) const
{
    int end = 0;
    for (const Run& run : runs_) {
        end += run.length;
        if (index < end) {
            return run.style;
        }
    }
    return runs_.last().style;
}

QList<TypeStyle> TypeStyleRuns::styles(int from, int to) const
{
    QList<TypeStyle> out;
    int start = 0;
    for (const Run& run : runs_) {
        const int end = start + run.length;
        if (end > from && start < to && (out.isEmpty() || !(out.last() == run.style))) {
            out.append(run.style);
        }
        start = end;
    }
    if (out.isEmpty()) {
        out.append(at(from));
    }
    return out;
}

int TypeStyleRuns::split(int index)
{
    int start = 0;
    for (int i = 0; i < runs_.size(); ++i) {
        if (index <= start) {
            return i;
        }
        const int length = runs_.at(i).length;
        if (index < start + length) {
            Run tail = runs_.at(i);
            tail.length = start + length - index;
            runs_[i].length = index - start;
            runs_.insert(i + 1, tail);
            return i + 1;
        }
        start += length;
    }
    return int(runs_.size());
}

void TypeStyleRuns::merge()
{
    for (int i = int(runs_.size()) - 1; i >= 0 && runs_.size() > 1; --i) {
        if (runs_.at(i).length == 0) {
            runs_.removeAt(i);
        }
    }
    for (int i = int(runs_.size()) - 1; i > 0; --i) {
        if (runs_.at(i).style == runs_.at(i - 1).style) {
            runs_[i - 1].length += runs_.at(i).length;
            runs_.removeAt(i);
        }
    }
}

void TypeStyleRuns::splice(int at, int removed, int inserted, const TypeStyle& style)
{
    // A copy: `style` may be one of the runs being replaced.
    const TypeStyle kept = style;
    const int first = split(at);
    const int last = split(at + removed);
    runs_.remove(first, last - first);
    if (inserted > 0 || runs_.isEmpty()) {
        runs_.insert(first, Run{inserted, kept});
    }
    merge();
}

void TypeStyleRuns::edit(int from, int to, const TypeStyleEdit& edit)
{
    if (length() == 0) {
        edit(runs_.first().style);
        return;
    }
    if (from >= to) {
        return;
    }
    const int first = split(from);
    const int last = split(to);
    for (int i = first; i < last; ++i) {
        edit(runs_[i].style);
    }
    shareLayerAttributes(TypeStyle(runs_.at(first).style));
}

void TypeStyleRuns::shareLayerAttributes(const TypeStyle& style)
{
    for (Run& run : runs_) {
        run.style.character.anti_alias = style.character.anti_alias;
        run.style.character.fractional_widths = style.character.fractional_widths;
    }
    merge();
}

void TypeStyleRuns::store(type_api::TypeSpec& spec) const
{
    spec.font = runs_.first().style.family;
    spec.character = runs_.first().style.character;
    spec.setting.runs = {};
    if (runs_.size() < 2) {
        return;
    }
    for (const Run& run : runs_) {
        spec.setting.runs.push_back(TypeRun{run.length, run.style.family, run.style.character});
    }
}

void editTypeStyle(type_api::TypeSpec& spec, const TypeStyleEdit& edit)
{
    TypeStyleRuns runs(spec);
    runs.edit(0, runs.length(), edit);
    runs.store(spec);
}

QList<TypeStyle> typeStyles(const type_api::TypeSpec& spec)
{
    const TypeStyleRuns runs(spec);
    return runs.styles(0, runs.length());
}

TypeOptions typeOptionsFor(TypeOptions base, const QList<TypeStyle>& styles, double scale)
{
    const TypeStyle& first = styles.first();
    if (!first.family.isEmpty()) {
        base.family = first.family;
    }
    base.size = first.character.size * scale;
    base.color = QColor::fromRgba(first.character.color);
    base.antialias = first.character.anti_alias;
    const auto differs = [&styles](auto value) {
        return std::any_of(styles.begin(), styles.end(), [&](const TypeStyle& style) {
            return value(style) != value(styles.first());
        });
    };
    base.familyMixed = differs([](const TypeStyle& s) { return s.family; });
    base.sizeMixed = differs([](const TypeStyle& s) { return s.character.size; });
    base.colorMixed = differs([](const TypeStyle& s) { return s.character.color; });
    return base;
}

TypeStyleEdit typeOptionsEdit(const TypeOptions& was, const TypeOptions& now, double scale)
{
    // Choosing the first run's value for a mixed field changes only the mark.
    const bool family = now.family != was.family || (was.familyMixed && !now.familyMixed);
    const bool size = now.size != was.size || (was.sizeMixed && !now.sizeMixed);
    const bool color = now.color != was.color || (was.colorMixed && !now.colorMixed);
    const bool antialias = now.antialias != was.antialias;
    if (!family && !size && !color && !antialias) {
        return nullptr;
    }
    return [=](TypeStyle& style) {
        if (family) {
            style.family = now.family;
        }
        if (size) {
            style.character.size = now.size / scale;
        }
        if (color) {
            style.character.color = now.color.rgba();
        }
        if (antialias) {
            style.character.anti_alias = now.antialias;
        }
    };
}

} // namespace pictura
