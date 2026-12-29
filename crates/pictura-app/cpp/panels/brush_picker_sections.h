#pragma once

#include <QtCore/QList>
#include <QtCore/QString>
#include <QtWidgets/QListWidget>

namespace pictura {

struct PresetRow;

// The Brush Preset picker's grid: brush cells under full-width section headers.
// A header carries -1 as its preset index and its section name in the role below.
class BrushSectionGrid : public QListWidget {
public:
    static constexpr int kSectionRole = Qt::UserRole + 1;

    using QListWidget::QListWidget;

    void addHeader(const QString& section, bool collapsed);

protected:
    void resizeEvent(QResizeEvent* event) override;

private:
    QSize headerSize() const;
};

struct BrushSection {
    QString name;
    QList<int> rows;
};

// The section a library brush belongs to: a family for a built-in, the file
// name for an imported brush, and My Brushes for the rest.
QString brushSectionName(const PresetRow& row);

// Library indices grouped by section, built-in families first and the others in
// library order. `recent` rows form a leading section. `needle` keeps the
// brushes whose own or section name contains it.
QList<BrushSection> brushSections(const QList<PresetRow>& rows, const QList<int>& recent,
                                  const QString& needle);

} // namespace pictura
