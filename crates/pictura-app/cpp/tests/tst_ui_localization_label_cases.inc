void UiLocalizationTest::backgroundLookupDoesNotTrackUiText()
{
    installUiTranslation(QStringLiteral("en"));
    QLabel label(QStringLiteral("Move"));
    QString translated;
    std::thread([&] { translated = QCoreApplication::translate("PicturaTools", "Move"); }).join();
    QCOMPARE(translated, QStringLiteral("Move"));
    QVERIFY(applyPreparedUiTranslation(prepareUiTranslation(QStringLiteral("fi"))));
    QCOMPARE(label.text(), QStringLiteral("Move"));
    QCOMPARE(QCoreApplication::translate("PicturaTools", "Move"), QStringLiteral("Siirrä"));
}

void UiLocalizationTest::liveUserLabelsStayVerbatim()
{
    test::ScopedStateHome state;
    QVERIFY(state.isValid());
    installUiTranslation(QStringLiteral("en"));
    auto window = test::makeMainWindow();
    const QString name = QStringLiteral("Layers");
    QVERIFY(window->createWorkspaceForTest(name));
    QVERIFY(window->newDocument(QStringLiteral("Count Sheet"), 24, 24,
                                QStringLiteral("rgb"), 8, QStringLiteral("white")));
    QVERIFY(window->newDocument(name, 24, 24,
                                QStringLiteral("rgb"), 8, QStringLiteral("white")));
    window->setDocumentNameForTest(1, name);
    QVERIFY(window->floatDocumentForTest(1));
    auto* floating = window->floatWindowForTest(1);
    QVERIFY(floating);
    auto* tabs = floating->findChild<QTabWidget*>(QStringLiteral("documentFloatTabs"));
    auto* switcher = window->findChild<QToolButton*>(QStringLiteral("workspaceSwitcher"));
    const QString layersPanel = QStringLiteral("layersPanel");
    auto* column = window->columnForPanel(layersPanel);
    QVERIFY(tabs && switcher && column);
    const QString documentTitle = floating->windowTitle();
    QVERIFY(documentTitle.startsWith(name + QStringLiteral(" @ ")));
    QCOMPARE(floating->headerText(), documentTitle);
    QCOMPARE(tabs->tabText(0), documentTitle);
    QCOMPARE(tabs->tabToolTip(0), documentTitle);
    auto* layers = column->groupForPanel(layersPanel);
    QVERIFY(layers);

    window->setActiveDocumentIndex(0);
    window->setActiveTool(ToolId::Count);
    auto* view = window->activeView();
    auto* controller = window->findChild<ToolController*>();
    auto* countGroups = window->findChild<QComboBox*>(QStringLiteral("optionsCountGroup"));
    QVERIFY(view && controller && countGroups);
    const int group = count_add_group(*view, name);
    QVERIFY(group >= 0);
    controller->notifyCountChanged();

    for (const QString& language : {QStringLiteral("fi"), QStringLiteral("en")}) {
        QVERIFY(applyPreparedUiTranslation(prepareUiTranslation(language)));
        QCOMPARE(panelTabTitle(layers, layersPanel),
                 language == QStringLiteral("fi") ? QStringLiteral("Tasot") : name);
        QCOMPARE(switcher->text(), name);
        QVERIFY(window->workspaceMenuLabelsForTest().contains(name));
        QCOMPARE(window->documentName(1), name);
        QCOMPARE(floating->windowTitle(), documentTitle);
        QCOMPARE(floating->headerText(), documentTitle);
        QCOMPARE(tabs->tabText(0), documentTitle);
        QCOMPARE(tabs->tabToolTip(0), documentTitle);
        QCOMPARE(countGroups->itemText(group), name);
    }
}
