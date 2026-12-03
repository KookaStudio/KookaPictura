namespace {

QStringList correctionItems(const AdaptiveWideAngleDialog& dialog)
{
    auto* combo = dialog.findChild<QComboBox*>(QStringLiteral("awaCorrection"));
    QStringList items;
    for (int i = 0; i < combo->count(); ++i) {
        items << combo->itemText(i);
    }
    return items;
}

// The angle of line `index`'s output chord, degrees, from the canvas's
// rotation handles (which sit on it).
double chordDegrees(AwaCanvas* canvas, int index)
{
    const QList<QPointF> handles = canvas->rotationHandles(index);
    if (handles.size() != 2) {
        return std::nan("");
    }
    const QPointF d = handles.at(1) - handles.at(0);
    return std::atan2(d.y(), d.x()) * 180.0 / M_PI;
}

// Drag rotation handle `handle` of the selected line so it points `degrees`
// from the chord's middle.
void dragRotation(AwaCanvas* canvas, int index, int handle, double degrees)
{
    const QList<QPointF> handles = canvas->rotationHandles(index);
    const QPointF middle = (handles.at(0) + handles.at(1)) / 2.0;
    const QPointF from = handles.at(handle);
    const double radius = std::hypot(from.x() - middle.x(), from.y() - middle.y());
    const double turn = degrees * M_PI / 180.0 + (handle == 0 ? M_PI : 0.0);
    const QPointF to = middle + QPointF(std::cos(turn), std::sin(turn)) * radius;
    drag(canvas, from, to);
}

int countColor(const QImage& image, const QColor& color)
{
    const QImage rgb = image.convertToFormat(QImage::Format_RGB32);
    int n = 0;
    for (int y = 0; y < rgb.height(); ++y) {
        for (int x = 0; x < rgb.width(); ++x) {
            n += rgb.pixel(x, y) == color.rgb();
        }
    }
    return n;
}

} // namespace

void AdaptiveWideAngleTest::autoOpensOnAMatchingProfile()
{
    const QString fixture = metadataFixture();
    if (fixture.isEmpty()) {
        QSKIP("metadata.psd fixture not found");
    }
    QVERIFY(window_->openDocumentAtPath(fixture));
    {
        auto dialog = showDialog(QStringLiteral("metadata.psd"));
        QVERIFY(dialog && dialog->ready());
        // The bundled synthetic ACME profile matches the fixture's EXIF.
        QCOMPARE(correctionItems(*dialog),
                 QStringList({QStringLiteral("Auto"), QStringLiteral("Fisheye"),
                              QStringLiteral("Perspective"), QStringLiteral("Full Spherical")}));
        QCOMPARE(dialog->correctionCode(), 3);
        auto* focal = dialog->findChild<QDoubleSpinBox*>(QStringLiteral("awaFocal"));
        auto* crop = dialog->findChild<QDoubleSpinBox*>(QStringLiteral("awaCrop"));
        auto* asShot = dialog->findChild<QCheckBox*>(QStringLiteral("awaAsShot"));
        QVERIFY(!focal->isVisibleTo(dialog.get()));
        QVERIFY(!crop->isVisibleTo(dialog.get()));
        QVERIFY(!asShot->isVisibleTo(dialog.get()));
        auto* correction = dialog->findChild<QComboBox*>(QStringLiteral("awaCorrection"));
        correction->setCurrentIndex(correction->findData(1));
        QCOMPARE(dialog->correctionCode(), 1);
        QVERIFY(focal->isVisibleTo(dialog.get()));
        QVERIFY(crop->isVisibleTo(dialog.get()));
        QVERIFY(asShot->isVisibleTo(dialog.get()));
        dialog->reject();
    }
    QVERIFY(window_->closeActiveDocument(false));
}

