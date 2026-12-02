#include "web_output_settings.h"

#include "dialogs.h"
#include "protected_output.h"
#include "session.h"

#include <QtCore/QDir>
#include <QtCore/QFile>
#include <QtCore/QFileInfo>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QSaveFile>
#include <QtGui/QColor>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QDialog>
#include <QtWidgets/QDialogButtonBox>
#include <QtWidgets/QFileDialog>
#include <QtWidgets/QFormLayout>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QSpinBox>
#include <QtWidgets/QTabWidget>
#include <QtWidgets/QVBoxLayout>

#include <functional>
#include <tuple>
#include <utility>
#include <vector>

namespace pictura {
namespace {

using Settings = WebOutputSettings;

struct NumberField {
    const char* key;
    int Settings::* member;
    int min;
    int max;
};

constexpr NumberField numbers[] = {
    {"layout", &Settings::layout, 0, 1},
    {"cssReference", &Settings::cssReference, 0, 2},
    {"tagCase", &Settings::tagCase, 0, 2},
    {"attributeCase", &Settings::attributeCase, 0, 2},
    {"indentation", &Settings::indentation, -1, 8},
    {"lineEnding", &Settings::lineEnding, 0, 2},
    {"emptyCells", &Settings::emptyCells, 0, 2},
    {"tdDimensions", &Settings::tdDimensions, 0, 2},
    {"spacerCells", &Settings::spacerCells, 0, 4},
};

struct FlagField {
    const char* key;
    bool Settings::* member;
};

constexpr FlagField flags[] = {
    {"xhtml", &Settings::xhtml},
    {"comments", &Settings::comments},
    {"alwaysAlt", &Settings::alwaysAlt},
    {"quoteAttributes", &Settings::quoteAttributes},
    {"closeTags", &Settings::closeTags},
    {"zeroMargins", &Settings::zeroMargins},
    {"tileBackground", &Settings::tileBackground},
    {"copyBackground", &Settings::copyBackground},
    {"windowsNames", &Settings::windowsNames},
    {"macNames", &Settings::macNames},
    {"unixNames", &Settings::unixNames},
    {"putImagesInFolder", &Settings::putImagesInFolder},
};

struct TextField {
    const char* key;
    QString Settings::* member;
};

constexpr TextField texts[] = {
    {"sliceNaming", &Settings::sliceNaming},
    {"fileNaming", &Settings::fileNaming},
    {"imageFolder", &Settings::imageFolder},
    {"backgroundColor", &Settings::backgroundColor},
    {"backgroundImage", &Settings::backgroundImage},
};

QByteArray serialize(const Settings& settings)
{
    QJsonObject data{{QStringLiteral("version"), 1}};
    for (const auto& field : numbers) {
        data.insert(QString::fromLatin1(field.key), settings.*field.member);
    }
    for (const auto& field : flags) {
        data.insert(QString::fromLatin1(field.key), settings.*field.member);
    }
    for (const auto& field : texts) {
        data.insert(QString::fromLatin1(field.key), settings.*field.member);
    }
    return QJsonDocument(data).toJson();
}

bool valid(const Settings& settings)
{
    const QString folder = settings.imageFolder.trimmed();
    return QColor(settings.backgroundColor).isValid()
        && (!settings.putImagesInFolder
            || (!folder.isEmpty() && folder != QStringLiteral(".")
                && folder != QStringLiteral("..") && !folder.contains(u'/')
                && !folder.contains(u'\\') && !folder.contains(u':')));
}

std::optional<Settings> deserialize(const QByteArray& bytes)
{
    const QJsonDocument json = QJsonDocument::fromJson(bytes);
    if (!json.isObject() || json.object().value(QStringLiteral("version")).toInt(-1) != 1) {
        return std::nullopt;
    }
    const QJsonObject data = json.object();
    Settings settings;
    for (const auto& field : numbers) {
        const auto value = data.value(QString::fromLatin1(field.key));
        const int number = value.toInt(field.min - 1);
        if (number < field.min || number > field.max) {
            return std::nullopt;
        }
        settings.*field.member = number;
    }
    for (const auto& field : flags) {
        const auto value = data.value(QString::fromLatin1(field.key));
        if (!value.isBool()) {
            return std::nullopt;
        }
        settings.*field.member = value.toBool();
    }
    for (const auto& field : texts) {
        const auto value = data.value(QString::fromLatin1(field.key));
        if (!value.isString() || value.toString().size() > 4096) {
            return std::nullopt;
        }
        settings.*field.member = value.toString();
    }
    return valid(settings) ? std::optional(settings) : std::nullopt;
}

QString statePath()
{
    return QFileInfo(sessionFilePath()).absoluteDir().filePath(QStringLiteral("save-for-web-output.json"));
}

class OutputEditor final : public QDialog {
public:
    OutputEditor(QWidget* parent, const Settings& initial)
        : QDialog(parent), value_(initial)
    {
        setObjectName(QStringLiteral("webOutputSettings"));
        setWindowTitle(tr("Web Output Settings"));
        auto* root = new QVBoxLayout(this);
        auto* tabs = new QTabWidget(this);
        root->addWidget(tabs);
        const auto tab = [tabs](const QString& name) {
            auto* page = new QWidget(tabs);
            tabs->addTab(page, name);
            return new QFormLayout(page);
        };
        auto* html = tab(tr("HTML"));
        auto* xhtml = flag(html, tr("Output XHTML"), &Settings::xhtml);
        const QStringList cases{tr("Lowercase"), tr("Uppercase"), tr("Initial Cap")};
        auto* tagCase = choice(html, tr("Tags Case"), &Settings::tagCase, cases);
        auto* attrCase = choice(html, tr("Attribute Case"), &Settings::attributeCase, cases);
        auto* indent = new QSpinBox(this);
        indent->setRange(-1, 8);
        indent->setSpecialValueText(tr("Tabs"));
        html->addRow(tr("Indent spaces"), indent);
        sync_.push_back([this, indent] { indent->setValue(value_.indentation); });
        connect(indent, &QSpinBox::valueChanged, this, [this](int value) {
            value_.indentation = value;
        });
        choice(html, tr("Line Endings"), &Settings::lineEnding, {tr("LF"), tr("CRLF"), tr("CR")});
        flag(html, tr("Include Comments"), &Settings::comments);
        auto* alt = flag(html, tr("Always Add Alt Attribute"), &Settings::alwaysAlt);
        auto* quote = flag(html, tr("Always Quote Attributes"), &Settings::quoteAttributes);
        auto* close = flag(html, tr("Close All Tags"), &Settings::closeTags);
        flag(html, tr("Include Zero Margins"), &Settings::zeroMargins);
        const auto conform = [=](bool enabled) {
            for (QWidget* field : QList<QWidget*>{tagCase, attrCase, alt, quote, close}) {
                field->setDisabled(enabled);
            }
        };
        connect(xhtml, &QCheckBox::toggled, this, conform);
        sync_.push_back([this, conform] { conform(value_.xhtml); });

        auto* slices = tab(tr("Slices"));
        auto* layout = choice(slices, tr("Generate"), &Settings::layout, {tr("Table"), tr("CSS")});
        auto* empty = choice(slices, tr("Empty Cells"), &Settings::emptyCells,
            {tr("GIF, image dimensions"), tr("GIF, cell dimensions"),
             tr("No wrap, cell dimensions")});
        auto* td = choice(slices, tr("Table Cell Dimensions"), &Settings::tdDimensions,
            {tr("Auto"), tr("Always"), tr("Never")});
        auto* spacer = choice(slices, tr("Spacer Cells"), &Settings::spacerCells,
            {tr("Auto"), tr("Auto (Bottom)"), tr("Always"), tr("Always (Bottom)"), tr("Never")});
        auto* css = choice(slices, tr("CSS Referenced"), &Settings::cssReference,
            {tr("By ID"), tr("Inline"), tr("By Class")});
        const auto enableLayout = [=](int index) {
            empty->setEnabled(index == 0);
            td->setEnabled(index == 0);
            spacer->setEnabled(index == 0);
            css->setEnabled(index == 1);
        };
        connect(layout, &QComboBox::currentIndexChanged, this, enableLayout);
        sync_.push_back([this, enableLayout] { enableLayout(value_.layout); });
        text(slices, tr("Default Slice Naming"), &Settings::sliceNaming,
            tr("Tokens: {document}, {word}, {number}, {letter}, {date}"));

        auto* background = tab(tr("Background"));
        flag(background, tr("Tile Optimized Image as Background"), &Settings::tileBackground);
        text(background, tr("Color"), &Settings::backgroundColor, tr("Hex color such as #FFFFFF"));
        auto* backgroundPath = text(background, tr("Image"), &Settings::backgroundImage, {});
        auto* choose = new QPushButton(tr("Choose Image…"), this);
        background->addRow(QString(), choose);
        connect(choose, &QPushButton::clicked, this, [this, backgroundPath] {
            const QString path = QFileDialog::getOpenFileName(this, tr("Background Image"),
                                                               defaultFileDialogDirectory());
            if (!path.isEmpty()) {
                backgroundPath->setText(path);
            }
        });

        auto* saving = tab(tr("Saving Files"));
        text(saving, tr("File Naming"), &Settings::fileNaming,
            tr("Tokens: {document}, {slice}, {number}, {letter}, {date}, {extension}"));
        flag(saving, tr("Windows-compatible names"), &Settings::windowsNames);
        flag(saving, tr("Mac-compatible names"), &Settings::macNames);
        flag(saving, tr("Unix-compatible names"), &Settings::unixNames);
        auto* put = flag(saving, tr("Put Images in Folder"), &Settings::putImagesInFolder);
        auto* folder = text(saving, tr("Folder"), &Settings::imageFolder, {});
        connect(put, &QCheckBox::toggled, folder, &QWidget::setEnabled);
        sync_.push_back([this, folder] { folder->setEnabled(value_.putImagesInFolder); });
        flag(saving, tr("Copy Background Image When Saving"), &Settings::copyBackground);

        auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
        auto* save = buttons->addButton(tr("Save Settings…"), QDialogButtonBox::ActionRole);
        auto* load = buttons->addButton(tr("Load Settings…"), QDialogButtonBox::ActionRole);
        connect(buttons, &QDialogButtonBox::accepted, this, [this] {
            if (valid(value_)) {
                accept();
            } else {
                fail(tr("Enter a valid background color and a single image folder name."));
            }
        });
        connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
        connect(save, &QPushButton::clicked, this, [this] {
            const QString path = QFileDialog::getSaveFileName(this, tr("Save Output Settings"),
                defaultFileDialogDirectory(), tr("Output settings (*.json)"));
            if (!path.isEmpty() && !writeWebOutputSettings(path, value_)) {
                fail(tr("The output settings could not be saved."));
            }
        });
        connect(load, &QPushButton::clicked, this, [this] {
            const QString path = QFileDialog::getOpenFileName(this, tr("Load Output Settings"),
                defaultFileDialogDirectory(), tr("Output settings (*.json)"));
            if (path.isEmpty()) {
                return;
            }
            if (auto read = readWebOutputSettings(path)) {
                value_ = std::move(*read);
                syncFields();
            } else {
                fail(tr("The file does not contain supported output settings."));
            }
        });
        root->addWidget(buttons);
        syncFields();
    }

