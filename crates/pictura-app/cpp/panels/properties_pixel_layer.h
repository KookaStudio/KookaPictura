#pragma once

#include <QtCore/QRectF>
#include <QtCore/QSize>
#include <QtCore/QString>
#include <QtWidgets/QWidget>

#include <vector>

class QComboBox;
class QPushButton;
class QToolButton;

namespace pictura {

class AngleDial;
class NumericField;
class PictureView;
class ToolController;

// The Properties panel's pixel-layer content page: the Transform section
// (width/height/position/angle, aspect lock, mirror) and the Align and
// distribute section, as a post-CS6/CC-style page (#386).
class PropertiesPixelLayer : public QWidget {
    Q_OBJECT

public:
    explicit PropertiesPixelLayer(QWidget* parent = nullptr);

    void setTools(ToolController* tools);
    void setTarget(PictureView* view, const QString& path);
    void clear();
    void refresh();

    NumericField* widthFieldForTest() const { return width_; }
    NumericField* heightFieldForTest() const { return height_; }
    NumericField* xFieldForTest() const { return x_; }
    NumericField* yFieldForTest() const { return y_; }
    NumericField* angleFieldForTest() const { return angle_; }
    AngleDial* angleDialForTest() const { return dial_; }
    QToolButton* lockForTest() const { return lock_; }
    QToolButton* mirrorHForTest() const { return mirrorH_; }
    QToolButton* mirrorVForTest() const { return mirrorV_; }
    QToolButton* alignButtonForTest(int edge) const;
    QToolButton* distributeButtonForTest(int edge) const;
    QComboBox* alignToForTest() const { return alignTo_; }
    QToolButton* transformHeaderForTest() const { return transformHeader_; }
    QToolButton* alignHeaderForTest() const { return alignHeader_; }
    QWidget* transformContentForTest() const { return transformContent_; }
    QWidget* alignContentForTest() const { return alignContent_; }

signals:
    void changed();
    void alignRequested(int edge);
    void distributeRequested(int edge);

private slots:
    void forgetView(QObject* view);

private:
    bool ensureSession();
    void commitSession();
    void rotateAboutCentre(double degrees);
    double rememberedAngle() const;
    QRectF sessionBox() const;
    void rememberAngle(double angle);
    void applyOp(const QString& op, const QString& label);
    void syncFields(NumericField* except = nullptr);
    void syncAlignEnablement();
    int currentAlignTo() const;

    ToolController* tools_ = nullptr;
    PictureView* view_ = nullptr;
    QString path_;
    bool sessionOwned_ = false;
    bool syncing_ = false;
    QSizeF originalSize_;
    // The layer's angle when the current session began.
    double baseAngle_ = 0.0;
    struct AngleMemo {
        const PictureView* view;
        QString path;
        int step;
        QString label;
        QRectF box;
        double angle;
    };
    std::vector<AngleMemo> angles_;

    NumericField* width_ = nullptr;
    NumericField* height_ = nullptr;
    NumericField* x_ = nullptr;
    NumericField* y_ = nullptr;
    NumericField* angle_ = nullptr;
    AngleDial* dial_ = nullptr;
    QToolButton* lock_ = nullptr;
    QToolButton* mirrorH_ = nullptr;
    QToolButton* mirrorV_ = nullptr;

    QToolButton* transformHeader_ = nullptr;
    QWidget* transformContent_ = nullptr;
    QToolButton* alignHeader_ = nullptr;
    QWidget* alignContent_ = nullptr;
    std::vector<QToolButton*> alignButtons_;
    std::vector<QToolButton*> distributeButtons_;
    QComboBox* alignTo_ = nullptr;
    QPushButton* quickSelection_ = nullptr;
    QPushButton* backgroundEraser_ = nullptr;
};

} // namespace pictura
