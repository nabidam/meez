#pragma once

#include <QByteArray>
#include <QString>
#include <QStringList>
#include <QVector>

class Config;

// One check line. The status words are the CLI vocabulary R7 fixes; they are not
// translated because scripts parse them.
enum class Status
{
    Ok,
    Warn,
    Fail,
    Skip,
};

struct DoctorResult
{
    QString id;
    Status status = Status::Skip;
    QString message;
};

// Everything runChecks() needs to know about the machine, injected so the tests
// never depend on the developer's real config tree.
struct DoctorPaths
{
    QString configPath;
    QString dataDirectory;
    // The Persian catalogue a locale check looks for. Empty means the embedded
    // resource ":/i18n/meez_fa.qm"; tests point it at a temp file so the check can
    // be pinned without a built translation resource.
    QString translationsPath;
    // The installed Vazirmatn OFL text. Empty means <prefix>/share/licenses/
    // meez/Vazirmatn-OFL-1.1 beside the binary; tests point it at a temp file.
    QString fontLicensePath;
};

// One finished child process. `ok` means it started and exited normally inside
// the per-command timeout; a timeout is a result, never a hang.
struct DoctorCommand
{
    bool ok = false;
    bool timedOut = false;
    int exitCode = -1;
    QByteArray standardOutput;
    QByteArray standardError;
};

// The only thing that spawns a process for doctor. The real implementation runs
// hyprctl with a 750 ms timeout; runChecks() also stops probing once the whole
// report passes 1500 ms. Tests override run() and reuse spawn() with a runner
// that sleeps, so the same kill path is under test.
class DoctorProbe
{
public:
    static constexpr int CommandTimeoutMs = 750;
    static constexpr int ReportDeadlineMs = 1500;

    DoctorProbe() = default;
    virtual ~DoctorProbe() = default;

    DoctorProbe(const DoctorProbe &) = delete;
    DoctorProbe &operator=(const DoctorProbe &) = delete;

    // timeoutMs is never larger than the time left before ReportDeadlineMs, so a
    // slow first answer cannot push the report past its budget.
    virtual DoctorCommand run(const QString &program, const QStringList &arguments,
                              int timeoutMs = CommandTimeoutMs) const;

protected:
    // One bounded QProcess. run() uses it for hyprctl; the perf-budget test uses
    // it for a runner that sleeps past both deadlines.
    DoctorCommand spawn(const QString &program, const QStringList &arguments,
                        int timeoutMs) const;
};

// The fixed ids, in the fixed order R7 names: hyprland, monitors, placement,
// window-mode, config, data-dirs, fonts, bar-space, locale. No check parses
// Hyprland configuration. fonts is a packaging check: the two embedded faces
// plus the installed OFL licence, without opening a GUI font database.
QVector<DoctorResult> runChecks(const DoctorProbe &probe, const Config &config,
                                const DoctorPaths &paths);

// Header (version, Qt, config path), one "<status> <id> <message>" line per
// check, then a summary. No colour and no terminal control characters.
QString renderText(const QVector<DoctorResult> &results);

// 0 when no check fails, 1 when any does. Warnings and skips never fail.
int exitCode(const QVector<DoctorResult> &results);