void AdaptiveWideAngleTest::autoCommitsItsProfile()
{
    const QString fixture = metadataFixture();
    if (fixture.isEmpty()) {
        QSKIP("metadata.psd fixture not found");
    }
    QVERIFY(window_->openDocumentAtPath(fixture));
    QList<double> values;
    {
        auto dialog = showDialog(QStringLiteral("metadata.psd"));
        QVERIFY(dialog && dialog->ready());
        QCOMPARE(dialog->correctionCode(), 3);
        dialog->accept();
        values = dialog->committed();
    }
    QCOMPARE(values.size(), 14);
    QCOMPARE(values.at(0), 3.0);
    QVERIFY(values.at(7) != 0.0);
    // The profile's k1 is the r² term.
    QVERIFY2(std::abs(values.at(9) + 0.08) < 1e-9, qPrintable(QString::number(values.at(9))));
    {
        auto dialog = showDialog(QStringLiteral("metadata.psd"));
        QVERIFY(dialog);
        dialog->findChild<QComboBox*>(QStringLiteral("awaCorrection"))->setCurrentIndex(
            dialog->findChild<QComboBox*>(QStringLiteral("awaCorrection"))->findData(0));
        QVERIFY(dialog->load(values));
        QCOMPARE(dialog->correctionCode(), 3);
        dialog->reject();
    }
    QVERIFY(window_->closeActiveDocument(false));
}

void AdaptiveWideAngleTest::viewportAcceptWaitsForPublication()
{
    auto dialog = std::make_unique<AdaptiveWideAngleDialog>(
        window_->activeView(), QStringLiteral("lens.png"));
    QVERIFY(dialog->ready());
    WorkspaceHold hold(pictura::awa_worker_hold_for_test(1));
    QVERIFY(hold.id != 0);
    dialog->show();
    QTRY_VERIFY_WITH_TIMEOUT(pictura::awa_worker_hold_reached_for_test(hold.id), 10000);
    QVERIFY(dialog->canvas()->viewPending());
    dialog->accept();
    QVERIFY(dialog->isVisible());
    QVERIFY(dialog->committed().isEmpty());
    pictura::awa_worker_hold_release_for_test(hold.id);
    QTRY_VERIFY_WITH_TIMEOUT(!dialog->isVisible(), 10000);
    QCOMPARE(dialog->committed().size(), 14);
    hold.watchdog.stop();
    QVERIFY(!hold.watchdog.fired());
}

void AdaptiveWideAngleTest::rotationHandleFixesTheAngle()
{
    auto dialog = showDialog();
    QVERIFY(dialog);
    AwaCanvas* canvas = dialog->canvas();
    // Perspective keeps the chord near where it was drawn.
    auto* correction = dialog->findChild<QComboBox*>(QStringLiteral("awaCorrection"));
    correction->setCurrentIndex(correction->findData(1));
    drag(canvas, QPointF(60, 100), QPointF(240, 110));
    QCOMPARE(pictura::awa_constraint_count(), 1);
    QCOMPARE(canvas->selected(), 0);
    QCOMPARE(canvas->rotationHandles(0).size(), 2);
    const double target = chordDegrees(canvas, 0) + 30.0;
    dragRotation(canvas, 0, 1, target);
    QCOMPARE(pictura::awa_constraint_state(0), 3);
    QCOMPARE(canvas->constraintColor(0), QColor(0, 255, 0));
    const double got = chordDegrees(canvas, 0);
    QVERIFY2(std::abs(got - target) < 2.0,
             qPrintable(QStringLiteral("%1 vs %2").arg(got).arg(target)));
    dialog->reject();
}

