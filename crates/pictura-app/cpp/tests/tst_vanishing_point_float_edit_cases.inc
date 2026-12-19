namespace {

void prepareFloatingSelection(VanishingPointDialog& dialog)
{
    makePlane(&dialog, kSquare);
    clipColour(40, 30, Qt::red);
    QVERIFY(dialog.paste());
    QTRY_VERIFY_WITH_TIMEOUT(!dialog.canvas()->planesPendingForTest()
                                 && !dialog.canvas()->previewPending(), 10000);
    QVERIFY(pictura::vp_has_float());
}

} // namespace

void VanishingPointRetouchTest::stagedFloatToolSwitchKeepsUndo()
{
    auto dialog = showDialog();
    QVERIFY(dialog);
    prepareFloatingSelection(*dialog);
    auto* view = window_->activeView();
    auto* canvas = dialog->canvas();
    QVERIFY(view);
    const QImage original = view->image();
    const QImage floatPreview = canvas->previewImage();
    const int history = view->history_count();
    pictura::filter_preview_hold_for_test(*view, true);
    const auto id = pictura::filter_preview_hold_id_for_test(*view);
    pictura::test::WorkerWatchdog watchdog([id] {
        pictura::filter_preview_release_from_any_thread_for_test(id);
    });

    dialog->selectTool(VanishingPointDialog::Brush);
    QTRY_VERIFY_WITH_TIMEOUT(pictura::filter_preview_checkpoint_reached(*view), 10000);
    QVERIFY(!dialog->sessionReady());
    QCOMPARE(canvas->mode(), VpCanvas::Mode::Marquee);
    QCOMPARE(canvas->previewImage(), floatPreview);
    pictura::filter_preview_hold_for_test(*view, false);
    QTRY_VERIFY_WITH_TIMEOUT(dialog->sessionReady() && !canvas->planesPendingForTest()
                                 && !canvas->previewPending(), 10000);
    watchdog.stop();
    QVERIFY(!watchdog.fired());
    QCOMPARE(canvas->mode(), VpCanvas::Mode::Brush);
    QVERIFY(!pictura::vp_has_float());
    QCOMPARE(at(canvas->previewImage(), 200, 150), QColor(Qt::red));

    QTest::keyClick(dialog.get(), Qt::Key_Z, Qt::ControlModifier);
    QTRY_VERIFY_WITH_TIMEOUT(pictura::vp_has_float(), 10000);
    QTest::keyClick(dialog.get(), Qt::Key_Z, Qt::ControlModifier | Qt::ShiftModifier);
    QTRY_VERIFY_WITH_TIMEOUT(!pictura::vp_has_float() && !canvas->previewPending(), 10000);
    QCOMPARE(at(canvas->previewImage(), 200, 150), QColor(Qt::red));
    dialog->reject();
    QCOMPARE(view->image(), original);
    QCOMPARE(view->history_count(), history);
    QVERIFY(window_->closeActiveDocument(false));
}

void VanishingPointRetouchTest::stagedFloatImplicitEdits_data()
{
    QTest::addColumn<QString>("action");
    for (const char* name : {"deselect", "paste", "outside", "alt", "brush", "stamp"}) {
        QTest::newRow(name) << QString::fromLatin1(name);
    }
}

