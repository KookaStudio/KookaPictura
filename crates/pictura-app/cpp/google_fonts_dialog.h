#pragma once

#include "google_fonts_catalogue.h"

#include <QtCore/QAbstractListModel>
#include <QtCore/QHash>
#include <QtCore/QList>
#include <QtGui/QRawFont>
#include <QtWidgets/QDialog>

class QComboBox;
class QLabel;
class QLineEdit;
class QListView;
class QPushButton;
class QTimer;

namespace pictura {

class GoogleFontsStore;

// The filtered family rows and the preview faces fetched for them.
class GoogleFontsModel : public QAbstractListModel {
    Q_OBJECT

public:
    enum Role { PreviewFontRole = Qt::UserRole + 1, CategoryRole };

    explicit GoogleFontsModel(const GoogleFontsCatalogue& catalogue, QObject* parent = nullptr);

    int rowCount(const QModelIndex& parent = {}) const override;
    QVariant data(const QModelIndex& index, int role) const override;

    void setFilter(const GoogleFontsFilter& filter);
    const GoogleFontFamily* family(int row) const;
    int rowOf(const QString& family) const;
    // Keep `font` as the preview of the family in `dir`; at most kMaxFaces
    // faces are kept, the least recently set dropped first.
    void setPreview(const QString& dir, const QRawFont& font);
    QRawFont preview(const QString& dir) const { return previews_.value(dir); }

private:
    static constexpr int kMaxFaces = 64;
    const GoogleFontsCatalogue& catalogue_;
    QList<int> rows_;
    QHash<QString, QRawFont> previews_;
    QList<QString> previewOrder_;
};

// Type > Browse Google Fonts…: search, filter, preview, and install families
// of the pinned Google Fonts catalogue.
class GoogleFontsDialog : public QDialog {
    Q_OBJECT

public:
    explicit GoogleFontsDialog(GoogleFontsStore& store, QWidget* parent = nullptr);
    ~GoogleFontsDialog() override;

    void setSearch(const QString& text);

    // Test hooks.
    QStringList listedFamilies() const;
    QString currentFamily() const;
    QRawFont previewFace(const QString& family) const;
    bool selectFamily(const QString& family);
    bool selectVariant(const QString& variant);
    void requestVisiblePreviewsForTest() { requestVisiblePreviews(); }

signals:
    void installFinished(const QString& error);

protected:
    void showEvent(QShowEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;

private:
    void applyFilter();
    void requestVisiblePreviews();
    void loadPreview(const QString& dir, const QString& file);
    void currentFamilyChanged();
    void install();

    GoogleFontsStore& store_;
    GoogleFontsModel* model_ = nullptr;
    QLineEdit* search_ = nullptr;
    QComboBox* category_ = nullptr;
    QComboBox* language_ = nullptr;
    QComboBox* style_ = nullptr;
    QListView* list_ = nullptr;
    QComboBox* variant_ = nullptr;
    QLabel* license_ = nullptr;
    QLabel* status_ = nullptr;
    QPushButton* install_ = nullptr;
    QTimer* previewTimer_ = nullptr;
};

// Show the parent's Google Fonts dialog, creating it on first use; a
// non-empty `search` replaces its search text and selects the family of that
// name when one is listed.
GoogleFontsDialog* showGoogleFontsDialog(QWidget* parent, const QString& search = QString());

} // namespace pictura