void AdaptiveWideAngleTest::sDragSnapsToAxis()
{
    auto dialog = showDialog();
    QVERIFY(dialog);
    AwaCanvas* canvas = dialog->canvas();
    auto* correction = dialog->findChild<QComboBox*>(QStringLiteral("awaCorrection"));
    correction->setCurrentIndex(correction->findData(1));
    drag(canvas, QPointF(100, 60), QPointF(200, 140));
    QCOMPARE(canvas->selected(), 0);
    canvas->setFocus();
    QTest::keyPress(canvas, Qt::Key_S);
    dragRotation(canvas, 0, 0, 80.0);
    QTest::keyRelease(canvas, Qt::Key_S);
    QCOMPARE(pictura::awa_constraint_state(0), 2);
    QCOMPARE(canvas->constraintColor(0), QColor(255, 0, 255));
    dialog->reject();
}

void AdaptiveWideAngleTest::saveAndLoadConstraints()
{
    auto dialog = showDialog();
    QVERIFY(dialog);
    auto* flyout = dialog->findChild<QToolButton*>(QStringLiteral("awaFlyout"));
    QVERIFY(flyout && flyout->menu());
    QVERIFY(flyout->menu()->findChild<QAction*>(QStringLiteral("awaSaveConstraints")));
    QVERIFY(flyout->menu()->findChild<QAction*>(QStringLiteral("awaLoadConstraints")));
    AwaCanvas* canvas = dialog->canvas();
    drag(canvas, QPointF(60, 60), QPointF(240, 65), Qt::ShiftModifier);
    dialog->selectTool(AdaptiveWideAngleDialog::Polygon);
    for (const QPointF& p : {QPointF(80, 90), QPointF(220, 90), QPointF(220, 170), QPointF(80, 170),
                             QPointF(80, 90)}) {
        click(canvas, p);
    }
    QCOMPARE(pictura::awa_constraint_count(), 2);
    const QString file = dir_.filePath(QStringLiteral("set.pwac"));
    QVERIFY(dialog->saveConstraintsTo(file));
    QVERIFY(pictura::awa_remove(1) && pictura::awa_remove(0));
    canvas->refreshAll();
    QTRY_COMPARE_WITH_TIMEOUT(pictura::awa_constraint_count(), 0, 10000);
    QVERIFY(dialog->loadConstraintsFrom(file));
    QTRY_COMPARE_WITH_TIMEOUT(pictura::awa_constraint_count(), 2, 10000);
    QCOMPARE(pictura::awa_constraint_state(0), 1);
    QVERIFY(!pictura::awa_constraint_polygon(0));
    QVERIFY(pictura::awa_constraint_polygon(1));
    const QString bad = dir_.filePath(QStringLiteral("bad.pwac"));
    {
        QFile out(bad);
        QVERIFY(out.open(QIODevice::WriteOnly));
        out.write("# Pictura Adaptive Wide Angle constraints 1\nline sideways 0 0 1 1\n");
    }
    QVERIFY(!dialog->loadConstraintsFrom(bad));
    QCOMPARE(pictura::awa_constraint_count(), 2);
    dialog->reject();
}

void AdaptiveWideAngleTest::flyoutUsesTheAppFileDialogs()
{
    auto dialog = showDialog();
    QVERIFY(dialog);
    drag(dialog->canvas(), QPointF(60, 60), QPointF(240, 65), Qt::ShiftModifier);
    QCOMPARE(pictura::awa_constraint_count(), 1);
    QMenu* menu = dialog->findChild<QToolButton*>(QStringLiteral("awaFlyout"))->menu();
    // The name has no suffix: Save adds .pwac.
    const QString base = dir_.filePath(QStringLiteral("flyout"));
    QStringList offered;
    const auto answer = [&](QWidget*, const QString&, const QString&, const QStringList& filters,
                            QString*) {
        offered = filters;
        return base;
    };
    pictura::setSaveFileNameProviderForTest(answer);
    menu->findChild<QAction*>(QStringLiteral("awaSaveConstraints"))->trigger();
    pictura::setSaveFileNameProviderForTest({});
    QCOMPARE(offered.value(0), QStringLiteral("Pictura Wide Angle Constraints (*.pwac)"));
    QVERIFY(QFileInfo::exists(base + QStringLiteral(".pwac")));
    QVERIFY(pictura::awa_remove(0));
    offered.clear();
    pictura::setOpenFileNameProviderForTest(
        [&](QWidget*, const QString&, const QString&, const QStringList& filters, QString*) {
            offered = filters;
            return base + QStringLiteral(".pwac");
        });
    menu->findChild<QAction*>(QStringLiteral("awaLoadConstraints"))->trigger();
    pictura::setOpenFileNameProviderForTest({});
    QCOMPARE(offered.value(0), QStringLiteral("Pictura Wide Angle Constraints (*.pwac)"));
    QCOMPARE(pictura::awa_constraint_count(), 1);
    QCOMPARE(pictura::awa_constraint_state(0), 1);
    dialog->reject();
}

