#include "services/CommandService.h"

#include <QDateTime>
#include <QDir>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QJsonValue>
#include <QProcess>
#include <QTimer>

#include <algorithm>

#if defined(Q_OS_UNIX)
#include <csignal>
#include <unistd.h>
#endif

namespace {

// R5 and docs/06-architecture.md section 7.1: five seconds, a group kill, the
// first 64 KiB of stdout, and an interval floor of 30 s with a one-day ceiling.
constexpr int kTimeoutMs = 5000;
constexpr int kMaxOutputBytes = 65536;
constexpr int kMinIntervalSeconds = 30;
constexpr int kMaxIntervalSeconds = 86400;

QString isoNow()
{
    return QDateTime::currentDateTime().toString(Qt::ISODate);
}

} // namespace

CommandService::CommandService(QObject *parent)
    : QObject(parent)
{
}

CommandService::~CommandService()
{
    // No child may outlive the board. killing the group here also catches a run
    // that a quit interrupted; QProcess's own destructor then reaps the leader.
    for (Entry &entry : m_cards) {
        if (entry.process)
            killProcessGroup(entry.process);
    }
}

bool CommandService::validateCommand(const QString &command, QString *error)
{
    QString refusal;
    if (command.contains(QLatin1Char('\n')) || command.contains(QLatin1Char('\r'))) {
        refusal = tr("The command must be a single line.");
    } else if (command.contains(QChar(0))) {
        refusal = tr("The command cannot contain a NUL character.");
    } else if (command.toUtf8().size() > 1024) {
        refusal = tr("The command must be at most 1024 bytes.");
    } else if (QProcess::splitCommand(command).isEmpty()) {
        // An empty or whitespace-only string is not a program: nothing to run.
        refusal = tr("Enter a command to run.");
    }

    if (error)
        *error = refusal;
    return refusal.isEmpty();
}

int CommandService::clampInterval(int seconds)
{
    return std::clamp(seconds, kMinIntervalSeconds, kMaxIntervalSeconds);
}

CommandService::Entry &CommandService::entryFor(const QString &cardId)
{
    return m_cards[cardId];
}

void CommandService::ensureTimer(const QString &cardId)
{
    Entry &entry = entryFor(cardId);
    if (entry.timer)
        return;
    entry.timer = new QTimer(this);
    // A periodic timer, so a slow run never stacks: startRun() refuses while one
    // process for the card is still in flight.
    entry.timer->setInterval(clampInterval(entry.interval) * 1000);
    connect(entry.timer, &QTimer::timeout, this, [this, cardId] { startRun(cardId); });
}

void CommandService::applyInterval(Entry &entry)
{
    if (entry.timer)
        entry.timer->setInterval(clampInterval(entry.interval) * 1000);
}

