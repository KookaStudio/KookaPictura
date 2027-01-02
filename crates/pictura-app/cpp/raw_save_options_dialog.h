#pragma once

#include <QtCore/QString>
#include <QtWidgets/QDialog>

#include <functional>

class QCheckBox;
class QComboBox;
class QLineEdit;
class QSpinBox;

namespace pictura {

class PictureView;

enum class RawSettingsAction { Embed, Export, UpdatePreviews };

// Runs an in-place settings command and returns the raw worker status.
QString runRawSettingsUpdate(
    QWidget* parent, PictureView* view, const QString& settings, RawSettingsAction action);

// Save Options for a raw open's Save Image (#402): the destination folder and
// file name, and the DNG options Compatibility, JPEG Preview, Embed Original
// Raw File, Convert to Linear Image and Use Lossy Compression (#1796).
class RawSaveOptionsDialog : public QDialog {
    Q_OBJECT

public:
    explicit RawSaveOptionsDialog(const QString& defaultPath, QWidget* parent = nullptr, int count = 1);

    // The chosen folder and name, `.dng` appended when the name lacks it;
    // empty without a name.
    QString targetPath(int index = 0) const;
    bool safeTargets(const QStringList& paths) const;
    void setRenderedOnly();
    bool dng() const;
    // 0–4: Camera Raw 2.4 … 6.6 and later.
    int compatibility() const;
    // 0 None, 1 Medium Size, 2 Full Size.
    int preview() const;
    bool embedOriginal() const;
    bool linear() const;
    // Enabled only at Camera Raw 6.6 and later; a linear lossy-JPEG DNG.
    bool lossy() const;

    // The Compatibility index of Camera Raw 6.6 and later.
    static constexpr int kCameraRaw66 = 4;

private:
    int count_;
    QSpinBox* sequence_;
    QComboBox* format_;
    QLineEdit* folder_ = nullptr;
    QLineEdit* name_ = nullptr;
    QComboBox* compatibility_ = nullptr;
    QComboBox* preview_ = nullptr;
    QCheckBox* embedOriginal_ = nullptr;
    QCheckBox* linear_ = nullptr;
    QCheckBox* lossy_ = nullptr;
};

QString saveRawTarget(QWidget* parent, PictureView* view, const QString& settings,
    const std::function<bool(QDialog&)>& runDialog, const RawSaveOptionsDialog& options, int index,
    bool& saved);

} // namespace pictura
