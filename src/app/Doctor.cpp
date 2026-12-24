#include "app/Doctor.h"

#include "app/Fonts.h"
#include "core/Config.h"

#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QStandardPaths>

namespace {

QString statusWord(Status status)
{
    switch (status) {
    case Status::Ok:
        return QStringLiteral("ok");
    case Status::Warn:
        return QStringLiteral("warn");
    case Status::Fail:
        return QStringLiteral("fail");
    case Status::Skip:
        return QStringLiteral("skip");
    }
    return QStringLiteral("skip");
}

QString noSessionMessage()
{
    return QCoreApplication::translate(
        "Doctor", "No Hyprland session; compositor checks are skipped.");
}

QString defaultConfigPath()
{
    // The same rule as Config::configPath(): applicationName is "meez" and no
    // organization name is set, so this is ~/.config/meez/config.json.
    return QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation)
           + QStringLiteral("/config.json");
}

// The live state one report compares against. Each hyprctl answer is read once
// and shared by the checks that need it; nothing here comes from a config file.
struct LiveState
{
    bool hyprland = false;
    bool monitorsKnown = false;
    QJsonArray monitors;
    bool clientsKnown = false;
    QJsonArray clients;
};

enum class ReadResult
{
    Ok,
    Deadline,
    Unavailable,
};

int remainingMs(const QElapsedTimer &report)
{
    return DoctorProbe::ReportDeadlineMs - static_cast<int>(report.elapsed());
}

// One `hyprctl <verb> -j` read. The timeout is the smaller of the per-command
// budget and what is left of the report, so the whole run stays bounded.
ReadResult readArray(const DoctorProbe &probe, const QElapsedTimer &report,
                     const QStringList &arguments, QJsonArray *array)
{
    const int remaining = remainingMs(report);
    if (remaining <= 0)
        return ReadResult::Deadline;

    const DoctorCommand command =
        probe.run(QStringLiteral("hyprctl"), arguments,
                  qMin(DoctorProbe::CommandTimeoutMs, remaining));
    if (command.timedOut)
        return ReadResult::Deadline;
    if (!command.ok)
        return ReadResult::Unavailable;

    QJsonParseError error{};
    const QJsonDocument document = QJsonDocument::fromJson(command.standardOutput, &error);
    if (error.error != QJsonParseError::NoError || !document.isArray())
        return ReadResult::Unavailable;
    *array = document.array();
    return ReadResult::Ok;
}

DoctorResult hyprlandCheck(const DoctorProbe &probe, const QElapsedTimer &report,
                           LiveState *live)
{
    // Never parse Hyprland configuration: only the live compositor answers.
    if (remainingMs(report) <= 0)
        return {QStringLiteral("hyprland"), Status::Skip,
                QCoreApplication::translate("Doctor", "No Hyprland answer; skipping the check.")};

    const DoctorCommand version = probe.run(
        QStringLiteral("hyprctl"), {QStringLiteral("version")},
        qMin(DoctorProbe::CommandTimeoutMs, remainingMs(report)));
    const QString text = QString::fromUtf8(version.standardOutput);
    if (!version.ok || version.timedOut || !text.contains(QLatin1String("Hyprland")))
        return {QStringLiteral("hyprland"), Status::Skip, noSessionMessage()};

    live->hyprland = true;
    return {QStringLiteral("hyprland"), Status::Ok,
            QCoreApplication::translate("Doctor", "Hyprland is running.")};
}

