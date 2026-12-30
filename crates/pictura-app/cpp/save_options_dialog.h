#pragma once

#include <QtWidgets/QDialog>

#include <optional>

class QCheckBox;

namespace pictura {

// The per-save PSD/PSB/JPEG/TIFF options dialog: whether the document profile
// is embedded and, when `thumbnailDefault` is set, whether the file carries a
// thumbnail.
class SaveOptionsDialog : public QDialog {
    Q_OBJECT

public:
    explicit SaveOptionsDialog(bool embedDefault, bool profileAvailable,
                               QWidget* parent = nullptr,
                               std::optional<bool> thumbnailDefault = std::nullopt);

    bool embedProfile() const;
    // The Thumbnail answer; empty when the dialog did not ask.
    std::optional<bool> thumbnail() const;
    void setEmbedForTest(bool on);

private:
    QCheckBox* embed_ = nullptr;
    QCheckBox* thumbnail_ = nullptr;
};

} // namespace pictura