    const Settings& value() const { return value_; }

private:
    QCheckBox* flag(QFormLayout* form, const QString& label, bool Settings::* field)
    {
        auto* control = new QCheckBox(label, this);
        form->addRow(control);
        connect(control, &QCheckBox::toggled, this, [this, field](bool enabled) {
            value_.*field = enabled;
        });
        sync_.push_back([this, control, field] { control->setChecked(value_.*field); });
        return control;
    }

    QComboBox* choice(QFormLayout* form, const QString& label, int Settings::* field,
                      const QStringList& items)
    {
        auto* control = new QComboBox(this);
        control->addItems(items);
        form->addRow(label, control);
        connect(control, &QComboBox::currentIndexChanged, this, [this, field](int index) {
            value_.*field = index;
        });
        sync_.push_back([this, control, field] { control->setCurrentIndex(value_.*field); });
        return control;
    }

    QLineEdit* text(QFormLayout* form, const QString& label, QString Settings::* field,
                    const QString& hint)
    {
        auto* control = new QLineEdit(this);
        control->setMaxLength(4096);
        control->setToolTip(hint);
        form->addRow(label, control);
        connect(control, &QLineEdit::textChanged, this, [this, field](const QString& current) {
            value_.*field = current;
        });
        sync_.push_back([this, control, field] { control->setText(value_.*field); });
        return control;
    }