DoctorResult monitorsCheck(const DoctorProbe &probe, const QElapsedTimer &report,
                           LiveState *live)
{
    const QString id = QStringLiteral("monitors");
    if (!live->hyprland)
        return {id, Status::Skip, noSessionMessage()};

    const ReadResult read = readArray(
        probe, report, {QStringLiteral("monitors"), QStringLiteral("-j")}, &live->monitors);
    if (read == ReadResult::Deadline) {
        return {id, Status::Warn,
                QCoreApplication::translate("Doctor", "No monitor answer inside the deadline; "
                                                      "run `hyprctl monitors -j` by hand.")};
    }
    if (read == ReadResult::Unavailable) {
        return {id, Status::Warn,
                QCoreApplication::translate("Doctor", "Could not read the monitor list; "
                                                      "run `hyprctl monitors -j` by hand.")};
    }
    live->monitorsKnown = true;

    const int count = live->monitors.size();
    if (count == 0) {
        return {id, Status::Warn,
                QCoreApplication::translate(
                    "Doctor", "No monitors reported by the compositor.")};
    }
    if (count > 1) {
        // v1 names one monitor in the rule (docs/06 5.1). A warning is visible
        // without failing the run, and it says what to fix.
        return {id, Status::Warn,
                QCoreApplication::translate(
                    "Doctor", "%1 monitors detected; v1 expects one. Name one monitor in the "
                              "Hyprland rule from `meez setup --print`.")
                    .arg(count)};
    }
    return {id, Status::Ok,
            QCoreApplication::translate("Doctor", "%1 monitor(s) detected.").arg(count)};
}

// The board's own window, by the class the shipped rule matches.
QJsonObject boardClient(const QJsonArray &clients)
{
    for (const QJsonValue &value : clients) {
        const QJsonObject client = value.toObject();
        const QString cls = client.value(QStringLiteral("class")).toString();
        const QString initial = client.value(QStringLiteral("initialClass")).toString();
        if (cls == QLatin1String("meez") || initial == QLatin1String("meez"))
            return client;
    }
    return {};
}

bool readClients(const DoctorProbe &probe, const QElapsedTimer &report, LiveState *live,
                 DoctorResult *failure)
{
    if (live->clientsKnown)
        return true;

    const ReadResult read = readArray(
        probe, report, {QStringLiteral("clients"), QStringLiteral("-j")}, &live->clients);
    if (read == ReadResult::Ok) {
        live->clientsKnown = true;
        return true;
    }

    const QString message =
        read == ReadResult::Deadline
            ? QCoreApplication::translate("Doctor", "No window answer inside the deadline; "
                                                    "run `hyprctl clients -j` by hand.")
            : QCoreApplication::translate("Doctor", "Could not read the window list; "
                                                    "run `hyprctl clients -j` by hand.");
    *failure = {QString(), Status::Skip, message};
    return false;
}

QString monitorName(const LiveState &live, const QJsonObject &client)
{
    const int index = client.value(QStringLiteral("monitor")).toInt();
    if (index < 0 || index >= live.monitors.size())
        return {};
    return live.monitors.at(index).toObject().value(QStringLiteral("name")).toString();
}

DoctorResult placementCheck(const DoctorProbe &probe, const QElapsedTimer &report, LiveState *live)
{
    const QString id = QStringLiteral("placement");
    if (!live->hyprland)
        return {id, Status::Skip, noSessionMessage()};
    if (!live->monitorsKnown)
        return {id, Status::Skip,
                QCoreApplication::translate("Doctor", "No monitor list; placement cannot be "
                                                      "checked.")};

    DoctorResult failure;
    if (!readClients(probe, report, live, &failure))
        return {id, failure.status, failure.message};

    const QJsonObject client = boardClient(live->clients);
    if (client.isEmpty()) {
        // Board stopped is a normal state for a one-shot report (PLAN section 8).
        return {id, Status::Skip,
                QCoreApplication::translate(
                    "Doctor", "The board is not running; start it with `meez` and rerun "
                              "doctor.")};
    }

    const QString monitor = monitorName(*live, client);
    if (monitor.isEmpty()) {
        return {id, Status::Warn,
                QCoreApplication::translate(
                    "Doctor", "The board's monitor is not in the compositor's list; restart "
                              "the board with `meez`.")};
    }

    const QString workspace =
        client.value(QStringLiteral("workspace")).toObject().value(QStringLiteral("name")).toString();
    if (workspace != QLatin1String("home")) {
        return {id, Status::Warn,
                QCoreApplication::translate(
                    "Doctor", "The board is on workspace %1, not home; run `meez show`.")
                    .arg(workspace.isEmpty() ? QStringLiteral("(unnamed)") : workspace)};
    }

    return {id, Status::Ok,
            QCoreApplication::translate("Doctor", "Board is on %1 at workspace home.")
                .arg(monitor)};
}

