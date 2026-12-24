#include "contact_sheet_run.h"
#include "frame.h"
#include "dialogs.h"
#include "type_fonts.h"
#include "api/document_bridge.h"

#include <QtCore/QEventLoop>
#include <QtCore/QTimer>
#include <QtWidgets/QProgressDialog>
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QStatusBar>
#include <cmath>
#include <memory>
#include <vector>

namespace pictura {

bool runContactSheet(PicturaMainWindow& frame, PictureView& colorContext,
                     const ContactSheetOptions& options, const QStringList& paths,
                     const std::function<bool(int)>& admitPage, QString* error)
{
    if (error) error->clear();
    const QString validation = ContactSheetDialog::validate(options);
    if (!validation.isEmpty() || paths.isEmpty() || !admitPage) {
        if (error) *error = validation.isEmpty() ? QObject::tr("No source images or memory admission are available.") : validation;
        return false;
    }
    ContactSheetConfig config;
    config.width = static_cast<quint32>(std::round(options.width * options.resolution));
    config.height = static_cast<quint32>(std::round(options.height * options.resolution));
    config.ppi = options.resolution;
    config.columns = static_cast<quint32>(options.columns);
    config.rows = static_cast<quint32>(options.rows);
    config.horizontal_gap = options.autoSpacing ? 0 : options.horizontalGap;
    config.vertical_gap = options.autoSpacing ? 0 : options.verticalGap;
    config.caption_height = contactSheetCaptionHeight(options);
    config.down_first = options.downFirst;
    config.rotate = options.rotate;
    config.captions = options.captions;
    config.font = ::rust::String(options.font.toStdString());
    config.font_size = options.fontSize * options.resolution / 72.0;
    config.mode = options.mode;
    config.flatten = options.flatten;

    if (options.captions) registerTypeFont(options.font);
    auto job = contact_sheet_start(colorContext, paths, config);
    QProgressDialog progress(QObject::tr("Creating contact sheets…"), QObject::tr("Cancel"), 0, 1000, &frame);
    progress.setWindowModality(Qt::WindowModal);
    progress.setMinimumDuration(0);
    progress.setAutoClose(false);
    progress.setAutoReset(false);
    QEventLoop loop;
    QTimer timer;
    timer.setInterval(30);
    QObject::connect(&progress, &QProgressDialog::canceled, &loop, [&] { contact_sheet_cancel(*job); });
    QObject::connect(&timer, &QTimer::timeout, &loop, [&] {
        const int request = contact_sheet_admission_request(*job);
        if (request >= 0) contact_sheet_answer_admission(*job, admitPage(request));
        progress.setValue(static_cast<int>(contact_sheet_progress(*job)));
        if (!contact_sheet_running(*job)) loop.quit();
    });
    timer.start();
    loop.exec();
    timer.stop();
    if (progress.wasCanceled()) {
        contact_sheet_cancel(*job);
        if (error) *error = QStringLiteral("contact sheet cancelled");
        return false;
    }
    if (!contact_sheet_finish(*job)) {
        if (error) *error = contact_sheet_error(*job);
        return false;
    }
    const auto count = contact_sheet_page_count(*job);
    std::vector<std::unique_ptr<PictureView>> views;
    views.reserve(count);
    for (quint32 index = 0; index < count; ++index) {
        auto view = std::make_unique<PictureView>();
        if (!contact_sheet_install(*job, index, *view)) {
            if (error) *error = QObject::tr("Could not prepare the contact-sheet documents.");
            return false;
        }
        views.push_back(std::move(view));
    }
    if (progress.wasCanceled()) {
        if (error) *error = QStringLiteral("contact sheet cancelled");
        return false;
    }
    for (auto& view : views) frame.addDocument(view.release(), {});
    return true;
}

void showContactSheet(PicturaMainWindow& frame)
{
    ContactSheetDialog dialog(rememberedFileDialogDirectory(), &frame);
    if (runDialog(dialog, &frame) != QDialog::Accepted) return;
    const ContactSheetOptions options = dialog.options();
    QString error;
    const QStringList paths = contactSheetFiles(options.folder, &error);
    if (!error.isEmpty()) {
        QMessageBox::warning(&frame, PicturaMainWindow::tr("Contact Sheet II"), error);
        return;
    }
    PictureView scratch;
    frame.applyColorSettings(&scratch);
    PictureView* context = frame.activeView();
    if (!context) context = &scratch;
    if (!runContactSheet(frame, *context, options, paths, [](int) { return true; }, &error)) {
        if (error == QLatin1String("contact sheet cancelled")) {
            frame.statusBar()->showMessage(PicturaMainWindow::tr("Contact sheet creation cancelled."), 5000);
        } else {
            QMessageBox::warning(&frame, PicturaMainWindow::tr("Contact Sheet II"), error);
        }
    }
}

} // namespace pictura
