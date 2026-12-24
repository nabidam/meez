#include "app/Doctor.h"

#include "core/Config.h"

#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QStandardPaths>

namespace {

constexpr int kCommandTimeoutMs = 750;
constexpr int kReportDeadlineMs = 1500;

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

QString laterUnitMessage()
{
    return QCoreApplication::translate("Doctor", "Not checked yet; lands in a later unit.");
}

QString defaultConfigPath()
{
    // The same rule as Config::configPath(): applicationName is "meez" and no
    // organization name is set, so this is ~/.config/meez/config.json.
    return QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation)
           + QStringLiteral("/config.json");
}

DoctorResult hyprlandCheck(const DoctorProbe &probe, const QElapsedTimer &report)
{
    // Never parse Hyprland configuration: only the live compositor answers.
    if (report.elapsed() >= kReportDeadlineMs)
        return {QStringLiteral("hyprland"), Status::Skip,
                QCoreApplication::translate("Doctor", "No Hyprland answer; skipping the check.")};

    const DoctorCommand version = probe.run(QStringLiteral("hyprctl"),
                                            {QStringLiteral("version")});
    const QString text = QString::fromUtf8(version.standardOutput);
    if (!version.ok || !text.contains(QLatin1String("Hyprland"))) {
        return {QStringLiteral("hyprland"), Status::Skip,
                QCoreApplication::translate(
                    "Doctor", "No Hyprland session; compositor checks are skipped.")};
    }
    return {QStringLiteral("hyprland"), Status::Ok,
            QCoreApplication::translate("Doctor", "Hyprland is running.")};
}

DoctorResult monitorsCheck(const DoctorProbe &probe, const QElapsedTimer &report, bool hyprland)
{
    const QString id = QStringLiteral("monitors");
    if (!hyprland) {
        return {id, Status::Skip,
                QCoreApplication::translate(
                    "Doctor", "No Hyprland session; compositor checks are skipped.")};
    }
    if (report.elapsed() >= kReportDeadlineMs)
        return {id, Status::Warn,
                QCoreApplication::translate("Doctor", "Could not read the monitor list.")};

    const DoctorCommand command = probe.run(QStringLiteral("hyprctl"),
                                            {QStringLiteral("monitors"), QStringLiteral("-j")});
    if (!command.ok || command.timedOut) {
        return {id, Status::Warn,
                QCoreApplication::translate("Doctor", "Could not read the monitor list.")};
    }

    const QJsonDocument document = QJsonDocument::fromJson(command.standardOutput);
    if (!document.isArray()) {
        return {id, Status::Warn,
                QCoreApplication::translate("Doctor", "Could not read the monitor list.")};
    }
    const int count = document.array().size();
    if (count == 0) {
        return {id, Status::Warn,
                QCoreApplication::translate(
                    "Doctor", "No monitors reported by the compositor.")};
    }
    return {id, Status::Ok,
            QCoreApplication::translate("Doctor", "%1 monitor(s) detected.").arg(count)};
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
                    QCoreApplication::translate("Doctor", "%1 is not a usable path.")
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
                    QCoreApplication::translate("Doctor", "%1 is not writable.").arg(path)};
        }
    }

    if (warned)
        return {id, Status::Warn, warnMessage};
    return {id, Status::Ok,
            QCoreApplication::translate("Doctor", "Data directories are writable.")};
}

} // namespace

DoctorCommand DoctorProbe::run(const QString &program, const QStringList &arguments) const
{
    DoctorCommand command;
    QProcess process;
    process.start(program, arguments);
    if (!process.waitForStarted(kCommandTimeoutMs)) {
        command.standardError = process.errorString().toUtf8();
        return command;
    }
    if (!process.waitForFinished(kCommandTimeoutMs)) {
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

QVector<DoctorResult> runChecks(const DoctorProbe &probe, const Config &config,
                                const DoctorPaths &paths)
{
    QElapsedTimer report;
    report.start();

    QVector<DoctorResult> results;

    // R7's fixed order: hyprland, monitors, placement, window-mode, config,
    // data-dirs, fonts, bar-space, locale.
    const DoctorResult hyprland = hyprlandCheck(probe, report);
    const bool hyprlandRunning = hyprland.status == Status::Ok;
    results.append(hyprland);
    results.append(monitorsCheck(probe, report, hyprlandRunning));

    // U4 fills these four; U6 fills fonts. Rendering them now means scripts see
    // the same nine ids from the first unit onward.
    results.append({QStringLiteral("placement"), Status::Skip, laterUnitMessage()});
    results.append({QStringLiteral("window-mode"), Status::Skip, laterUnitMessage()});

    results.append(configCheck(config, paths));
    results.append(dataDirsCheck(config, paths));

    results.append({QStringLiteral("fonts"), Status::Skip, laterUnitMessage()});
    results.append({QStringLiteral("bar-space"), Status::Skip, laterUnitMessage()});
    results.append({QStringLiteral("locale"), Status::Skip, laterUnitMessage()});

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
