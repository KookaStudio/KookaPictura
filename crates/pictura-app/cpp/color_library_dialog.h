#pragma once

#include <QtCore/QString>
#include <QtGui/QColor>
#include <QtWidgets/QDialog>

class QComboBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QPushButton;

namespace pictura {

class ColorSwatchWidget;

/// The colour, book, and ink identity chosen from a spot-color book.
struct SpotSelection {
    QColor color;
    QString book;
    QString inkNumber;
    QString name;

    bool isValid() const { return color.isValid(); }
};

/// Photoshop's Custom Colors dialog: choose a book, locate an ink by number or
/// patch, and accept its colour. Also imports Adobe Color Book (`.acb`) files.
class ColorLibraryDialog : public QDialog {
    Q_OBJECT

public:
    explicit ColorLibraryDialog(const QColor& current, QWidget* parent = nullptr);

    SpotSelection selection() const;
    QString selectedBookName() const;
    QString selectedInkNumber() const;
    QString selectedName() const;
    QColor selectedColor() const;

private slots:
    void onBookChanged(int comboIndex);
    void onInkEdited(const QString& text);
    void onPatchChanged(int row);
    void loadBook();

private:
    void populateBooks(int selectIndex);
    void selectNearest();
    void updatePreview(int row);

    QColor m_current;
    QComboBox* m_book = nullptr;
    QLineEdit* m_ink = nullptr;
    QListWidget* m_patches = nullptr;
    ColorSwatchWidget* m_preview = nullptr;
    QLabel* m_name = nullptr;
    QPushButton* m_ok = nullptr;
    bool m_updating = false;
};

} // namespace pictura