void AdaptiveWideAngleTest::detailDrawsConstraints()
{
    auto dialog = showDialog();
    QVERIFY(dialog);
    AwaCanvas* canvas = dialog->canvas();
    drag(canvas, QPointF(60, 100), QPointF(240, 110));
    QCOMPARE(canvas->constraintColor(0), QColor(0, 255, 255));
    const QList<QPointF> handles = canvas->rotationHandles(0);
    QCOMPARE(handles.size(), 2);
    const QPointF onLine = (handles.at(0) + handles.at(1)) / 2.0;
    const QColor cyan(0, 255, 255);
    sendMouse(canvas, QEvent::MouseMove, canvas->toWidget(onLine), Qt::NoButton, Qt::NoButton);
    QTRY_VERIFY_WITH_TIMEOUT(countColor(dialog->detail()->image(), cyan) > 0, 10000);
    dialog->findChild<QCheckBox*>(QStringLiteral("awaShowConstraints"))->setChecked(false);
    QTRY_VERIFY_WITH_TIMEOUT(!dialog->detail()->image().isNull() && countColor(dialog->detail()->image(), cyan) == 0, 10000);
    dialog->findChild<QCheckBox*>(QStringLiteral("awaShowConstraints"))->setChecked(true);
    QTRY_VERIFY_WITH_TIMEOUT(countColor(dialog->detail()->image(), cyan) > 0, 10000);
    dialog->reject();
}

namespace {

constexpr int kDenseAwaLines = 128;

bool writeDenseAwaFixture(const QString& path, bool sloped = false)
{
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly)) { return false; }
    QByteArray text("# Pictura Adaptive Wide Angle constraints 1\n");
    for (int line = 0; line < kDenseAwaLines; ++line) {
        const QByteArray y = QByteArray::number((line + 64) / 256.0, 'f', 8);
        if (sloped) {
            const QByteArray endY = QByteArray::number((line + 80) / 256.0, 'f', 8);
            text += "line horizontal 0.125 " + y + " 0.875 " + endY + '\n';
        } else {
            text += "line unfixed 0.125 " + y + " 0.875 " + y + '\n';
        }
    }
    return file.write(text) == text.size();
}

} // namespace

