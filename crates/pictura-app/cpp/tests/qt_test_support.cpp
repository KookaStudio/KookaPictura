#include "qt_test_support.h"

#include <QtCore/QAbstractItemModel>
#include <QtCore/QMetaMethod>
#include <QtCore/QString>
#include <QtCore/QTimer>
#include <QtWidgets/QDialog>
#include <QtWidgets/QCompleter>
#include <QtWidgets/QFontComboBox>

#include "frame.h"
#include "session.h"

namespace pictura::test {

ScopedDefaultLocale::ScopedDefaultLocale(const QLocale& locale)
{
    QLocale::setDefault(locale);
}

ScopedDefaultLocale::~ScopedDefaultLocale()
{
    QLocale::setDefault(previous_);
}

ScopedStateHome::ScopedStateHome()
    : valid_(dir_.isValid())
    , hadPrior_(qEnvironmentVariableIsSet("XDG_STATE_HOME"))
    , prior_(hadPrior_ ? qgetenv("XDG_STATE_HOME") : QByteArray())
    , hadConfig_(qEnvironmentVariableIsSet("XDG_CONFIG_HOME"))
    , config_(hadConfig_ ? qgetenv("XDG_CONFIG_HOME") : QByteArray())
    , hadSystems_(qEnvironmentVariableIsSet("XDG_CONFIG_DIRS"))
    , systems_(hadSystems_ ? qgetenv("XDG_CONFIG_DIRS") : QByteArray())
{
    if (valid_) {
        qputenv("XDG_STATE_HOME", dir_.path().toUtf8());
        qputenv("XDG_CONFIG_HOME", (dir_.path() + QStringLiteral("/config")).toUtf8());
        qputenv("XDG_CONFIG_DIRS", (dir_.path() + QStringLiteral("/system")).toUtf8());
    }
}

ScopedStateHome::~ScopedStateHome()
{
    if (!valid_) {
        return;
    }
    if (hadPrior_) {
        qputenv("XDG_STATE_HOME", prior_);
    } else {
        qunsetenv("XDG_STATE_HOME");
    }
    if (hadConfig_) {
        qputenv("XDG_CONFIG_HOME", config_);
    } else {
        qunsetenv("XDG_CONFIG_HOME");
    }
    if (hadSystems_) {
        qputenv("XDG_CONFIG_DIRS", systems_);
    } else {
        qunsetenv("XDG_CONFIG_DIRS");
    }
}

bool startWithSnapOff()
{
    SessionState state = loadSession();
    state.snap = false;
    return saveSession(state);
}

void driveNextDialog(const QMetaObject& type, std::function<void(QDialog*)> drive)
{
    QTimer::singleShot(0, [&type, drive = std::move(drive)] {
        // Match the type: an earlier test function may leave another dialog
        // visible, and top-level order is not stable.
        auto matches = [&type](QWidget* widget) {
            auto* dialog = qobject_cast<QDialog*>(widget);
            return dialog && dialog->isVisible() && dialog->metaObject()->inherits(&type)
                ? dialog
                : nullptr;
        };
        QDialog* dialog = matches(QApplication::activeModalWidget());
        for (QWidget* widget : QApplication::topLevelWidgets()) {
            if (!dialog) {
                dialog = matches(widget);
            }
        }
        if (dialog) {
            drive(dialog);
        }
    });
}

std::unique_ptr<PicturaMainWindow> makeMainWindow(QWidget* parent)
{
    return std::make_unique<PicturaMainWindow>(parent, false);
}

bool completionOffers(QFontComboBox* combo, const QString& family)
{
    const QCompleter* completer = combo ? combo->completer() : nullptr;
    const QAbstractItemModel* model = completer ? completer->completionModel() : nullptr;
    if (!model) {
        return false;
    }
    for (int row = 0; row < model->rowCount(); ++row) {
        if (model->index(row, 0).data().toString().compare(family, Qt::CaseInsensitive) == 0) {
            return true;
        }
    }
    return false;
}

void selectFamily(QFontComboBox* combo, const QString& family)
{
    const int index = combo->findText(family, Qt::MatchFixedString);
    QVERIFY2(index >= 0, qPrintable(family));
    combo->setCurrentIndex(index);
    QCoreApplication::processEvents();
    QCOMPARE(combo->currentText(), family);
}

void typeFamily(QFontComboBox* combo, const QString& text)
{
    combo->setFocus();
    QTest::keyClicks(combo, text);
    QCoreApplication::processEvents();
}

QStringList testFunctions(const QMetaObject* metaObject)
{
    QStringList functions;
    for (int i = QObject::staticMetaObject.methodCount(); i < metaObject->methodCount(); ++i) {
        const QMetaMethod method = metaObject->method(i);
        if (method.methodType() != QMetaMethod::Slot) {
            continue;
        }
        if (method.parameterCount() != 0) {
            continue;
        }
        if (method.returnType() != QMetaType::Void) {
            continue;
        }
        if (method.access() != QMetaMethod::Private) {
            continue;
        }
        const QByteArray signature = method.methodSignature();
        if (signature == "init()" || signature == "cleanup()") {
            continue;
        }
        if (signature == "initTestCase()" || signature == "cleanupTestCase()") {
            continue;
        }
        if (signature.endsWith("_data()")) {
            continue;
        }
        functions << QString::fromLatin1(signature.left(signature.indexOf('(')));
    }
    return functions;
}

QStringList shardTestFunctions(const QMetaObject* metaObject, int index, int count)
{
    const QStringList functions = testFunctions(metaObject);
    if (count <= 1) {
        return functions;
    }
    QStringList selected;
    for (int i = 0; i < functions.size(); ++i) {
        if (i % count == index) {
            selected << functions.at(i);
        }
    }
    return selected;
}

bool namesTestFunctions(const QList<QByteArray>& arguments)
{
    static const QList<QByteArray> optionsWithValue = {
        "-o", "-maxwarnings", "-eventdelay", "-keydelay", "-mousedelay", "-seed",
        "-repeat", "-iterations", "-median", "-minimumvalue", "-minimumtotal", "-perfcounter",
        "-platform",
    };
    for (int i = 1; i < arguments.size(); ++i) {
        const QByteArray& argument = arguments.at(i);
        if (optionsWithValue.contains(argument)) {
            ++i;
        } else if (!argument.startsWith('-')) {
            return true;
        }
    }
    return false;
}

QList<QByteArray> shardArguments(const QList<QByteArray>& arguments,
                                 const QMetaObject* metaObject, int index, int count)
{
    if (namesTestFunctions(arguments)) {
        return arguments;
    }
    QList<QByteArray> withShare = arguments;
    for (const QString& function : shardTestFunctions(metaObject, index, count)) {
        withShare << function.toLocal8Bit();
    }
    return withShare;
}

bool shareRunsNothing(const QList<QByteArray>& arguments, const QMetaObject* metaObject,
                      int index, int count)
{
    return !namesTestFunctions(arguments)
           && shardTestFunctions(metaObject, index, count).isEmpty();
}

namespace {

struct RegisteredSuite {
    QByteArray name;
    SuiteMain main;
};

QList<RegisteredSuite>& registeredSuites()
{
    static QList<RegisteredSuite> suites;
    return suites;
}

QByteArray suiteNameFromSource(const char* sourceFile)
{
    const QByteArray file(sourceFile);
    const int separator = qMax(file.lastIndexOf('/'), file.lastIndexOf('\\'));
    QByteArray name = file.mid(separator + 1);
    if (!name.endsWith(".cpp")) {
        return QByteArray();
    }
    name.chop(4);
    return name;
}

}

bool registerSuite(const char* sourceFile, SuiteMain main)
{
    registeredSuites().append({suiteNameFromSource(sourceFile), main});
    return true;
}

int runSuiteDriver(int argc, char* argv[])
{
    if (argc < 3 || QByteArray(argv[1]) != "--suite" || argv[2][0] == '\0') {
        qCritical("usage: Qt Test driver --suite <name> [Qt Test arguments]");
        return 2;
    }

    const QByteArray name(argv[2]);
    SuiteMain selected = nullptr;
    int matches = 0;
    for (const RegisteredSuite& suite : registeredSuites()) {
        if (suite.name == name) {
            selected = suite.main;
            ++matches;
        }
    }
    if (matches != 1) {
        qCritical("Qt Test suite '%s' has %d registrations", name.constData(), matches);
        return 2;
    }

    QByteArray program(name);
    QList<char*> arguments{program.data()};
    for (int i = 3; i < argc; ++i) {
        arguments << argv[i];
    }
    arguments << nullptr;
    return selected(arguments.size() - 1, arguments.data());
}

} // namespace pictura::test

int main(int argc, char* argv[])
{
    return pictura::test::runSuiteDriver(argc, argv);
}