void CommandService::configure(const QString &cardId, const QString &command, int interval,
                               const QString &format)
{
    if (cardId.isEmpty())
        return;

    QString problem;
    if (!validateCommand(command, &problem)) {
        Entry &entry = entryFor(cardId);
        const bool wasRunnable = !entry.command.isEmpty()
                                 || entry.status != QLatin1String("empty");
        if (command.trimmed().isEmpty()) {
            // A cleared field (or a removed card, which clears itself) stops the
            // interval; nothing invalid was stored, and the old command must not
            // keep running behind the user's back.
            if (entry.process) {
                killProcessGroup(entry.process);
                entry.process->deleteLater();
                entry.process = nullptr;
            }
            if (entry.timer)
                entry.timer->stop();
            entry.command.clear();
            entry.output.clear();
            entry.exitCode = 0;
            entry.truncated = false;
            entry.message.clear();
            entry.lastRunIso.clear();
            entry.timedOut = false;
            entry.stopped = false;
            entry.stdoutBytes.clear();
            entry.stderrBytes.clear();
            entry.status = QStringLiteral("empty");
            if (wasRunnable)
                emit statesChanged();
        } else {
            // A refused value is not stored, but the card still has to say why:
            // stateFor() carries the sentence while the card stays empty.
            entry.message = problem;
            emit statesChanged();
        }
        emit error(cardId, problem);
        return;
    }

    ensureTimer(cardId);
    Entry &entry = entryFor(cardId);

    const QString chosen = format == QLatin1String("json") ? QStringLiteral("json")
                                                           : QStringLiteral("text");
    const int seconds = clampInterval(interval);

    // The board calls configure() on creation and on every settings save. A
    // repeated call with the same values must not start a second run.
    if (entry.command == command && entry.interval == seconds && entry.format == chosen) {
        if (m_active && entry.timer) {
            applyInterval(entry);
            entry.timer->start();
            if (entry.status == QLatin1String("idle") && !entry.process)
                startRun(cardId);
        }
        return;
    }

    // A changed command supersedes an in-flight run: its result describes the
    // previous command and would be a lie about the new one.
    if (entry.process) {
        killProcessGroup(entry.process);
        entry.process->deleteLater();
        entry.process = nullptr;
    }
    entry.command = command;
    entry.interval = seconds;
    entry.format = chosen;
    entry.status = QStringLiteral("idle");
    entry.output.clear();
    entry.exitCode = 0;
    entry.truncated = false;
    entry.message.clear();
    entry.lastRunIso.clear();
    entry.timedOut = false;
    entry.stdoutBytes.clear();
    entry.stderrBytes.clear();
    emit statesChanged();

    if (!m_active)
        return;
    applyInterval(entry);
    entry.timer->start();
    startRun(cardId);
}

QVariantMap CommandService::stateFor(const QString &cardId) const
{
    const auto it = m_cards.constFind(cardId);
    if (it == m_cards.constEnd()) {
        return {
            {QStringLiteral("status"), QStringLiteral("empty")},
            {QStringLiteral("output"), QString()},
            {QStringLiteral("exitCode"), 0},
            {QStringLiteral("truncated"), false},
            {QStringLiteral("message"), QString()},
            {QStringLiteral("lastRunIso"), QString()},
        };
    }

    const Entry &entry = it.value();
    return {
        {QStringLiteral("status"), entry.status},
        {QStringLiteral("output"), entry.output},
        {QStringLiteral("exitCode"), entry.exitCode},
        {QStringLiteral("truncated"), entry.truncated},
        {QStringLiteral("message"), entry.message},
        {QStringLiteral("lastRunIso"), entry.lastRunIso},
    };
}

void CommandService::refresh(const QString &cardId)
{
    if (!m_active)
        return;

    const auto it = m_cards.constFind(cardId);
    if (it == m_cards.constEnd() || it->command.isEmpty() || it->process)
        return;
    startRun(cardId);
}

void CommandService::setActive(bool active)
{
    if (m_active == active)
        return;
    m_active = active;

    const QStringList ids = m_cards.keys();
    for (const QString &cardId : ids) {
        auto it = m_cards.find(cardId);
        if (it == m_cards.end())
            continue;
        Entry &entry = it.value();

        if (!active) {
            // R5/R12: hiding the board stops every interval and kills every run
            // in flight, as a group, with the same kill the timeout uses. A run
            // that survived the hide would keep writing while nothing is shown.
            if (entry.timer)
                entry.timer->stop();
            if (entry.process) {
                // A process that already exited will be finalized by its queued
                // finished signal as the run it was, not as a cancellation.
                if (entry.process->state() != QProcess::NotRunning) {
                    entry.stopped = true;
                    killProcessGroup(entry.process);
                }
            }
            continue;
        }

        if (entry.command.isEmpty())
            continue;
        applyInterval(entry);
        if (entry.timer)
            entry.timer->start();
        // One run for a card configured while hidden, or for a relaunch; a card
        // that has already run waits for its interval.
        if (entry.status == QLatin1String("idle") && !entry.process)
            startRun(cardId);
    }
}

