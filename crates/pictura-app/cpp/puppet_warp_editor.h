#pragma once

#include <QtCore/QObject>
#include <QtCore/QPointF>
#include <QtCore/QString>
#include <memory>

class QWidget;
namespace pictura {
class PictureView;
class ImageView;
class PuppetWarpEditor : public QObject {
public:
    explicit PuppetWarpEditor(QObject* parent = nullptr);
    ~PuppetWarpEditor() override;
    QWidget* buildOptions(QWidget* parent);
    bool begin(PictureView* view, ImageView* canvas);
    void end();
    bool active() const;
    bool current() const;
    bool commit();
    bool seed(const QString& params);
    // Whether the solved mesh deforms its target, and its Action params.
    bool changed() const;
    QString recorded() const;
    void press(QPointF document, Qt::KeyboardModifiers modifiers);
    void move(QPointF document);
    void release(QPointF document);
    void modifiers(Qt::KeyboardModifiers modifiers);
    void focusLost();
protected:
    bool eventFilter(QObject* watched, QEvent* event) override;
private:
    struct State;
    std::unique_ptr<State> state_;
};
}