void VanishingPointRetouchTest::stagedFloatImplicitEdits()
{
    QFETCH(QString, action);
    auto dialog = showDialog();
    QVERIFY(dialog);
    prepareFloatingSelection(*dialog);
    auto* canvas = dialog->canvas();
    auto* view = window_->activeView();
    QVERIFY(view);
    const QImage original = view->image();
    const int history = view->history_count();
    const bool brush = action == QStringLiteral("brush");
    const bool stamp = action == QStringLiteral("stamp");
    if (brush || stamp) {
        dialog->selectTool(brush ? VanishingPointDialog::Brush : VanishingPointDialog::Stamp);
        QTRY_VERIFY_WITH_TIMEOUT(dialog->sessionReady() && !canvas->previewPending(), 10000);
        QTest::keyClick(dialog.get(), Qt::Key_Z, Qt::ControlModifier);
        QTRY_VERIFY_WITH_TIMEOUT(pictura::vp_has_float() && !canvas->previewPending()
                                     && !canvas->planesPendingForTest(), 10000);
        if (stamp) { QVERIFY(pictura::vp_stamp_source(200, 150)); }
        if (brush) { dialog->options()->setColour(Qt::blue); }
    }

    pictura::filter_preview_hold_for_test(*view, true);
    const auto id = pictura::filter_preview_hold_id_for_test(*view);
    pictura::test::WorkerWatchdog watchdog([id] {
        pictura::filter_preview_release_from_any_thread_for_test(id);
    });
    if (action == QStringLiteral("deselect")) {
        QTest::keyClick(dialog.get(), Qt::Key_D, Qt::ControlModifier);
    } else if (action == QStringLiteral("paste")) {
        clipColour(30, 20, Qt::blue);
        QVERIFY(dialog->paste());
    } else if (action == QStringLiteral("outside")) {
        drag(canvas, QPointF(130, 100), QPointF(160, 120));
    } else if (action == QStringLiteral("alt")) {
        drag(canvas, QPointF(200, 150), QPointF(262, 185), Qt::AltModifier);
    } else {
        const QString diameterId = brush ? QStringLiteral("vpBrushDiameter") : QStringLiteral("vpStampDiameter");
        auto* diameter = dialog->findChild<QSpinBox*>(diameterId);
        QVERIFY(diameter);
        diameter->setValue(12);
        drag(canvas, QPointF(230, 205), QPointF(255, 205));
    }

    QTRY_VERIFY_WITH_TIMEOUT(pictura::filter_preview_checkpoint_reached(*view), 10000);
    QVERIFY(!dialog->sessionReady());
    pictura::filter_preview_hold_for_test(*view, false);
    QTRY_VERIFY_WITH_TIMEOUT(dialog->sessionReady() && !canvas->planesPendingForTest()
                                 && !canvas->previewPending(), 10000);
    watchdog.stop();
    QVERIFY(!watchdog.fired());
    QCOMPARE(pictura::vp_has_float(), action == QStringLiteral("paste") || action == QStringLiteral("alt"));
    QCOMPARE(pictura::vp_has_marquee(), action == QStringLiteral("outside"));
    QCOMPARE(at(canvas->previewImage(), 200, 150),
             QColor(action == QStringLiteral("paste") ? Qt::blue : Qt::red));
    if (action == QStringLiteral("alt")) {
        QCOMPARE(at(canvas->previewImage(), 262, 185), QColor(Qt::red));
    }
    if (brush || stamp) {
        QCOMPARE(at(canvas->previewImage(), 230, 205), QColor(brush ? Qt::blue : Qt::red));
    }

    QTest::keyClick(dialog.get(), Qt::Key_Z, Qt::ControlModifier);
    QTRY_VERIFY_WITH_TIMEOUT(!canvas->previewPending() && !canvas->planesPendingForTest(), 10000);
    if (action == QStringLiteral("alt")) {
        QVERIFY(pictura::vp_has_float());
        QCOMPARE(at(canvas->previewImage(), 262, 185), QColor(Qt::white));
    } else if (action != QStringLiteral("deselect")) {
        QVERIFY(!pictura::vp_has_float());
        if (brush || stamp) {
            QCOMPARE(at(canvas->previewImage(), 230, 205), QColor(Qt::white));
        }
    }
    if (action != QStringLiteral("deselect")) {
        QTest::keyClick(dialog.get(), Qt::Key_Z, Qt::ControlModifier);
        QTRY_VERIFY_WITH_TIMEOUT(!canvas->previewPending() && !canvas->planesPendingForTest(), 10000);
    }
    QVERIFY(pictura::vp_has_float());
    QCOMPARE(at(canvas->previewImage(), 200, 150), QColor(Qt::red));
    dialog->reject();
    QCOMPARE(view->image(), original);
    QCOMPARE(view->history_count(), history);
    QVERIFY(window_->closeActiveDocument(false));
}