void CommandService::startRun(const QString &cardId)
{
    if (!m_active)
        return;

    auto it = m_cards.find(cardId);
    if (it == m_cards.end() || it->command.isEmpty() || it->process)
        return;
    Entry &entry = it.value();

    QStringList parts = QProcess::splitCommand(entry.command);
    if (parts.isEmpty())
        return;
    QString program = parts.takeFirst();
    if (program.startsWith(QLatin1Char('~'))) {
        // R5: a leading "~" is expanded for the program only. Arguments are
        // passed exactly as the user wrote them, and no shell ever sees either.
        program = QDir::homePath() + program.mid(1);
    }

    auto *process = new QProcess(this);
#if defined(Q_OS_UNIX)
    // Its own session and process group: a group kill reaches a forked child.
    process->setChildProcessModifier([] { ::setsid(); });
#endif
    process->setProgram(program);
    process->setArguments(parts);

    entry.process = process;
    entry.stdoutBytes.clear();
    entry.stderrBytes.clear();
    entry.truncated = false;
    entry.timedOut = false;
    entry.stopped = false;
    entry.message.clear();
    entry.exitCode = 0;
    entry.status = QStringLiteral("running");
    entry.lastRunIso = isoNow();
    emit statesChanged();

    // Every callback checks that this process is still the card's current one: a
    // configure() that replaced the command kills the old process, whose queued
    // finished signal must not finalize the new run.
    connect(process, &QProcess::readyReadStandardOutput, this, [this, cardId, process] {
        auto current = m_cards.find(cardId);
        if (current != m_cards.end() && current->process == process)
            drainStdout(current.value());
    });
    connect(process, &QProcess::readyReadStandardError, this, [this, cardId, process] {
        auto current = m_cards.find(cardId);
        if (current != m_cards.end() && current->process == process)
            drainStderr(current.value());
    });
    connect(process, &QProcess::finished, this,
            [this, cardId, process](int, QProcess::ExitStatus) {
                auto current = m_cards.find(cardId);
                if (current != m_cards.end() && current->process == process)
                    finish(cardId);
            });
    connect(process, &QProcess::errorOccurred, this,
            [this, cardId, process](QProcess::ProcessError reason) {
                if (reason != QProcess::FailedToStart)
                    return;
                auto current = m_cards.find(cardId);
                if (current != m_cards.end() && current->process == process)
                    finish(cardId);
            });

    // The five-second deadline is per run and lives with its process.
    auto *deadline = new QTimer(process);
    deadline->setSingleShot(true);
    deadline->setInterval(kTimeoutMs);
    connect(deadline, &QTimer::timeout, this, [this, cardId, process] {
        auto current = m_cards.find(cardId);
        if (current == m_cards.end() || current->process != process)
            return;
        current->timedOut = true;
        killProcessGroup(current->process);
    });
    deadline->start();

    process->start();
}

void CommandService::appendStdout(Entry &entry, const QByteArray &chunk)
{
    if (chunk.isEmpty())
        return;
    const qsizetype room = kMaxOutputBytes - entry.stdoutBytes.size();
    if (room > 0)
        entry.stdoutBytes.append(chunk.constData(), std::min(room, chunk.size()));
    if (chunk.size() > room)
        entry.truncated = true;
}

void CommandService::drainStdout(Entry &entry)
{
    if (!entry.process)
        return;
    // Always read: the bytes past the cap are discarded rather than left in the
    // pipe, so a flooding child never blocks on a full buffer.
    appendStdout(entry, entry.process->readAllStandardOutput());
}

void CommandService::drainStderr(Entry &entry)
{
    if (!entry.process)
        return;
    // Captured, bounded, and never rendered: stderr is diagnostics, not data.
    appendStderr(entry, entry.process->readAllStandardError());
}

void CommandService::appendStderr(Entry &entry, const QByteArray &chunk)
{
    if (chunk.isEmpty())
        return;
    const qsizetype room = kMaxOutputBytes - entry.stderrBytes.size();
    if (room > 0)
        entry.stderrBytes.append(chunk.constData(), std::min(room, chunk.size()));
}

