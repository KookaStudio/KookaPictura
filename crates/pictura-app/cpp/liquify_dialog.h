#pragma once

// CS6's Liquify workspace: the tool column on the left, the preview in the
// middle, and on the right OK / Cancel / Load Last Mesh / Advanced Mode over
// the tool, reconstruct, mask and view options. Basic mode shows CS6's short
// column (Forward Warp, Reconstruct, Pucker, Bloat, Push Left, Hand, Zoom)
// with Size and Pressure; Advanced adds Twirl, Mirror, Turbulence and the
// Freeze/Thaw masks with Density, Rate and Turbulent Jitter. The mesh lives in
// a Rust session; OK keeps it and fills the `liquify` slot with its id.
// View Options (Advanced) show or hide the picture, draw the mesh (Small /
// Medium / Large, a colour), tint the freeze mask, and lay a backdrop of all
// other layers or one layer in front of, behind, or blended with it.
// Mask Options also freeze from the selection, layer mask, transparency or
// Quick Mask, and Save / Load Mesh use Pictura's own file format, as Adobe's
// is closed (`liquify_dialog_options.cpp`).

#include <QtCore/QList>
#include <QtCore/QPointer>
#include <QtGui/QImage>
#include <QtWidgets/QDialog>

class QBoxLayout;
class QTimer;
class QButtonGroup;
class QCheckBox;
class QComboBox;
class QGroupBox;
class QLabel;
class QPushButton;
class QSpinBox;

namespace pictura {

class LiquifyCanvas;
class PictureView;

class LiquifyDialog : public QDialog {
    Q_OBJECT

public:
    // Tool ids; the first ten index the Rust session's tools.
    enum Tool {
        ForwardWarp,
        Reconstruct,
        Twirl,
        Pucker,
        Bloat,
        PushLeft,
        Mirror,
        Turbulence,
        Freeze,
        Thaw,
        Hand,
        Zoom,
    };

    // `documentName` titles the dialog, as CS6's "Liquify (name @ zoom)".
    LiquifyDialog(PictureView* view, const QString& documentName, QWidget* parent = nullptr);
    ~LiquifyDialog() override;

    // Whether the session opened over the active layer.
    bool ready() const { return ready_; }

    // Replace the distortion with kept mesh `id` (Last Filter Settings).
    // `record` is false for the dialog's initial mesh, which is the undo
    // baseline.
    bool loadMesh(int id, bool record = true);

    // Write the distortion to `path`; false when it could not be written.
    bool saveMeshFile(const QString& path);
    // Replace the distortion with the file's, as one undo step. Returns why it
    // was refused, or an empty string.
    QString loadMeshFile(const QString& path);

    bool advanced() const;
    void setAdvanced(bool on);
    int tool() const;
    void selectTool(int tool);
    LiquifyCanvas* canvas() const { return canvas_; }
    // The kept mesh's id after OK; 0 when nothing was distorted.
    int meshId() const { return meshId_; }

    void accept() override;
    void reject() override;

    // Run the dialog modally. On OK with a distortion, `out` holds the mesh
    // id; an undistorted OK or Cancel returns false.
    static bool get(PictureView* view, const QString& documentName, const QList<double>& initial,
                    QList<double>* out, QWidget* parent);

private:
    QSpinBox* addSliderRow(QWidget* box, const QString& label, const QString& name, int minimum,
                           int maximum, int value, int sliderMaximum = -1);
    void pushBrush(bool reverse);
    void toolChanged();
    void resizeBrush(bool larger);
    void showMaskChanged();
    void meshChanged();
    // `refetch`: Show Backdrop or Use changed, so the picture is read again.
    void backdropChanged(bool refetch);
    void pollBackdrop();
    // The Revert Reconstruction prompt; the preview follows its amount.
    void reconstructWithAmount();
    // The five combine buttons, each with a menu of mask sources.
    void addMaskSources(QBoxLayout* layout);
    void guidesChanged();
    void saveMesh();
    void openMesh();
    void undo();
    void redo();
    void updateZoomLabel();
    void finish(bool keep);

    bool hasActiveOrigin() const;
    QPointer<PictureView> view_;
    quint64 documentGeneration_ = 0;
    bool ready_ = false;
    bool finished_ = false;
    int meshId_ = 0;

    LiquifyCanvas* canvas_ = nullptr;
    QButtonGroup* tools_ = nullptr;
    QCheckBox* advanced_ = nullptr;
    QPushButton* loadLast_ = nullptr;
    QSpinBox* size_ = nullptr;
    QSpinBox* density_ = nullptr;
    QSpinBox* pressure_ = nullptr;
    QSpinBox* rate_ = nullptr;
    QSpinBox* jitter_ = nullptr;
    QCheckBox* stylus_ = nullptr;
    QCheckBox* pinEdges_ = nullptr;
    QWidget* meshFiles_ = nullptr;
    QPushButton* reconstruct_ = nullptr;
    QGroupBox* maskBox_ = nullptr;
    QGroupBox* viewBox_ = nullptr;
    QCheckBox* showImage_ = nullptr;
    QCheckBox* showMesh_ = nullptr;
    QCheckBox* showGuides_ = nullptr;
    QComboBox* meshSize_ = nullptr;
    QComboBox* meshColor_ = nullptr;
    QList<QWidget*> meshControls_;
    QCheckBox* showMask_ = nullptr;
    QComboBox* maskColor_ = nullptr;
    QCheckBox* showBackdrop_ = nullptr;
    QComboBox* backdropUse_ = nullptr;
    QComboBox* backdropMode_ = nullptr;
    QSpinBox* backdropOpacity_ = nullptr;
    QList<QWidget*> backdropControls_;
    QImage backdrop_;
    QTimer* backdropPoll_ = nullptr;
    QLabel* zoomLabel_ = nullptr;
    QList<QWidget*> advancedOnly_;
    QString documentName_;
};

} // namespace pictura