void AdaptiveWideAngleTest::profileDenseConstraintStages()
{
    if (!pictura::FilterWorkspaceStage::enabled()) {
        QSKIP("Set PICTURA_PROFILE_FILTER_WORKSPACES to trace workspace stages");
    }
    QVERIFY(window_->newDocument(QStringLiteral("AWA profile"), 1600, 1200,
                                QStringLiteral("rgb"), 8, QStringLiteral("white")));
    auto* view = window_->activeView();
    QVERIFY(view);
    const QImage original = view->image();
    const int history = view->history_count();
    const bool dirty = view->is_dirty();
    auto dialog = showDialog(QStringLiteral("AWA profile"));
    QVERIFY(dialog);
    AwaCanvas* canvas = dialog->canvas();
    auto* preview = dialog->findChild<QCheckBox*>(QStringLiteral("awaPreview"));
    QVERIFY(preview);
    preview->setChecked(false);

    const int lineCount = kDenseAwaLines;
    const QString fixture = dir_.filePath(QStringLiteral("dense.pwac"));
    QVERIFY(writeDenseAwaFixture(fixture));
    qInfo().noquote() << "AWA workspace fixture" << QSysInfo::currentCpuArchitecture()
                      << QSysInfo::prettyProductName() << QApplication::platformName()
                      << "1600x1200 RGB8 preview=off lines=" << lineCount;
    QVERIFY(dialog->loadConstraintsFrom(fixture));
    QTRY_VERIFY_WITH_TIMEOUT(!canvas->viewPending(), 10000);
    QCOMPARE(pictura::awa_constraint_count(), lineCount);
    const QString records = pictura::awa_constraints_text();
    QVERIFY(!records.isEmpty());

    const QImage viewport = canvas->grab().toImage();
    QVERIFY(!viewport.isNull());
    const QList<QPointF> handles = canvas->rotationHandles(lineCount / 2);
    QCOMPARE(handles.size(), 2);
    const QPointF middle = (handles.front() + handles.back()) / 2.0;
    sendMouse(canvas, QEvent::MouseMove, canvas->toWidget(middle), Qt::NoButton, Qt::NoButton);
    QTRY_VERIFY_WITH_TIMEOUT(countColor(dialog->detail()->image(), QColor(0, 255, 255)) > 0, 10000);

    const QString saved = dir_.filePath(QStringLiteral("dense-roundtrip.pwac"));
    QVERIFY(dialog->saveConstraintsTo(saved));
    QVERIFY(pictura::awa_remove(0));
    canvas->refreshAll();
    QTRY_COMPARE_WITH_TIMEOUT(pictura::awa_constraint_count(), lineCount - 1, 10000);
    QVERIFY(dialog->loadConstraintsFrom(saved));
    QTRY_VERIFY_WITH_TIMEOUT(!canvas->viewPending(), 10000);
    QCOMPARE(pictura::awa_constraint_count(), lineCount);
    QCOMPARE(QString(pictura::awa_constraints_text()), records);
    dialog->reject();
    QCOMPARE(view->image(), original);
    QCOMPARE(view->history_count(), history);
    QCOMPARE(view->is_dirty(), dirty);
    QVERIFY(window_->closeActiveDocument(false));
}