void CommandService::finish(const QString &cardId)
{
    auto it = m_cards.find(cardId);
    if (it == m_cards.end() || !it->process)
        return;

    QProcess *process = it->process;
    it->process = nullptr;
    Entry &entry = it.value();

    // Drain whatever the last readiness signal left in either pipe before the
    // process object goes away.
    appendStdout(entry, process->readAllStandardOutput());
    appendStderr(entry, process->readAllStandardError());

    const bool timedOut = entry.timedOut;
    const bool stopped = entry.stopped;
    const bool started = process->error() != QProcess::FailedToStart;
    const int code = process->exitCode();
    const bool crashed = process->exitStatus() == QProcess::CrashExit;
    process->deleteLater();

    entry.timedOut = false;
    entry.stopped = false;
    entry.exitCode = started ? code : -1;

    if (timedOut) {
        // R6: its own line, with whatever stdout arrived before the kill.
        entry.status = QStringLiteral("timeout");
        entry.output = QString::fromUtf8(entry.stdoutBytes);
        entry.message = tr("The command timed out after 5 seconds.");
        emit statesChanged();
        return;
    }

    if (stopped) {
        // Hidden-board cancel: the group kill is the same one the deadline uses,
        // so the state must read as a stopped run, never as a success. The
        // retained stdout stays visible, like a timeout's.
        entry.status = QStringLiteral("error");
        entry.exitCode = -1;
        entry.output = QString::fromUtf8(entry.stdoutBytes);
        entry.message = tr("The command was stopped because the board is hidden.");
        emit statesChanged();
        return;
    }

    if (!started) {
        entry.status = QStringLiteral("error");
        entry.output.clear();
        entry.message = tr("Could not start the command.");
        emit error(cardId, entry.message);
        emit statesChanged();
        return;
    }

    // JSON mode is one object with an output field; text mode is the bytes as
    // written. Neither path converts digits or renders markup.
    QString rendered;
    bool parsed = true;
    if (entry.format == QLatin1String("json")) {
        QJsonParseError parseError{};
        const QJsonDocument document = QJsonDocument::fromJson(entry.stdoutBytes, &parseError);
        const QJsonValue output = document.isObject()
                                      ? document.object().value(QStringLiteral("output"))
                                      : QJsonValue();
        if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
            parsed = false;
        } else if (output.isString()) {
            rendered = output.toString();
        } else if (output.isDouble()) {
            rendered = QString::number(output.toDouble(), 'g', 15);
        } else if (output.isBool()) {
            rendered = output.toBool() ? QStringLiteral("true") : QStringLiteral("false");
        } else {
            parsed = false;
        }
        entry.output = parsed ? rendered : QString::fromUtf8(entry.stdoutBytes);
    } else {
        entry.output = QString::fromUtf8(entry.stdoutBytes);
    }

    if (crashed) {
        entry.status = QStringLiteral("error");
        entry.message = tr("The command crashed.");
    } else if (code != 0) {
        // R6: available stdout plus the exit code, never a traceback.
        entry.status = QStringLiteral("error");
        entry.message = tr("Exited with code %1.").arg(code);
    } else if (!parsed) {
        entry.status = QStringLiteral("formatError");
        entry.message = tr("The output is not one JSON object with an output field.");
    } else {
        entry.status = QStringLiteral("ok");
        entry.message.clear();
    }
    emit statesChanged();
}

void CommandService::killProcessGroup(QProcess *process)
{
    if (!process)
        return;
#if defined(Q_OS_UNIX)
    // The child is a session leader (setChildProcessModifier above), so its
    // process group id is its pid and a negative pid kills the group, background
    // grandchildren included.
    const qint64 pid = process->processId();
    if (pid > 0)
        ::kill(-static_cast<pid_t>(pid), SIGKILL);
#endif
    process->kill();
}
