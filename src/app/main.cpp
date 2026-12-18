// SillyNotes composition root: one store and one attachment folder per process, any number of windows on them.
// Starting SillyNotes again opens a second process on the same data; both stay in step (ADR 0003).

#include "core/AppLog.h"
#include "core/AttachmentStore.h"
#include "core/LogCategories.h"
#include "core/NoteStore.h"
#include "core/ResourceMonitor.h"
#include "core/ResourceSampler.h"
#include "platform/CrashHandler.h"
#include "platform/PrivateFolder.h"
#include "ui/AppIcon.h"
#include "ui/InterfaceZoom.h"
#include "ui/MainWindow.h"
#include "ui/Theme.h"

#include <QApplication>
#include <QCommandLineParser>
#include <QDir>
#include <QLibraryInfo>
#include <QLoggingCategory>
#include <QMessageBox>
#include <QSettings>
#include <QStandardPaths>
#include <QSysInfo>

#include <memory>

namespace {

// How often a process looks for notes saved by other SillyNotes processes.
constexpr int kExternalChangePollMs = 1000;

QString defaultDataFolder() {
    // In the user's home (not AppData): easy to find and back up, the same on macOS; private (ADR 0008).
    return QDir::home().filePath(QStringLiteral("SillyNotes"));
}

QString logFolder() {
    // %LOCALAPPDATA%\SillyNotes\logs on Windows, ~/Library/Application Support/SillyNotes/logs on macOS.
    return QDir(QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation))
        .filePath(QStringLiteral("SillyNotes/logs"));
}

constexpr const char* buildType() {
#ifdef QT_DEBUG
    return "debug";
#else
    return "release";
#endif
}

} // namespace

int main(int argc, char* argv[]) {
    QApplication::setApplicationName(QStringLiteral("SillyNotes"));
    QApplication::setOrganizationName(QStringLiteral("SillyNotes"));
    QApplication::setApplicationVersion(QStringLiteral(SILLYNOTES_VERSION));

    // Logging first, so everything after it (the crash handler too) is recorded.
    const QString logs = logFolder();
    const QString privateLogs = PrivateFolder::ensure(logs);
    const QString logError = AppLog::install(logs);
    CrashHandler::install(QDir(logs).filePath(QStringLiteral("dumps")));
#ifndef QT_DEBUG
    if (qEnvironmentVariableIsEmpty("QT_LOGGING_RULES")) {
        QLoggingCategory::setFilterRules(QStringLiteral("sillynotes.*.debug=false"));
    }
#endif

    QApplication app(argc, argv);
    QApplication::setWindowIcon(AppIcon::icon());
    const oclero::qlementine::Theme baseTheme = Theme::install(app);

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("SillyNotes – simple notes"));
    parser.addHelpOption();
    parser.addVersionOption();
    const QCommandLineOption dataOption(QStringLiteral("data-dir"),
                                        QStringLiteral("Folder with notes.db and attachments/ (default ~/SillyNotes)."),
                                        QStringLiteral("folder"), defaultDataFolder());
    const QCommandLineOption settingsOption(QStringLiteral("settings"),
                                            QStringLiteral("Window settings .ini file (default: the user's settings)."),
                                            QStringLiteral("file"));
    parser.addOption(dataOption);
    parser.addOption(settingsOption);
    parser.process(app);

    const QString dataFolder = QDir(parser.value(dataOption)).absolutePath();
    const QString settingsPath =
        parser.isSet(settingsOption) ? parser.value(settingsOption) : QSettings().fileName();
    qCInfo(lcApp).noquote() << "start: SillyNotes" << QApplication::applicationVersion() << buildType() << "| Qt"
                            << QLibraryInfo::version().toString() << "|" << QSysInfo::prettyProductName() << "| pid"
                            << QApplication::applicationPid() << "| data" << dataFolder << "| settings"
                            << settingsPath << "| log" << AppLog::filePath();
    if (!logError.isEmpty()) {
        qCWarning(lcApp).noquote() << logError;
    }
    if (!privateLogs.isEmpty()) {
        qCWarning(lcApp).noquote() << "log folder not made private:" << privateLogs;
    }

    // The notes are private: only this user (and the system) can open the folder.
    if (const QString error = PrivateFolder::ensure(dataFolder); !error.isEmpty()) {
        qCCritical(lcApp).noquote() << "cannot prepare the notes folder:" << error;
        QMessageBox::critical(nullptr, QStringLiteral("SillyNotes"),
                              QStringLiteral("Cannot prepare the notes folder %1:\n%2")
                                  .arg(QDir::toNativeSeparators(dataFolder), error));
        return 1;
    }
    NoteStore store(QDir(dataFolder).filePath(QStringLiteral("notes.db")));
    if (!store.open()) {
        qCCritical(lcApp).noquote() << "cannot open the notes database:" << store.lastError();
        QMessageBox::critical(nullptr, QStringLiteral("SillyNotes"),
                              QStringLiteral("Cannot open the notes database:\n%1").arg(store.lastError()));
        return 1;
    }
    store.startWatching(kExternalChangePollMs);
    AttachmentStore attachments(QDir(dataFolder).filePath(QStringLiteral("attachments")));

    // The interface size the user chose last time (MainWindow stores it in the same settings).
    InterfaceZoom interfaceZoom(baseTheme);
    {
        const std::unique_ptr<QSettings> stored = parser.isSet(settingsOption)
                                                      ? std::make_unique<QSettings>(parser.value(settingsOption),
                                                                                    QSettings::IniFormat)
                                                      : std::make_unique<QSettings>();
        interfaceZoom.setFactor(stored->value(QStringLiteral("view/interfaceSize"), 1.0).toDouble());
    }

    ResourceMonitor monitor(ResourceSampler::createForThisProcess());
    monitor.start();

    MainWindowOptions options;
    options.settingsFile = parser.value(settingsOption);
    options.resourceMonitor = &monitor;
    options.logFolder = logs;
    options.interfaceZoom = &interfaceZoom;
    auto* window = new MainWindow(store, attachments, options);
    window->setAttribute(Qt::WA_DeleteOnClose);
    window->show();
    const int code = QApplication::exec();

    monitor.logFinal();
    qCInfo(lcApp) << "stop: exit code" << code;
    AppLog::uninstall();
    return code;
}