void AdaptiveWideAngleTest::profileStageCancellation()
{
    const QByteArray name = qgetenv("PICTURA_FILTER_CANCEL_STAGE");
    if (name.isEmpty()) { QSKIP("Set PICTURA_FILTER_CANCEL_STAGE to an AWA stage"); }
    const QList<QByteArray> parts = name.split('/');
    QVERIFY(parts.size() == 1 || parts.size() == 2);
    const QByteArray scope = parts.front();
    const QByteArray stage = parts.back();
    const bool worker = parts.size() == 2;
    const bool source = stage == "awa-source";
    const bool solve = scope == "awa-solve";
    const bool load = stage == "awa-constraint-load";
    const bool geometry = stage == "awa-geometry";
    window_->resize(1100, 800);
    window_->show();
    QVERIFY(QTest::qWaitForWindowExposed(window_.get()));
    if (source) {
        QVERIFY(!smartObject(QStringLiteral("AWA cancel source")).isEmpty());
    } else {
        QVERIFY(window_->newDocument(QStringLiteral("AWA cancellation"), 1600, 1200,
                                    QStringLiteral("rgb"), 8, QStringLiteral("white")));
    }
    auto* view = window_->activeView();
    QVERIFY(view);
    QVERIFY(window_->imageView());
    const QImage original = view->image();
    const int history = view->history_count();
    const bool dirty = view->is_dirty();
    const QByteArray selection = pictura::test::profileSelectionBytes(*view);
    pictura::test::reportFilterStagePlatform(name, *window_->imageView());

    pictura::test::FilterStageWorkerProbe rustProbe;
    if (source) { QVERIFY(rustProbe.arm(scope, stage)); }
    AdaptiveWideAngleDialog dialog(view, QStringLiteral("AWA cancellation"));
    AwaCanvas* canvas = dialog.canvas();
    dialog.show();
    if (!source) {
        QTRY_VERIFY_WITH_TIMEOUT(pictura::awa_workspace_ready() && !canvas->viewPending(), 20000);
    }

    std::unique_ptr<pictura::FilterWorkspaceCancellation> uiProbe;
    const QString fixture = dir_.filePath(QStringLiteral("dense-cancel.pwac"));
    if (!source) {
        QVERIFY(writeDenseAwaFixture(fixture, stage == "awa-solve"));
        if (!solve && !load && !geometry) {
            QVERIFY(dialog.loadConstraintsFrom(fixture));
            QTRY_VERIFY_WITH_TIMEOUT(!canvas->viewPending() && !pictura::awa_workspace_busy(), 20000);
        }
        if (worker) {
            QVERIFY(rustProbe.arm(scope, stage));
        } else {
            const int count = stage == "awa-viewport-constraints" || stage == "awa-detail-overlay"
                    || stage == "awa-detail-draw" ? kDenseAwaLines : 0;
            uiProbe = std::make_unique<pictura::FilterWorkspaceCancellation>(stage, dialog, -1, count);
        }

        if (solve || load || geometry) {
            QVERIFY(dialog.loadConstraintsFrom(fixture));
        } else if (stage == "awa-constraint-save") {
            QVERIFY(dialog.saveConstraintsTo(dir_.filePath(QStringLiteral("cancel-save.pwac"))));
        } else if (stage == "awa-viewport-constraints") {
            QVERIFY(!canvas->grab().isNull());
        } else if (scope == "awa-viewport") {
            canvas->zoomBy(1.15);
        } else if (scope == "awa-hit" || scope == "awa-selection") {
            const QList<QPointF> handles = canvas->rotationHandles(kDenseAwaLines / 2);
            QCOMPARE(handles.size(), 2);
            const QPointF middle = (handles.front() + handles.back()) / 2.0;
            if (scope == "awa-hit") {
                QVERIFY(pictura::awa_hit_start(middle.x(), middle.y(), true) != 0);
            } else {
                QVERIFY(pictura::awa_selection_start(middle.x(), middle.y(), true, -1, true, 12, 12) != 0);
            }
        } else {
            const QList<QPointF> handles = canvas->rotationHandles(kDenseAwaLines / 2);
            QCOMPARE(handles.size(), 2);
            const QPointF middle = (handles.front() + handles.back()) / 2.0;
            sendMouse(canvas, QEvent::MouseMove, canvas->toWidget(middle), Qt::NoButton, Qt::NoButton);
        }
    }

    pictura::test::measureWorkspaceRecovery(name, dialog, *window_->imageView(), uiProbe.get(),
                                            [] { return pictura::awa_workspace_reap(); });
    QVERIFY(dialog.committed().isEmpty());
    QCOMPARE(view->image(), original);
    QCOMPARE(view->history_count(), history);
    QCOMPARE(view->is_dirty(), dirty);
    QCOMPARE(pictura::test::profileSelectionBytes(*view), selection);
    QVERIFY(window_->closeActiveDocument(false));
}

QString AdaptiveWideAngleTest::smartObject(const QString& name)
{
    // A transparent corner opens the PNG as a plain layer, not a Background.
    QImage picture(300, 200, QImage::Format_ARGB32);
    for (int y = 0; y < picture.height(); ++y) {
        for (int x = 0; x < picture.width(); ++x) {
            picture.setPixelColor(x, y, QColor(x * 255 / 300, y * 255 / 200,
                                               ((x + y) / 10) % 2 ? 230 : 30));
        }
    }
    picture.setPixelColor(0, 0, Qt::transparent);
    const QString file = dir_.filePath(name + QStringLiteral(".png"));
    if (!picture.save(file) || !window_->openDocumentAtPath(file)) {
        return {};
    }
    pictura::PictureView* view = window_->activeView();
    const QString path = QStringLiteral("0");
    if (!view->convert_to_smart_object(path)) {
        return {};
    }
    view->set_active_layer(path);
    return path;
}

