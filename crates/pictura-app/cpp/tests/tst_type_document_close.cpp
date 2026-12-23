// Closing a document while new type is being set (#1980): the close commits
// the text before it checks for unsaved changes, and a commit made while the
// canvas is unbinding never re-enters the binding.

#include <QtTest/QtTest>

#include "api/type_api.h"
#include "dialogs.h"
#include "document_registry.h"
#include "fonts.h"
#include "frame.h"
#include "selftest_paint_fixture.h"

#include "qt_test_support.h"

namespace {

using paint_fixture::Fixture;

QImage seed()
{
    QImage image(200, 160, QImage::Format_RGB32);
    image.fill(Qt::white);
    return image;
}

int typeLayers(const Fixture& f)
{
    int count = 0;
    for (int i = 0; i < f.view->layer_count(); ++i) {
        if (pictura::type_api::readLayer(*f.view, QString::number(i)).isType) {
            ++count;
        }
    }
    return count;
}

bool hasTypeLayer(const Fixture& f, const QString& text)
{
    for (int i = 0; i < f.view->layer_count(); ++i) {
        const auto layer = pictura::type_api::readLayer(*f.view, QString::number(i));
        if (layer.isType && layer.spec.text == text) {
            return true;
        }
    }
    return false;
}

bool textActive(const Fixture& f)
{
    const pictura::TextSession* session = f.tools->textSession();
    return session && session->textActive();
}

} // namespace

class TypeDocumentCloseTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void closeOnlyDocumentMidEdit();
    void cancelKeepsCommittedText();
    void closingOtherDocumentKeepsSession();
    void removeMidEditDoesNotCrash();
    void tabSwitchMidEditCommitsOnce();

private:
    // Click with Horizontal Type and type `text` without committing it.
    void startTyping(Fixture& f, const QString& text);

    pictura::test::ScopedStateHome stateHome_;
    std::unique_ptr<pictura::PicturaMainWindow> window_;
};

void TypeDocumentCloseTest::initTestCase()
{
    pictura::registerBundledFonts();
    QVERIFY(stateHome_.isValid());
    pictura::setUnsavedPromptInteractive(false);
    window_ = pictura::test::makeMainWindow();
    QVERIFY(window_ != nullptr);
}

void TypeDocumentCloseTest::init()
{
    pictura::setNonInteractiveUnsavedChoice(pictura::UnsavedChoice::Discard);
    window_->show();
    QVERIFY(QTest::qWaitForWindowExposed(window_.get()));
    window_->activateWindow();
    QCoreApplication::processEvents();
    QCOMPARE(window_->documentCount(), 0);
}

void TypeDocumentCloseTest::startTyping(Fixture& f, const QString& text)
{
    window_->setActiveTool(pictura::ToolId::HorizontalType);
    auto group = f.tools->optionsFor<pictura::TypeGroup>(pictura::ToolId::HorizontalType);
    pictura::TypeOptions o = group->get();
    o.size = 30.0;
    group->set(o);
    f.drag({QPointF(10, 60)});
    QTest::keyClicks(f.canvas, text);
    QVERIFY(textActive(f));
}

void TypeDocumentCloseTest::closeOnlyDocumentMidEdit()
{
    Fixture f(*window_, seed(), QStringLiteral("tedc_close_only"));
    QVERIFY(f.ok());
    QCOMPARE(window_->documentCount(), 1);
    QVERIFY(!window_->isDocumentDirty(f.doc));
    startTyping(f, QStringLiteral("Close"));

    const int prompts = pictura::nonInteractiveUnsavedPromptCount();
    QVERIFY(window_->closeDocument(f.doc, true));
    QCoreApplication::processEvents();
    QCOMPARE(pictura::nonInteractiveUnsavedPromptCount(), prompts + 1);
    QCOMPARE(window_->documentCount(), 0);
}

void TypeDocumentCloseTest::cancelKeepsCommittedText()
{
    Fixture f(*window_, seed(), QStringLiteral("tedc_cancel"));
    QVERIFY(f.ok());
    startTyping(f, QStringLiteral("Cancel"));

    pictura::setNonInteractiveUnsavedChoice(pictura::UnsavedChoice::Cancel);
    QVERIFY(!window_->closeDocument(f.doc, true));
    QCoreApplication::processEvents();
    QCOMPARE(window_->documentCount(), 1);
    QVERIFY(!textActive(f));
    QVERIFY(hasTypeLayer(f, QStringLiteral("Cancel")));
}

void TypeDocumentCloseTest::closingOtherDocumentKeepsSession()
{
    Fixture other(*window_, seed(), QStringLiteral("tedc_other"));
    QVERIFY(other.ok());
    Fixture f(*window_, seed(), QStringLiteral("tedc_other_active"));
    QVERIFY(f.ok());
    QCOMPARE(window_->activeView(), f.view);
    const int before = typeLayers(f);
    startTyping(f, QStringLiteral("Stay"));

    QVERIFY(window_->closeDocument(other.doc, true));
    QCoreApplication::processEvents();
    QCOMPARE(window_->documentCount(), 1);
    QVERIFY(textActive(f));
    QCOMPARE(typeLayers(f), before);
}

void TypeDocumentCloseTest::removeMidEditDoesNotCrash()
{
    Fixture f(*window_, seed(), QStringLiteral("tedc_remove"));
    QVERIFY(f.ok());
    startTyping(f, QStringLiteral("Remove"));

    // The registry removal alone, as in the issue's stack: unbinding the
    // canvas commits the text, and the commit refreshes the frame.
    window_->documentRegistry()->removeDocument(f.doc);
    QCoreApplication::processEvents();
    QCOMPARE(window_->documentCount(), 0);
    QVERIFY(!f.tools->canvas());
}

void TypeDocumentCloseTest::tabSwitchMidEditCommitsOnce()
{
    Fixture first(*window_, seed(), QStringLiteral("tedc_switch_first"));
    QVERIFY(first.ok());
    Fixture second(*window_, seed(), QStringLiteral("tedc_switch_second"));
    QVERIFY(second.ok());
    const int secondLayers = typeLayers(second);
    const int secondHistory = second.view->history_index();
    startTyping(second, QStringLiteral("Away"));

    window_->setActiveDocumentIndex(first.doc);
    QCoreApplication::processEvents();
    QCOMPARE(window_->activeView(), first.view);
    QCOMPARE(typeLayers(second), secondLayers + 1);
    QCOMPARE(second.view->history_index(), secondHistory + 1);
    QVERIFY(hasTypeLayer(second, QStringLiteral("Away")));

    const int firstLayers = typeLayers(first);
    startTyping(first, QStringLiteral("Here"));
    QTest::keyClick(first.canvas, Qt::Key_Return, Qt::ControlModifier);
    QCoreApplication::processEvents();
    QCOMPARE(typeLayers(first), firstLayers + 1);
}

PICTURA_QT_TEST_MAIN(TypeDocumentCloseTest)
#include "tst_type_document_close.moc"
