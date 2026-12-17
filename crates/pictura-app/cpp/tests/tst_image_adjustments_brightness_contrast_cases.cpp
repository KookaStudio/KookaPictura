// Included by tst_image_adjustments.cpp: Brightness/Contrast's Use Legacy
// check and label layout (#1871).

void ImageAdjustmentsTest::brightnessContrastUseLegacyToggles()
{
    QVERIFY(openImage(QColor(100, 100, 100)));
    const int history = view_->history_count();
    const auto dialog = pictura::makeAdjustmentDialog(QStringLiteral("brightness-contrast"), view_,
                                                      block("brightness-contrast"), QRect());
    auto* brightness = qobject_cast<QSpinBox*>(dialog->controlForTest(QStringLiteral("brightness")));
    auto* contrast = qobject_cast<QSpinBox*>(dialog->controlForTest(QStringLiteral("contrast")));
    auto* brightnessSlider = dialog->findChild<QSlider*>(QStringLiteral("brightnessSlider"));
    auto* contrastSlider = dialog->findChild<QSlider*>(QStringLiteral("contrastSlider"));
    auto* legacy = dialog->findChild<QCheckBox*>(QStringLiteral("useLegacy"));
    QVERIFY(brightness && contrast && brightnessSlider && contrastSlider && legacy);
    QVERIFY(!legacy->isChecked());
    QCOMPARE(contrast->minimum(), -50);

    brightness->setValue(150);
    waitForPreview(*view_);
    const QRgb normal = view_->composite_argb(5, 5);
    // The normal curve's line from black: 100 · 2^(150/110) ≈ 257, past its
    // knee, so the grey lands near white but below a hard clip.
    QVERIFY2(qRed(normal) > 200, qPrintable(QString::number(qRed(normal))));

    legacy->setChecked(true);
    QCOMPARE(brightness->value(), 100);
    QCOMPARE(brightness->maximum(), 100);
    QCOMPARE(brightnessSlider->maximum(), 100);
    QCOMPARE(contrast->minimum(), -100);
    QCOMPARE(contrastSlider->minimum(), -100);
    waitForPreview(*view_);
    // Legacy adds the brightness: 100 + 100.
    QCOMPARE(qRed(view_->composite_argb(5, 5)), 200);

    legacy->setChecked(false);
    QCOMPARE(brightness->maximum(), 150);
    QCOMPARE(contrast->minimum(), -50);
    legacy->setChecked(true);
    waitForPreview(*view_);
    dialog->accept();
    QCOMPARE(view_->history_count(), history + 1);
    QCOMPARE(qRed(view_->composite_argb(5, 5)), 200);
}

void ImageAdjustmentsTest::brightnessContrastLabelsAligned()
{
    QVERIFY(openImage(QColor(100, 100, 100)));
    const auto dialog = pictura::makeAdjustmentDialog(QStringLiteral("brightness-contrast"), view_,
                                                      block("brightness-contrast"), QRect());
    dialog->show();
    QVERIFY(QTest::qWaitForWindowExposed(dialog.get()));
    QLabel* brightness = nullptr;
    QLabel* contrast = nullptr;
    for (QLabel* label : dialog->findChildren<QLabel*>()) {
        if (label->text() == QLatin1String("Brightness:")) brightness = label;
        if (label->text() == QLatin1String("Contrast:")) contrast = label;
    }
    QVERIFY(brightness && contrast);
    QCOMPARE(brightness->indent(), contrast->indent());
    QCOMPARE(brightness->mapTo(dialog.get(), QPoint()).x(),
             contrast->mapTo(dialog.get(), QPoint()).x());
    dialog->reject();
}

// Image > Adjustments' legacy contrast stretches about the image's mean luma,
// as Photoshop does (#1871): a flat 100 grey stays 100, where a 128 pivot
// would darken it to 72.
void ImageAdjustmentsTest::brightnessContrastLegacyPivotsOnImageMean()
{
    QVERIFY(openImage(QColor(100, 100, 100)));
    const auto dialog = pictura::makeAdjustmentDialog(QStringLiteral("brightness-contrast"), view_,
                                                      block("brightness-contrast"), QRect());
    auto* contrast = qobject_cast<QSpinBox*>(dialog->controlForTest(QStringLiteral("contrast")));
    auto* legacy = dialog->findChild<QCheckBox*>(QStringLiteral("useLegacy"));
    QVERIFY(contrast && legacy);
    legacy->setChecked(true);
    contrast->setValue(50);
    waitForPreview(*view_);
    QCOMPARE(qRed(view_->composite_argb(5, 5)), 100);
    dialog->accept();
    QCOMPARE(qRed(view_->composite_argb(5, 5)), 100);
}
