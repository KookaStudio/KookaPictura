#include "selftest.h"

#include "api/view_bridge.h"
#include "frame.h"

#include <QtCore/QSet>
#include <QtCore/QTimer>

int runSelfTest(QApplication& app, bool headless, const QString& psdPath,
                pictura::PicturaMainWindow& frame, pictura::PictureView* view,
                QImage image, bool documentMode, int gpu)
{
    pictura::selftest::SelfTestRun run(frame);
    ST_BEGIN("platform_headless");
    if (headless && qApp->platformName() != QStringLiteral("offscreen")) {
        ST_FAIL(pictura::selftest_codes::kCode152, "headless platform is %s, expected offscreen",
                qPrintable(qApp->platformName()));
    }
    ST_PASS("offscreen");
    ST_BEGIN("null_image");
    if (!view || image.isNull()) {
        ST_FAIL(pictura::selftest_codes::kCode002, "null image");
    }
    ST_PASS("image present");
    ST_BEGIN("gpu_blank");
    if (gpu == 2) {
        ST_FAIL(pictura::selftest_codes::kCode004, "GPU render was blank");
    }
    ST_PASS("gpu=%d", gpu);
    if (!documentMode) {
        // E1: the scratch document is plain white and its first present must
        // be pure white across every pixel. The GPU smoke probe above must
        // not leak its gradient into the document's display image.
        ST_BEGIN("fresh_white");
        bool freshWhite = true;
        for (int y = 0; y < image.height() && freshWhite; ++y) {
            for (int x = 0; x < image.width(); ++x) {
                if (image.pixel(x, y) != 0xFFFFFFFFu) {
                    freshWhite = false;
                    break;
                }
            }
        }
        if (!freshWhite) {
            ST_FAIL(pictura::selftest_codes::kCode005, "fresh document not white");
        }
        ST_PASS("fresh_white=1");
    }
    if (!documentMode && !psdPath.isEmpty()) {
        const int scratchDocument = frame.activeDocumentIndex();
        documentMode = frame.openPath(psdPath);
        if (documentMode && scratchDocument >= 0) frame.closeDocument(scratchDocument, false);
        view = frame.activeView(); image = view ? view->image() : QImage();
    }
    std::fprintf(stderr, "pictura self-test: image=%dx%d codec_loaded=%d gpu=%d\n", image.width(), image.height(), documentMode ? 1 : 0, gpu);
    std::fflush(stderr);
    if (documentMode || !psdPath.isEmpty()) {
        // two_layers.psd is an 8x8 layer stack: a red top-left quadrant and
        // a blue bottom-right quadrant; the other quadrants are uncovered.
        QSet<QRgb> seen;
        for (int y = 0; y < image.height(); ++y) {
            for (int x = 0; x < image.width(); ++x) {
                seen.insert(image.pixel(x, y));
            }
        }
        ST_BEGIN("layered_distinct");
        if (!documentMode || seen.size() < 2) {
            ST_FAIL(pictura::selftest_codes::kCode006, "blank composition");
        }
        ST_PASS("layered distinct=%d", int(seen.size()));
        if (image.width() >= 8 && image.height() >= 8) {
            const QRgb tl = image.pixel(2, 2);
            const QRgb br = image.pixel(6, 6);
            const QRgb tr = image.pixel(6, 2);
            const QRgb bl = image.pixel(2, 6);
            ST_BEGIN("tl");
            const bool red = qRed(tl) > 200 && qGreen(tl) < 60 && qBlue(tl) < 60
                             && qAlpha(tl) == 255;
            const bool blue = qBlue(br) > 200 && qRed(br) < 60 && qGreen(br) < 60
                              && qAlpha(br) == 255;
            if (!red || !blue) {
                ST_FAIL(pictura::selftest_codes::kCode007, "composited quadrants wrong");
            }
            // Uncovered quadrants must be transparent: this proves the layer
            // stack was composited, not the opaque embedded PSD composite.
            if (qAlpha(tr) != 0 || qAlpha(bl) != 0) {
                ST_FAIL(pictura::selftest_codes::kCode008, "layer stack not composited");
            }
            ST_PASS("tl=(%d,%d,%d,a%d) br=(%d,%d,%d,a%d) "
                         "tr_a=%d bl_a=%d", qRed(tl),
                         qGreen(tl),
                         qBlue(tl),
                         qAlpha(tl),
                         qRed(br),
                         qGreen(br),
                         qBlue(br),
                         qAlpha(br),
                         qAlpha(tr),
                         qAlpha(bl));
        }
    }
    QTimer::singleShot(0, &app, &QCoreApplication::quit);
    ST_FINISH();
}