void VanishingPointRetouchTest::stagedFloatInputResetsAtRelease()
{
    auto dialog = showDialog();
    QVERIFY(dialog);
    prepareFloatingSelection(*dialog);
    auto* view = window_->activeView();
    QVERIFY(view);
    auto* canvas = dialog->canvas();
    canvas->setZoom(1.0);
    QTest::keyPress(canvas, Qt::Key_X);
    QCOMPARE(canvas->zoom(), 2.0);

    pictura::filter_preview_hold_for_test(*view, true);
    const auto id = pictura::filter_preview_hold_id_for_test(*view);
    pictura::test::WorkerWatchdog watchdog([id] {
        pictura::filter_preview_release_from_any_thread_for_test(id);
    });
    const QPointF target(262, 185);
    drag(canvas, QPointF(200, 150), target, Qt::AltModifier);
    QTRY_VERIFY_WITH_TIMEOUT(pictura::filter_preview_checkpoint_reached(*view), 10000);

    QTest::keyRelease(canvas, Qt::Key_X);
    QCOMPARE(canvas->zoom(), 2.0);
    const auto queued = canvas->deferredFloatInputsForTest();
    QVERIFY(queued > 1);
    sendMouse(canvas, QEvent::MouseMove, canvas->toWidget(target + QPointF(15, 5)),
              Qt::NoButton, Qt::NoButton);
    QCOMPARE(canvas->deferredFloatInputsForTest(), queued);

    pictura::filter_preview_hold_for_test(*view, false);
    QTRY_VERIFY_WITH_TIMEOUT(dialog->sessionReady() && !canvas->planesPendingForTest()
                                 && !canvas->previewPending(), 10000);
    watchdog.stop();
    QVERIFY(!watchdog.fired());
    QCOMPARE(canvas->zoom(), 1.0);
    QCOMPARE(canvas->deferredFloatInputsForTest(), qsizetype(0));
    QCOMPARE(at(canvas->previewImage(), 262, 185), QColor(Qt::red));
    QTest::keyPress(canvas, Qt::Key_X);
    QCOMPARE(canvas->zoom(), 2.0);
    QTest::keyRelease(canvas, Qt::Key_X);
    QCOMPARE(canvas->zoom(), 1.0);

    dialog->reject();
    QVERIFY(window_->closeActiveDocument(false));
}

void VanishingPointRetouchTest::stagedFloatCancelAndStaleResults()
{
    for (bool invalidate : {false, true}) {
        auto dialog = showDialog();
        QVERIFY(dialog);
        prepareFloatingSelection(*dialog);
        auto* view = window_->activeView();
        QVERIFY(view);
        auto* canvas = dialog->canvas();
        canvas->setZoom(1.0);
        QTest::keyPress(canvas, Qt::Key_X);
        QCOMPARE(canvas->zoom(), 2.0);
        const QImage original = view->image();
        int expectedHistory = view->history_count();
        bool expectedDirty = view->is_dirty();
        QByteArray expectedSelection = pictura::test::profileSelectionBytes(*view);
        pictura::filter_preview_hold_for_test(*view, true);
        const auto id = pictura::filter_preview_hold_id_for_test(*view);
        pictura::test::WorkerWatchdog watchdog([id] {
            pictura::filter_preview_release_from_any_thread_for_test(id);
        });

        dialog->selectTool(VanishingPointDialog::Brush);
        QTRY_VERIFY_WITH_TIMEOUT(pictura::filter_preview_checkpoint_reached(*view), 10000);
        QVERIFY(!dialog->sessionReady());
        QTest::keyRelease(canvas, Qt::Key_X);
        QCOMPARE(canvas->zoom(), 2.0);
        if (invalidate) {
            QVERIFY(view->select_rect(5, 6, 40, 50, QStringLiteral("new"), 0));
            QCOMPARE(view->history_count(), expectedHistory + 1);
            QCOMPARE(view->history_label(view->history_index()), QStringLiteral("Selection"));
            expectedHistory = view->history_count();
            expectedDirty = view->is_dirty();
            const QByteArray selection = pictura::test::profileSelectionBytes(*view);
            QVERIFY(selection != expectedSelection);
            expectedSelection = selection;
        } else {
            QTest::keyClick(dialog.get(), Qt::Key_Escape);
        }
        pictura::filter_preview_hold_for_test(*view, false);
        QTRY_VERIFY_WITH_TIMEOUT(!dialog->isVisible() && pictura::vp_lifecycle_reap(), 10000);
        watchdog.stop();
        QVERIFY(!watchdog.fired());
        QCOMPARE(dialog->result(), int(QDialog::Rejected));
        QCOMPARE(canvas->zoom(), 1.0);
        QCOMPARE(canvas->deferredFloatInputsForTest(), qsizetype(0));
        QVERIFY(dialog->committed().isEmpty());
        QCOMPARE(view->image(), original);
        QCOMPARE(view->history_count(), expectedHistory);
        QCOMPARE(view->is_dirty(), expectedDirty);
        QCOMPARE(pictura::test::profileSelectionBytes(*view), expectedSelection);
        VanishingPointDialog replacement(view, QStringLiteral("Replacement"));
        replacement.show();
        QTRY_VERIFY_WITH_TIMEOUT(replacement.sessionReady(), 10000);
        QVERIFY(!pictura::vp_has_float());
        QCOMPARE(pictura::vp_plane_count(), 0);
        replacement.reject();
        QVERIFY(window_->closeActiveDocument(false));
    }
}