QString modeWord(int mode)
{
    switch (mode) {
    case 1:
        return QCoreApplication::translate("Doctor", "maximized");
    case 2:
        return QCoreApplication::translate("Doctor", "fullscreen");
    case 3:
        return QCoreApplication::translate("Doctor", "maximized fullscreen");
    default:
        return QCoreApplication::translate("Doctor", "a normal window");
    }
}

DoctorResult windowModeCheck(const DoctorProbe &probe, const QElapsedTimer &report,
                             LiveState *live, const Config &config)
{
    const QString id = QStringLiteral("window-mode");
    if (!live->hyprland)
        return {id, Status::Skip, noSessionMessage()};

    DoctorResult failure;
    if (!readClients(probe, report, live, &failure))
        return {id, failure.status, failure.message};

    const QJsonObject client = boardClient(live->clients);
    if (client.isEmpty()) {
        return {id, Status::Skip,
                QCoreApplication::translate(
                    "Doctor", "The board is not running; start it with `meez` and rerun "
                              "doctor.")};
    }

    const bool wantFullscreen = config.windowMode() == QLatin1String("fullscreen");
    const int expected = wantFullscreen ? 2 : 1;
    const QJsonValue actualValue = client.value(QStringLiteral("fullscreen"));
    const int actual = actualValue.isBool()
                           ? (actualValue.toBool() ? 2 : 0)
                           : actualValue.toInt();

    if (actual == expected) {
        return {id, Status::Ok,
                QCoreApplication::translate("Doctor", "Board window mode matches config: %1.")
                    .arg(modeWord(actual))};
    }
    return {id, Status::Warn,
            QCoreApplication::translate(
                "Doctor", "The board is %1 but config says %2; quit and relaunch meez to "
                          "apply the mode.")
                .arg(modeWord(actual), modeWord(expected))};
}

DoctorResult configCheck(const Config &config, const DoctorPaths &paths)
{
    const QString id = QStringLiteral("config");
    const QString path = paths.configPath.isEmpty() ? config.configPath() : paths.configPath;

    if (!QFileInfo::exists(path)) {
        // A fresh machine has no config yet; first launch seeds it. That is a
        // warning, not a failure, and doctor never creates the file itself (R8).
        return {id, Status::Warn,
                QCoreApplication::translate(
                    "Doctor", "No config file yet; Meez creates it on first launch.")};
    }
    if (!config.isLoaded()) {
        return {id, Status::Fail,
                QCoreApplication::translate(
                    "Doctor", "Could not read %1; fix the JSON or remove the file.")
                    .arg(path)};
    }
    return {id, Status::Ok,
            QCoreApplication::translate("Doctor", "Config loaded from %1.").arg(path)};
}

DoctorResult dataDirsCheck(const Config &config, const DoctorPaths &paths)
{
    const QString id = QStringLiteral("data-dirs");
    const QString dataRoot = paths.dataDirectory.isEmpty()
                                 ? QFileInfo(config.todoPath()).absolutePath()
                                 : paths.dataDirectory;

    const QStringList targets{dataRoot, config.notesDirectory()};
    bool warned = false;
    QString warnMessage;

    for (const QString &path : targets) {
        if (path.isEmpty() || !QDir::isAbsolutePath(path)) {
            return {id, Status::Fail,
                    QCoreApplication::translate("Doctor",
                                                "%1 is not a usable path; use an absolute path.")
                        .arg(path.isEmpty() ? QStringLiteral("(empty)") : path)};
        }

        const QFileInfo info(path);
        if (!info.exists()) {
            if (!warned) {
                warned = true;
                warnMessage = QCoreApplication::translate(
                                  "Doctor", "%1 does not exist yet; Meez creates it when needed.")
                                  .arg(path);
            }
            continue;
        }
        if (!info.isDir() || !info.isWritable()) {
            return {id, Status::Fail,
                    QCoreApplication::translate(
                        "Doctor", "%1 is not writable; fix its permissions or move the data "
                                  "directory.")
                        .arg(path)};
        }
    }

    if (warned)
        return {id, Status::Warn, warnMessage};
    return {id, Status::Ok,
            QCoreApplication::translate("Doctor", "Data directories are writable.")};
}

