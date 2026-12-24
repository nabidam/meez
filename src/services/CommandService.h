#pragma once

#include <QHash>
#include <QObject>
#include <QString>
#include <QVariantMap>

class QProcess;
class QTimer;

// The command card's one execution path (R5, R6). The board owns one instance; a
// card identifies its command by widget id and stores the command string, its
// interval and the output format in its own settings.
//
// Meez adds no shell: the string is split exactly like QProcess::splitCommand(),
// a leading "~" is expanded for the program only, and the arguments are passed
// verbatim. Each run is its own process group, times out at five seconds and is
// killed as a group; the first 64 KiB of stdout are retained while the rest is
// read and discarded so a flooding child never blocks on a full pipe, and stderr
// is captured but never rendered. The interval floor is 30 s and nothing runs
// while the board is hidden (docs/06-architecture.md section 7.1).
//
// Output is data: it is plain text, never digit-converted and never markup. JSON
// mode accepts one object with an "output" field (string, number or boolean).
class CommandService : public QObject
{
    Q_OBJECT

public:
    explicit CommandService(QObject *parent = nullptr);
    ~CommandService() override;

    // Validates and stores a card's command, then starts its interval. A newline,
    // a NUL or a command over 1024 UTF-8 bytes is refused and the card keeps what
    // it had (stateFor() carries the reason while the card stays empty); an empty
    // command refuses to store anything runnable and clears the card, so a
    // cleared field stops the interval instead of leaving the old command
    // running.
    Q_INVOKABLE void configure(const QString &cardId, const QString &command,
                               int interval, const QString &format);

    // {status, output, exitCode, truncated, message, lastRunIso}; status is one of
    // empty, idle, running, ok, error, timeout, formatError. Never creates state.
    Q_INVOKABLE QVariantMap stateFor(const QString &cardId) const;

    // Runs now. A no-op while inactive, while a run is already in flight, or for
    // a card with no command.
    Q_INVOKABLE void refresh(const QString &cardId);

    // Bound to the window's visibility (visible && not minimized), never focus.
    // Hiding stops every interval, kills every run in flight with the same group
    // kill the timeout uses, and starts nothing; showing restarts the intervals
    // and runs a card that has never run.
    Q_INVOKABLE void setActive(bool active);

    // Empty, a newline (or CR), a NUL, or more than 1024 UTF-8 bytes is refused
    // with a translated reason.
    static bool validateCommand(const QString &command, QString *error);

    // R5: the interval floor is 30 s, the ceiling is one day.
    static int clampInterval(int seconds);

signals:
    void statesChanged();
    void error(const QString &cardId, const QString &message);

private:
    struct Entry
    {
        QString command;
        int interval = 300;
        QString format = QStringLiteral("text");
        QString status = QStringLiteral("empty");
        QString output;
        int exitCode = 0;
        bool truncated = false;
        QString message;
        QString lastRunIso;
        // What the run collected; the retained prefix plus a truncation flag is
        // the only form stdout ever takes.
        QByteArray stdoutBytes;
        QByteArray stderrBytes;
        bool timedOut = false;
        // A run killed because the board went hidden; finish() reports it as a
        // stopped run rather than a success or a crash.
        bool stopped = false;
        QProcess *process = nullptr;
        QTimer *timer = nullptr;
    };

    Entry &entryFor(const QString &cardId);
    void ensureTimer(const QString &cardId);
    void applyInterval(Entry &entry);
    void startRun(const QString &cardId);
    void drainStdout(Entry &entry);
    void drainStderr(Entry &entry);
    void appendStdout(Entry &entry, const QByteArray &chunk);
    void appendStderr(Entry &entry, const QByteArray &chunk);
    void finish(const QString &cardId);
    static void killProcessGroup(QProcess *process);

    QHash<QString, Entry> m_cards;
    bool m_active = true;
};
