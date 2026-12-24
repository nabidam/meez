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
// report passes 1500 ms. Tests override run() with recorded fixtures.
class DoctorProbe
{
public:
    DoctorProbe() = default;
    virtual ~DoctorProbe() = default;

    DoctorProbe(const DoctorProbe &) = delete;
    DoctorProbe &operator=(const DoctorProbe &) = delete;

    virtual DoctorCommand run(const QString &program, const QStringList &arguments) const;
};

// The fixed ids, in the fixed order R7 names. U1 computes hyprland, monitors,
// config and data-dirs; the other five render as Skip, so the output shape never
// changes again. U4 and U6 fill them in.
QVector<DoctorResult> runChecks(const DoctorProbe &probe, const Config &config,
                                const DoctorPaths &paths);

// Header (version, Qt, config path), one "<status> <id> <message>" line per
// check, then a summary. No colour and no terminal control characters.
QString renderText(const QVector<DoctorResult> &results);

// 0 when no check fails, 1 when any does. Warnings and skips never fail.
int exitCode(const QVector<DoctorResult> &results);