void AdaptiveWideAngleTest::smartObjectAttachesASmartFilter()
{
    const QString path = smartObject(QStringLiteral("smart"));
    QVERIFY(!path.isEmpty());
    pictura::PictureView* view = window_->activeView();
    const QImage before = view->image();
    const int history = view->history_count();
    QTimer::singleShot(0, [] {
        if (AdaptiveWideAngleDialog* dialog = openAwaDialog()) {
            dialog->findChild<QSpinBox*>(QStringLiteral("awaScale"))->setValue(60);
            drag(dialog->canvas(), QPointF(60, 60), QPointF(240, 70));
            dialog->accept();
        }
    });
    QVERIFY(window_->registry()->dispatch(pictura::commandIdForPath(kAwaPath)));
    QCOMPARE(pictura::layer_smart_filter_count(*view, path), 1);
    QCOMPARE(pictura::layer_smart_filter_name(*view, path, 0), QStringLiteral("Adaptive Wide Angle"));
    QCOMPARE(view->history_count(), history + 1);
    QVERIFY(view->image() != before);
    QVERIFY(window_->closeActiveDocument(false));
}

void AdaptiveWideAngleTest::smartFilterSurvivesSaveAndReopen()
{
    const QString path = smartObject(QStringLiteral("reopen"));
    QVERIFY(!path.isEmpty());
    pictura::PictureView* view = window_->activeView();
    QTimer::singleShot(0, [] {
        if (AdaptiveWideAngleDialog* dialog = openAwaDialog()) {
            drag(dialog->canvas(), QPointF(60, 60), QPointF(240, 70));
            dialog->accept();
        }
    });
    QVERIFY(window_->registry()->dispatch(pictura::commandIdForPath(kAwaPath)));
    QCOMPARE(pictura::layer_smart_filter_count(*view, path), 1);
    const QString file = dir_.filePath(QStringLiteral("reopen.psd"));
    QVERIFY(view->save(file));
    QVERIFY(window_->closeActiveDocument(false));
    QVERIFY(window_->openDocumentAtPath(file));
    view = window_->activeView();
    view->set_active_layer(path);
    QCOMPARE(pictura::layer_smart_filter_count(*view, path), 1);
    QCOMPARE(pictura::layer_smart_filter_edit_kind(*view, path, 0), 3);
    // The re-edit path MenuRegistrar::editSmartFilter runs.
    const QList<double> stored = pictura::layer_smart_filter_params(*view, path, 0);
    QCOMPARE(stored.size(), 14);
    QVERIFY(pictura::smart_filter_edit_begin(*view, path, 0));
    int constraints = -1;
    QTimer::singleShot(0, [&constraints] {
        if (AdaptiveWideAngleDialog* dialog = openAwaDialog()) {
            const bool ready = QTest::qWaitFor([dialog] {
                return pictura::awa_workspace_ready() && !dialog->canvas()->viewPending();
            }, 10000);
            if (ready) {
                constraints = pictura::awa_constraint_count();
                dialog->accept();
            } else {
                dialog->reject();
            }
        }
    });
    QList<double> values;
    QVERIFY(AdaptiveWideAngleDialog::get(view, QStringLiteral("reopen.psd"), stored, &values,
                                         nullptr));
    QCOMPARE(constraints, 1);
    QVERIFY(pictura::apply_filter_params(*view, QStringLiteral("adaptive-wide-angle"), values));
    pictura::smart_filter_edit_end(*view);
    QCOMPARE(pictura::layer_smart_filter_count(*view, path), 1);
    QVERIFY(window_->closeActiveDocument(false));
}