    void syncFields()
    {
        for (const auto& sync : sync_) {
            sync();
        }
    }

    void fail(const QString& message)
    {
        QMessageBox::warning(this, windowTitle(), message);
    }

    Settings value_;
    std::vector<std::function<void()>> sync_;
};

} // namespace

bool WebOutputSettings::operator==(const WebOutputSettings& other) const
{
    const auto fields = [](const WebOutputSettings& value) {
        return std::tie(value.layout, value.cssReference, value.tagCase, value.attributeCase,
                        value.indentation, value.lineEnding, value.emptyCells, value.tdDimensions,
                        value.spacerCells, value.xhtml, value.comments, value.alwaysAlt,
                        value.quoteAttributes, value.closeTags, value.zeroMargins,
                        value.tileBackground, value.copyBackground, value.windowsNames,
                        value.macNames, value.unixNames, value.putImagesInFolder,
                        value.sliceNaming, value.fileNaming, value.imageFolder,
                        value.backgroundColor, value.backgroundImage);
    };
    return fields(*this) == fields(other);
}

WebOutputSettings currentWebOutputSettings()
{
    return readWebOutputSettings(statePath()).value_or(WebOutputSettings{});
}

bool rememberWebOutputSettings(const WebOutputSettings& settings)
{
    const QString path = statePath();
    if (!valid(settings) || !QDir().mkpath(QFileInfo(path).absolutePath())) {
        return false;
    }
    const QByteArray bytes = serialize(settings);
    QSaveFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size() && file.commit();
}

std::optional<WebOutputSettings> readWebOutputSettings(const QString& path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly) || file.size() > 64 * 1024) {
        return std::nullopt;
    }
    return deserialize(file.readAll());
}

bool writeWebOutputSettings(const QString& path, const WebOutputSettings& settings)
{
    if (!valid(settings)) {
        return false;
    }
    const QByteArray bytes = serialize(settings);
    ProtectedOutput file(path);
    return file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size() && file.commit();
}

std::optional<WebOutputSettings> editWebOutputSettings(QWidget* parent,
                                                     const WebOutputSettings& current)
{
    OutputEditor editor(parent, current);
    return editor.exec() == QDialog::Accepted ? std::optional(editor.value()) : std::nullopt;
}

} // namespace pictura