DoctorResult barSpaceCheck(LiveState *live, const Config &config)
{
    const QString id = QStringLiteral("bar-space");
    if (!live->hyprland)
        return {id, Status::Skip, noSessionMessage()};
    if (!live->monitorsKnown)
        return {id, Status::Skip,
                QCoreApplication::translate("Doctor", "No monitor list; bar space cannot be "
                                                      "checked.")};

    // `reserved` is Hyprland's four-sided bar exclusive area per monitor; the
    // order does not matter because only the total is reported.
    int reserved = 0;
    for (const QJsonValue &value : live->monitors) {
        const QJsonArray sides = value.toObject().value(QStringLiteral("reserved")).toArray();
        for (const QJsonValue &side : sides)
            reserved += side.toInt();
    }

    if (reserved > 0) {
        return {id, Status::Ok,
                QCoreApplication::translate("Doctor", "%1 px reserved for bars.").arg(reserved)};
    }
    if (config.windowMode() == QLatin1String("fullscreen")) {
        return {id, Status::Ok,
                QCoreApplication::translate(
                    "Doctor", "Fullscreen covers the bar by design; no reserved area needed.")};
    }
    return {id, Status::Warn,
            QCoreApplication::translate(
                "Doctor", "No bar reserved area; a maximized board fills the monitor. Reserve "
                          "space in the bar or use `window.mode` fullscreen.")};
}

DoctorResult fontsCheck(const DoctorPaths &paths)
{
    const QString id = QStringLiteral("fonts");

    // Registering the qrc is not a GUI font database: the check only asks whether
    // the two faces shipped inside the binary. That is the packaging truth R7
    // names, and it works from `meez doctor` on a headless machine.
    MeezFonts::ensureRegistered();
    const bool regular = QFile::exists(QStringLiteral(":/fonts/Vazirmatn-Regular.ttf"));
    const bool bold = QFile::exists(QStringLiteral(":/fonts/Vazirmatn-Bold.ttf"));
    if (!regular || !bold) {
        return {id, Status::Fail,
                QCoreApplication::translate(
                    "Doctor", "Bundled Vazirmatn Regular/Bold is missing; reinstall meez.")};
    }

    QString licence = paths.fontLicensePath;
    if (licence.isEmpty()) {
        const QString prefix = QDir(QCoreApplication::applicationDirPath())
                                   .absoluteFilePath(QStringLiteral(".."));
        licence = QDir::cleanPath(prefix
                                  + QStringLiteral("/share/licenses/meez/Vazirmatn-OFL-1.1"));
    }
    if (!QFile::exists(licence)) {
        return {id, Status::Fail,
                QCoreApplication::translate(
                    "Doctor", "The Vazirmatn OFL licence is missing from %1; reinstall meez.")
                    .arg(licence)};
    }

    return {id, Status::Ok,
            QCoreApplication::translate(
                "Doctor", "Bundled Vazirmatn Regular/Bold and the OFL licence are installed.")};
}

DoctorResult localeCheck(const Config &config, const DoctorPaths &paths)
{
    const QString id = QStringLiteral("locale");
    if (!config.isLoaded()) {
        return {id, Status::Skip,
                QCoreApplication::translate(
                    "Doctor", "No loaded config; the interface locale falls back to English.")};
    }

    const QString code = config.locale();
    if (code != QLatin1String("fa")) {
        return {id, Status::Ok,
                QCoreApplication::translate("Doctor", "Interface locale: %1.").arg(code)};
    }

    const QString catalogue = paths.translationsPath.isEmpty()
                                  ? QStringLiteral(":/i18n/meez_fa.qm")
                                  : paths.translationsPath;
    if (!QFileInfo::exists(catalogue)) {
        return {id, Status::Fail,
                QCoreApplication::translate(
                    "Doctor", "Locale is fa but the Persian catalogue is missing; reinstall "
                              "meez so %1 ships.")
                    .arg(catalogue)};
    }
    return {id, Status::Ok,
            QCoreApplication::translate("Doctor", "Interface locale: fa (Persian catalogue "
                                                  "present).")};
}

} // namespace

