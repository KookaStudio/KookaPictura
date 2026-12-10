#pragma once

#include <QtCore/QByteArray>
#include <QtCore/QList>
#include <QtCore/QString>
#include <QtCore/QStringList>
#include <QtCore/QUrl>

namespace pictura {

// One font file of a family, as METADATA.pb lists it. A variable file's name
// carries its axes in brackets ("Roboto[wdth,wght].ttf").
struct GoogleFontFile {
    QString name;
    bool italic = false;
    int weight = 400;
    QString postscript;

    bool isVariable() const { return name.contains(QLatin1Char('[')); }
};

struct GoogleFontAxis {
    QString tag;
    double min = 0.0;
    double max = 0.0;
};

// A weight and style a user installs, and the file that holds it.
struct GoogleFontVariant {
    QString name;
    QString file;
    int weight = 400;
    bool italic = false;
};

struct GoogleFontFamily {
    QString name;
    QString dir;
    QString license;
    QString licenseFile;
    QString designer;
    QStringList categories;
    QStringList subsets;
    QList<GoogleFontFile> files;
    QList<GoogleFontAxis> axes;

    bool isVariable() const;
    bool hasItalic() const;
    // Static files give their own weight; a variable file with a `wght` axis
    // gives every standard weight (100-900 by 100) in range. Ordered by
    // weight, upright before italic.
    QList<GoogleFontVariant> variants() const;
    // The upright 400 file, else the first: the face a row previews.
    QString previewFile() const;
};

// "Bold", "Bold Italic", "Regular", "Italic": the weight word plus Italic.
QString googleFontVariantName(int weight, bool italic);

struct GoogleFontsFilter {
    enum class Style { Any, Italic, Variable, Static };
    QString search;
    QString category;   // a METADATA category code ("SERIF"), empty for any
    QString subset;     // a subset ("cyrillic"), empty for any
    Style style = Style::Any;
};

// The metadata-only catalogue of one google/fonts commit
// (scripts/gen-google-fonts-catalogue.py).
class GoogleFontsCatalogue {
public:
    static GoogleFontsCatalogue fromJson(const QByteArray& json, QString* error = nullptr);
    // PICTURA_GOOGLE_FONTS_CATALOGUE when set, else the bundled resource.
    static GoogleFontsCatalogue bundled();

    bool isValid() const { return !families_.isEmpty(); }
    const QString& repository() const { return repository_; }
    const QString& commit() const { return commit_; }
    const QUrl& base() const { return base_; }
    const QList<GoogleFontFamily>& families() const { return families_; }

    // Indexes into families(), in catalogue order.
    QList<int> filter(const GoogleFontsFilter& filter) const;
    // The family a document's font name means: by family name, by a
    // PostScript name, or by a PostScript name's family stem, ignoring case
    // and spaces; -1 when none.
    int familyForFontName(const QString& name) const;
    int indexOf(const QString& family) const;
    // Every subset, most families first.
    QStringList subsets() const;

private:
    QString repository_;
    QString commit_;
    QUrl base_;
    QList<GoogleFontFamily> families_;
};

} // namespace pictura
