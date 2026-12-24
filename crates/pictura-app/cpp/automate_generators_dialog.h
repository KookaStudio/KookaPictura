#pragma once

#include <QtCore/QString>
#include <QtCore/QStringList>
#include <QtCore/QList>
#include <QtCore/QPointer>
#include "api/view_bridge.h"
#include <QtWidgets/QDialog>

class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QFontComboBox;
class QLineEdit;
class QListWidget;
class QRadioButton;
class QSpinBox;

namespace pictura {

struct PdfPresentationConfig;

struct PresentationSource {
    QString label;
    QString path;
    QPointer<PictureView> view;
};

class PdfPresentationDialog : public QDialog {
    Q_OBJECT
public:
    explicit PdfPresentationDialog(const QList<PresentationSource>& openDocuments,
                                   const QString& startFolder, QWidget* parent = nullptr);
    QList<PresentationSource> sources() const;
    PdfPresentationConfig presentationOptions() const;
    void addFiles(const QStringList& paths);

private:
    void appendSource(const PresentationSource& source);
    void moveSelected(int delta);
    QList<PresentationSource> openDocuments_;
    QList<PresentationSource> entries_;
    QString startFolder_;
    QListWidget* files_ = nullptr;
    QRadioButton* presentationMode_ = nullptr;
    QCheckBox* timedAdvance_ = nullptr;
    QSpinBox* advanceSeconds_ = nullptr;
    QComboBox* transition_ = nullptr;
};

QStringList contactSheetFiles(const QString& folder, QString* error);

struct ContactSheetOptions {
    QString folder;
    double width = 8;
    double height = 10;
    double resolution = 72;
    int mode = 0;
    int columns = 5;
    int rows = 6;
    bool downFirst = false;
    bool autoSpacing = true;
    double horizontalGap = 0;
    double verticalGap = 0;
    bool rotate = false;
    bool captions = false;
    QString font;
    double fontSize = 12;
    bool flatten = true;
};

double contactSheetCaptionHeight(const ContactSheetOptions& options);

class ContactSheetDialog : public QDialog {
    Q_OBJECT
public:
    explicit ContactSheetDialog(const QString& startFolder, QWidget* parent = nullptr);
    ContactSheetOptions options() const;
    static QString validate(const ContactSheetOptions& options);

private:
    QLineEdit* folder_ = nullptr;
    QDoubleSpinBox *width_ = nullptr, *height_ = nullptr, *resolution_ = nullptr;
    QComboBox *mode_ = nullptr, *order_ = nullptr;
    QSpinBox *columns_ = nullptr, *rows_ = nullptr;
    QCheckBox *autoSpacing_ = nullptr, *rotate_ = nullptr, *captions_ = nullptr, *flatten_ = nullptr;
    QDoubleSpinBox *horizontalGap_ = nullptr, *verticalGap_ = nullptr, *fontSize_ = nullptr;
    QFontComboBox* font_ = nullptr;
};

} // namespace pictura
