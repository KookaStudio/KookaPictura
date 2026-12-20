#pragma once

#include <QtCore/QByteArray>
#include <QtCore/QList>
#include <QtCore/QPointF>
#include <QtCore/QString>

namespace pictura {

struct AcrRawSpot {
    double x = 0.5;
    double y = 0.5;
    double radius = 0.03;
    int mode = 0; // 0 heal, 1 clone
};

struct AcrRawRedEye {
    double x = 0.0;
    double y = 0.0;
    double width = 0.0;
    double height = 0.0;
    double pupil = 50.0;
    double darken = 50.0;
};

struct AcrRawLocalEffects {
    double exposure = 0.0;
    double contrast = 0.0;
    double highlights = 0.0;
    double shadows = 0.0;
    double saturation = 0.0;
    double temperature = 0.0;
    double tint = 0.0;
    double clarity = 0.0;

    bool isNeutral() const;
};

struct AcrRawLocal {
    int kind = 0; // 0 brush, 1 graduated, 2 radial
    QList<QPointF> points; // normalized 0..1
    double radius = 0.05;
    double feather = 0.5;
    AcrRawLocalEffects effects;
};

// C++ mirror of pictura_core::RawTools: serialized as the `PkOp` settings
// value and applied by the Rust stages and document geometry.
struct AcrToolState {
    int rotation = 0;
    bool hasCrop = false;
    double cropX = 0.0;
    double cropY = 0.0;
    double cropWidth = 1.0;
    double cropHeight = 1.0;
    double cropAngle = 0.0;
    QList<AcrRawSpot> spots;
    QList<AcrRawRedEye> redEyes;
    QList<AcrRawLocal> locals;

    bool isEmpty() const;
    bool hasGeometry() const;
    void clearGeometry();
    void setCrop(double x, double y, double width, double height);
    void clearCrop();
    QString encode() const;
    static AcrToolState decode(const QByteArray& text);
};

} // namespace pictura
