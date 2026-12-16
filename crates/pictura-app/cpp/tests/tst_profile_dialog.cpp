// Convert to Profile preview and commit through the colour-management bridge.

#include <QtTest/QtTest>

#include "frame.h"
#include "profile_dialog.h"
#include "command_ids.h"
#include "commands.h"

#include "api/document_bridge.h"
#include "api/paint_bridge.h"
#include "api/engine_bridge.h"

#include "qt_test_support.h"

class ProfileDialogTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void previewShowsConversion();
    void previewRepreviews();
    void previewCancelRestores();
    void commitAddsOneState();
    void grayProfileChoices();
    void grayAssignUndo();
    void grayConvertPreviewCancel();

private:
    pictura::PictureView* newFilled(const QColor& color);
    pictura::PictureView* newGray(int value);
    void closeActive() { window_->closeDocument(window_->activeDocumentIndex(), false); }

    pictura::test::ScopedStateHome stateHome_;
    std::unique_ptr<pictura::PicturaMainWindow> window_;
};

void ProfileDialogTest::initTestCase()
{
    QVERIFY(stateHome_.isValid());
    window_ = pictura::test::makeMainWindow();
    QVERIFY(window_);
}

pictura::PictureView* ProfileDialogTest::newFilled(const QColor& color)
{
    if (!window_->newDocument(QStringLiteral("Profile"), 8, 8, QStringLiteral("rgb"), 8,
                              QStringLiteral("white"))) {
        return nullptr;
    }
    pictura::PictureView* view = window_->activeView();
    view->select_all();
    pictura::edit_fill(*view, color.rgba(), -1, QStringLiteral("normal"), 100, false);
    view->deselect();
    return view;
}

pictura::PictureView* ProfileDialogTest::newGray(int value)
{
    pictura::PictureView* view = newFilled(QColor(value, value, value));
    if (view && !pictura::convert_image_mode(*view, QStringLiteral("grayscale"))) {
        return nullptr;
    }
    return view;
}

void ProfileDialogTest::previewShowsConversion()
{
    pictura::PictureView* view = newFilled(QColor(30, 120, 220));
    QVERIFY(view);
    const unsigned before = view->sample_argb(2, 2);
    const int history = view->history_count();
    QVERIFY(pictura::preview_convert_profile(*view, 1, 1, true, false, false));
    QVERIFY(view->sample_argb(2, 2) != before);
    QCOMPARE(view->history_count(), history);
    closeActive();
}

void ProfileDialogTest::previewRepreviews()
{
    pictura::PictureView* view = newFilled(QColor(30, 120, 220));
    QVERIFY(view);
    QVERIFY(pictura::preview_convert_profile(*view, 1, 1, true, false, false));
    QVERIFY(pictura::preview_convert_profile(*view, 2, 1, true, false, false));
    const unsigned preview = view->sample_argb(2, 2);
    QVERIFY(pictura::cancel_convert_preview(*view));
    QVERIFY(pictura::convert_profile_with_options(*view, 2, 1, true, false, false));
    QCOMPARE(view->sample_argb(2, 2), preview);
    closeActive();
}

void ProfileDialogTest::previewCancelRestores()
{
    pictura::PictureView* view = newFilled(QColor(30, 120, 220));
    QVERIFY(view);
    const unsigned before = view->sample_argb(2, 2);
    const int history = view->history_count();
    QVERIFY(pictura::preview_convert_profile(*view, 1, 1, true, false, false));
    QVERIFY(pictura::cancel_convert_preview(*view));
    QCOMPARE(view->sample_argb(2, 2), before);
    QCOMPARE(view->history_count(), history);
    closeActive();
}

void ProfileDialogTest::commitAddsOneState()
{
    pictura::PictureView* view = newFilled(QColor(30, 120, 220));
    QVERIFY(view);
    const int history = view->history_count();
    QVERIFY(pictura::preview_convert_profile(*view, 1, 1, true, false, false));
    const unsigned preview = view->sample_argb(2, 2);
    QVERIFY(pictura::convert_profile_with_options(*view, 1, 1, true, false, false));
    QCOMPARE(view->history_count(), history + 1);
    QCOMPARE(view->sample_argb(2, 2), preview);
    closeActive();
}

void ProfileDialogTest::grayProfileChoices()
{
    pictura::PictureView* view = newGray(128);
    QVERIFY(view);
    window_->registry()->refresh();
    for (const char* id :
         {pictura::command_ids::EditAssignProfile, pictura::command_ids::EditConvertProfile}) {
        QAction* action = window_->registry()->action(id);
        QVERIFY2(action && action->isEnabled(), id);
    }
    pictura::ProfileDialog convert(true, pictura::document_profile_name(*view), true);
    const QStringList choices = convert.choicesForTest();
    for (const QString& name : {QStringLiteral("Gray Gamma 1.8"), QStringLiteral("Gray Gamma 2.2"),
                                QStringLiteral("sGray")}) {
        QVERIFY2(choices.contains(name), qPrintable(choices.join(QStringLiteral(", "))));
    }
    QVERIFY(!choices.contains(QStringLiteral("sRGB IEC61966-2.1")));
    QVERIFY(!choices.contains(QStringLiteral("Adobe RGB (1998)")));
    QVERIFY(!choices.contains(QStringLiteral("Don't Color Manage")));
    pictura::ProfileDialog assign(false, QString(), true);
    QCOMPARE(assign.choicesForTest().value(0), QStringLiteral("Don't Color Manage"));
    QVERIFY(!assign.choicesForTest().contains(QStringLiteral("Pro Photo RGB")));
    closeActive();
}

void ProfileDialogTest::grayAssignUndo()
{
    pictura::PictureView* view = newGray(128);
    QVERIFY(view);
    const QString before = pictura::document_profile_name(*view);
    const unsigned pixel = view->sample_argb(2, 2);
    const int history = view->history_count();
    QVERIFY(pictura::assign_profile_id(*view, QStringLiteral("builtin:sgray")));
    QCOMPARE(pictura::document_profile_name(*view), QStringLiteral("sGray"));
    QCOMPARE(view->sample_argb(2, 2), pixel);
    QCOMPARE(view->history_count(), history + 1);
    QVERIFY(!pictura::assign_profile_id(*view, QStringLiteral("builtin:srgb")));
    QVERIFY(view->undo());
    QCOMPARE(pictura::document_profile_name(*view), before);
    closeActive();
}

void ProfileDialogTest::grayConvertPreviewCancel()
{
    pictura::PictureView* view = newGray(128);
    QVERIFY(view);
    const unsigned before = view->sample_argb(2, 2);
    const int history = view->history_count();
    QVERIFY(pictura::preview_convert_profile_id(
        *view, QStringLiteral("builtin:gray-gamma-1.8"), 1, true, false, false));
    QVERIFY(view->sample_argb(2, 2) != before);
    QCOMPARE(pictura::document_profile_name(*view), QStringLiteral("Gray Gamma 1.8"));
    QCOMPARE(view->history_count(), history);
    QVERIFY(pictura::cancel_convert_preview(*view));
    QCOMPARE(view->sample_argb(2, 2), before);
    QCOMPARE(view->history_count(), history);
    QVERIFY(pictura::convert_profile_id_with_options(
        *view, QStringLiteral("builtin:gray-gamma-1.8"), 1, true, false, false));
    QCOMPARE(view->history_count(), history + 1);
    QVERIFY(view->sample_argb(2, 2) != before);
    closeActive();
}

PICTURA_QT_TEST_MAIN(ProfileDialogTest)
#include "tst_profile_dialog.moc"