DoctorCommand DoctorProbe::spawn(const QString &program, const QStringList &arguments,
                                 int timeoutMs) const
{
    DoctorCommand command;
    QElapsedTimer timer;
    timer.start();
    QProcess process;
    process.start(program, arguments);
    if (!process.waitForStarted(timeoutMs)) {
        command.standardError = process.errorString().toUtf8();
        return command;
    }

    // A child that starts but does not finish is killed, never waited on past the
    // timeout: the startup time is subtracted from the same budget. The short
    // grace wait collects whatever it wrote first.
    const int remaining = qMax(1, timeoutMs - static_cast<int>(timer.elapsed()));
    if (!process.waitForFinished(remaining)) {
        process.kill();
        process.waitForFinished(100);
        command.timedOut = true;
        command.standardOutput = process.readAllStandardOutput();
        command.standardError = process.readAllStandardError();
        return command;
    }

    command.ok = process.exitStatus() == QProcess::NormalExit;
    command.exitCode = process.exitCode();
    command.standardOutput = process.readAllStandardOutput();
    command.standardError = process.readAllStandardError();
    return command;
}

DoctorCommand DoctorProbe::run(const QString &program, const QStringList &arguments,
                               int timeoutMs) const
{
    return spawn(program, arguments, timeoutMs);
}

QVector<DoctorResult> runChecks(const DoctorProbe &probe, const Config &config,
                                const DoctorPaths &paths)
{
    QElapsedTimer report;
    report.start();

    QVector<DoctorResult> results;
    LiveState live;

    // R7's fixed order: hyprland, monitors, placement, window-mode, config,
    // data-dirs, fonts, bar-space, locale. Every value below comes from live
    // `hyprctl` output or a local file; no Hyprland configuration is parsed.
    const DoctorResult hyprland = hyprlandCheck(probe, report, &live);
    results.append(hyprland);
    results.append(monitorsCheck(probe, report, &live));
    results.append(placementCheck(probe, report, &live));
    results.append(windowModeCheck(probe, report, &live, config));

    results.append(configCheck(config, paths));
    results.append(dataDirsCheck(config, paths));

    results.append(fontsCheck(paths));

    results.append(barSpaceCheck(&live, config));
    results.append(localeCheck(config, paths));

    return results;
}

QString renderText(const QVector<DoctorResult> &results)
{
    QString version = QCoreApplication::applicationVersion();
    if (version.isEmpty())
        version = QStringLiteral("0.1.0");

    QString text;
    text += QStringLiteral("meez %1\n").arg(version);
    text += QStringLiteral("Qt %1\n").arg(QString::fromLatin1(qVersion()));
    text += QCoreApplication::translate("Doctor", "config: %1").arg(defaultConfigPath());
    text += QStringLiteral("\n\n");

    int ok = 0;
    int warn = 0;
    int fail = 0;
    int skip = 0;
    for (const DoctorResult &result : results) {
        switch (result.status) {
        case Status::Ok:
            ++ok;
            break;
        case Status::Warn:
            ++warn;
            break;
        case Status::Fail:
            ++fail;
            break;
        case Status::Skip:
            ++skip;
            break;
        }
        text += QStringLiteral("%1 %2 %3\n")
                    .arg(statusWord(result.status))
                    .arg(result.id)
                    .arg(result.message);
    }

    text += QLatin1Char('\n');
    text += QCoreApplication::translate("Doctor",
                                        "summary: %1 ok, %2 warn, %3 fail, %4 skip")
                .arg(ok)
                .arg(warn)
                .arg(fail)
                .arg(skip);
    text += QLatin1Char('\n');
    return text;
}

int exitCode(const QVector<DoctorResult> &results)
{
    for (const DoctorResult &result : results) {
        if (result.status == Status::Fail)
            return 1;
    }
    return 0;
}
