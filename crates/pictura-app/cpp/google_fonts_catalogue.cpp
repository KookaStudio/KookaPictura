#include "google_fonts_catalogue.h"

#include <QtCore/QFile>
#include <QtCore/QHash>
#include <QtCore/QJsonArray>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>

#include <algorithm>

namespace pictura {

namespace {

QString key(const QString& name)
{
    QString out;
    out.reserve(name.size());
    for (const QChar c : name) {
        if (!c.isSpace()) {
            out.append(c.toLower());
        }
    }
    return out;
}

QStringList strings(const QJsonValue& value)
{
    QStringList out;
    for (const QJsonValue& item : value.toArray()) {
        out.append(item.toString());
    }
    return out;
}

} // namespace

QString googleFontVariantName(int weight, bool italic)
{
    static const char* const kWords[] = {"Thin", "ExtraLight", "Light", "Regular", "Medium",
                                         "SemiBold", "Bold", "ExtraBold", "Black"};
    const int step = std::clamp((weight + 50) / 100, 1, 9);
    if (step == 4) {
        return italic ? QStringLiteral("Italic") : QStringLiteral("Regular");
    }
    const QString word = QString::fromLatin1(kWords[step - 1]);
    return italic ? word + QStringLiteral(" Italic") : word;
}

bool GoogleFontFamily::isVariable() const
{
    return std::any_of(files.cbegin(), files.cend(),
                       [](const GoogleFontFile& file) { return file.isVariable(); });
}

bool GoogleFontFamily::hasItalic() const
{
    return std::any_of(files.cbegin(), files.cend(),
                       [](const GoogleFontFile& file) { return file.italic; });
}

QList<GoogleFontVariant> GoogleFontFamily::variants() const
{
    const auto weightAxis = std::find_if(axes.cbegin(), axes.cend(), [](const GoogleFontAxis& a) {
        return a.tag == QStringLiteral("wght");
    });
    QList<GoogleFontVariant> out;
    for (const GoogleFontFile& file : files) {
        QList<int> weights;
        if (file.isVariable() && weightAxis != axes.cend()) {
            for (int w = 100; w <= 900; w += 100) {
                if (w >= weightAxis->min && w <= weightAxis->max) {
                    weights.append(w);
                }
            }
        }
        if (weights.isEmpty()) {
            weights.append(file.weight);
        }
        for (const int w : weights) {
            out.append({googleFontVariantName(w, file.italic), file.name, w, file.italic});
        }
    }
    std::stable_sort(out.begin(), out.end(), [](const auto& a, const auto& b) {
        return a.weight != b.weight ? a.weight < b.weight : (!a.italic && b.italic);
    });
    return out;
}

QString GoogleFontFamily::previewFile() const
{
    for (const GoogleFontFile& file : files) {
        if (!file.italic && (file.weight == 400 || file.isVariable())) {
            return file.name;
        }
    }
    return files.isEmpty() ? QString() : files.first().name;
}

GoogleFontsCatalogue GoogleFontsCatalogue::fromJson(const QByteArray& json, QString* error)
{
    QJsonParseError parse;
    const QJsonObject root = QJsonDocument::fromJson(json, &parse).object();
    GoogleFontsCatalogue out;
    if (parse.error != QJsonParseError::NoError || root.isEmpty()) {
        if (error) {
            *error = parse.errorString();
        }
        return out;
    }
    const QJsonObject source = root.value(QStringLiteral("source")).toObject();
    out.repository_ = source.value(QStringLiteral("repository")).toString();
    out.commit_ = source.value(QStringLiteral("commit")).toString();
    out.base_ = QUrl(source.value(QStringLiteral("base")).toString());
    for (const QJsonValue& value : root.value(QStringLiteral("families")).toArray()) {
        const QJsonObject entry = value.toObject();
        GoogleFontFamily family;
        family.name = entry.value(QStringLiteral("name")).toString();
        family.dir = entry.value(QStringLiteral("dir")).toString();
        family.license = entry.value(QStringLiteral("license")).toString();
        family.licenseFile = entry.value(QStringLiteral("licenseFile")).toString();
        family.designer = entry.value(QStringLiteral("designer")).toString();
        family.categories = strings(entry.value(QStringLiteral("category")));
        family.subsets = strings(entry.value(QStringLiteral("subsets")));
        for (const QJsonValue& item : entry.value(QStringLiteral("files")).toArray()) {
            const QJsonArray f = item.toArray();
            family.files.append({f.at(0).toString(), f.at(1).toInt() != 0, f.at(2).toInt(400),
                                 f.at(3).toString()});
        }
        for (const QJsonValue& item : entry.value(QStringLiteral("axes")).toArray()) {
            const QJsonArray a = item.toArray();
            family.axes.append({a.at(0).toString(), a.at(1).toDouble(), a.at(2).toDouble()});
        }
        // A family without a name, a directory, a file, or a licence cannot be
        // installed with its provenance, so it is not offered.
        if (family.name.isEmpty() || family.dir.isEmpty() || family.files.isEmpty()
            || family.licenseFile.isEmpty()) {
            continue;
        }
        out.families_.append(family);
    }
    if (error && out.families_.isEmpty()) {
        *error = QStringLiteral("the catalogue lists no families");
    }
    return out;
}

GoogleFontsCatalogue GoogleFontsCatalogue::bundled()
{
    const QString override = qEnvironmentVariable("PICTURA_GOOGLE_FONTS_CATALOGUE");
    QFile file(override.isEmpty() ? QStringLiteral(":/google-fonts/catalogue.json") : override);
    if (!file.open(QIODevice::ReadOnly)) {
        return {};
    }
    return fromJson(file.readAll());
}

QList<int> GoogleFontsCatalogue::filter(const GoogleFontsFilter& filter) const
{
    const QString search = filter.search.trimmed();
    QList<int> out;
    for (int i = 0; i < families_.size(); ++i) {
        const GoogleFontFamily& family = families_.at(i);
        if (!search.isEmpty() && !family.name.contains(search, Qt::CaseInsensitive)
            && !family.designer.contains(search, Qt::CaseInsensitive)) {
            continue;
        }
        if (!filter.category.isEmpty() && !family.categories.contains(filter.category)) {
            continue;
        }
        if (!filter.subset.isEmpty() && !family.subsets.contains(filter.subset)) {
            continue;
        }
        switch (filter.style) {
        case GoogleFontsFilter::Style::Any:
            break;
        case GoogleFontsFilter::Style::Italic:
            if (!family.hasItalic()) {
                continue;
            }
            break;
        case GoogleFontsFilter::Style::Variable:
            if (!family.isVariable()) {
                continue;
            }
            break;
        case GoogleFontsFilter::Style::Static:
            if (family.isVariable()) {
                continue;
            }
            break;
        }
        out.append(i);
    }
    return out;
}

int GoogleFontsCatalogue::familyForFontName(const QString& name) const
{
    const QString wanted = key(name);
    const QString stem = key(name.section(QLatin1Char('-'), 0, 0));
    if (wanted.isEmpty()) {
        return -1;
    }
    int byStem = -1;
    for (int i = 0; i < families_.size(); ++i) {
        const GoogleFontFamily& family = families_.at(i);
        const QString familyKey = key(family.name);
        if (familyKey == wanted) {
            return i;
        }
        for (const GoogleFontFile& file : family.files) {
            if (!file.postscript.isEmpty() && key(file.postscript) == wanted) {
                return i;
            }
        }
        if (byStem < 0 && familyKey == stem) {
            byStem = i;
        }
    }
    return byStem;
}

int GoogleFontsCatalogue::indexOf(const QString& family) const
{
    for (int i = 0; i < families_.size(); ++i) {
        if (families_.at(i).name == family) {
            return i;
        }
    }
    return -1;
}

QStringList GoogleFontsCatalogue::subsets() const
{
    QHash<QString, int> counts;
    for (const GoogleFontFamily& family : families_) {
        for (const QString& subset : family.subsets) {
            ++counts[subset];
        }
    }
    QStringList out = counts.keys();
    std::sort(out.begin(), out.end(), [&counts](const QString& a, const QString& b) {
        return counts.value(a) != counts.value(b) ? counts.value(a) > counts.value(b) : a < b;
    });
    return out;
}

} // namespace pictura
