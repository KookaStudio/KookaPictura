#include "pdf_presentation_run.h"

#include "api/engine_bridge.h"
#include "api/document_api.h"
#include "dialogs.h"
#include "frame.h"

#include <QtCore/QEventLoop>
#include <QtCore/QTimer>
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QProgressDialog>
#include <QtWidgets/QStatusBar>

namespace pictura {

bool runPdfPresentation(PicturaMainWindow& frame, PictureView& colorContext,
                        const QList<PresentationSource>& sources, const QString& destination,
                        QString* error, const PdfPresentationConfig* config)
{
    if (error) error->clear();
    if (sources.isEmpty() || sources.size() > 500 || destination.isEmpty()) {
        if (error) *error = QObject::tr("Choose between 1 and 500 pages and an output file.");
        return false;
    }
    QStringList paths;
    QStringList protectedPaths;
    paths.reserve(sources.size());
    for (const auto& source : sources) {
        paths.append(source.path);
        if (source.view) protectedPaths.append(document_api::filePath(*source.view));
    }
    const PdfPresentationConfig defaults{};
    auto job = pdf_presentation_start(destination, paths, protectedPaths, colorContext,
                                      config ? *config : defaults);
    QProgressDialog progress(QObject::tr("Creating PDF presentation…"), QObject::tr("Cancel"), 0, 1000, &frame);
    progress.setObjectName(QStringLiteral("pdfPresentationProgress"));
    progress.setWindowModality(Qt::WindowModal);
    progress.setMinimumDuration(0);
    progress.setAutoClose(false);
    progress.setAutoReset(false);
    progress.show();
    QEventLoop loop;
    QTimer timer;
    timer.setInterval(30);
    QObject::connect(&progress, &QProgressDialog::canceled, &loop, [&] { pdf_presentation_cancel(*job); });
    QObject::connect(&timer, &QTimer::timeout, &loop, [&] {
        if (progress.wasCanceled()) {
            pdf_presentation_cancel(*job);
        } else {
            const int request = pdf_presentation_source_request(*job);
            if (request >= 0) {
                auto* view = request < sources.size() ? sources.at(request).view.data() : nullptr;
                if (view) pdf_presentation_estimate_open(*job, *view);
                else pdf_presentation_refuse_source(*job);
            } else if (request == -2) {
                pdf_presentation_answer_admission(*job, true);
            } else if (request == -3) {
                const int index = pdf_presentation_pending_index(*job);
                auto* view = index >= 0 && index < sources.size() ? sources.at(index).view.data() : nullptr;
                if (view) pdf_presentation_load_open(*job, *view);
                else pdf_presentation_refuse_source(*job);
            }
        }
        progress.setValue(static_cast<int>(pdf_presentation_progress(*job)));
        if (!pdf_presentation_running(*job)) loop.quit();
    });
    timer.start();
    loop.exec();
    timer.stop();
    const int failedIndex = pdf_presentation_current(*job);
    if (!pdf_presentation_finish(*job)) {
        if (error) {
            *error = pdf_presentation_error(*job);
            if (failedIndex >= 0 && failedIndex < sources.size()
                && !error->contains(QLatin1String("cancelled"), Qt::CaseInsensitive)) {
                *error = QObject::tr("%1: %2").arg(sources.at(failedIndex).label, *error);
            }
        }
        return false;
    }
    return true;
}

void showPdfPresentation(PicturaMainWindow& frame)
{
    QList<PresentationSource> openDocuments;
    for (int i = 0; i < frame.documentCount(); ++i) {
        if (auto* view = frame.viewAt(i)) openDocuments.append({frame.documentName(i), {}, view});
    }
    PdfPresentationDialog dialog(openDocuments, rememberedFileDialogDirectory(), &frame);
    if (runDialog(dialog, &frame) != QDialog::Accepted) return;
    const QString destination = getSaveFileName(&frame, PicturaMainWindow::tr("Save PDF Presentation"),
        rememberedFileDialogDirectory(), {PicturaMainWindow::tr("PDF (*.pdf)")}, nullptr, true, QStringLiteral("pdf"));
    if (destination.isEmpty()) return;
    PictureView scratch;
    frame.applyColorSettings(&scratch);
    PictureView* context = frame.activeView();
    if (!context) context = &scratch;
    QString error;
    const auto config = dialog.presentationOptions();
    if (!runPdfPresentation(frame, *context, dialog.sources(), destination, &error, &config)) {
        if (error.contains(QLatin1String("cancelled"), Qt::CaseInsensitive))
            frame.statusBar()->showMessage(PicturaMainWindow::tr("PDF presentation cancelled."), 5000);
        else
            QMessageBox::warning(&frame, PicturaMainWindow::tr("PDF Presentation"), error);
    }
}

} // namespace pictura
