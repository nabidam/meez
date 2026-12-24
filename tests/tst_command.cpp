#include "services/CommandService.h"

#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

#if defined(Q_OS_UNIX)
#include <csignal>
#include <unistd.h>
#endif

// R5 and R6 without a window: the real service, real child processes and the
// real limits. Nothing here touches the network, a compositor or a user file;
// every scratch path lives in the test's own temporary directory.
class TestCommand : public QObject
{
    Q_OBJECT

private slots:
    void runRendersStdoutAndState();
    void emptyNewlineNulAndOversizeAreRejected();
    void tildeExpandsForTheProgramOnly();
    void repeatedConfigureDoesNotRunTwice();
    void intervalFloorAndInactiveBoard();
    void hideDuringRunKillsTheGroupAndStartsNothing();
    void floodIsTruncatedAndDrained();
    void timeoutKillsTheForkedChild();
    void stderrIsCapturedAndNeverRendered();
    void nonZeroExitShowsOutputAndCode();
    void jsonModeRendersOneObject();
    void jsonModeRejectsAnythingElse();
    void persianOutputIsByteIdentical();
    void emptyCommandClearsAndStops();
    void outputStatesAreExposed();
    void stderrOnlyFailureStaysHidden();
};

namespace {

QVariantMap awaitStatus(CommandService &service, const QString &cardId, const QString &status,
                        int timeoutMs = 8000)
{
    QElapsedTimer elapsed;
    elapsed.start();
    while (elapsed.elapsed() < timeoutMs) {
        const QVariantMap state = service.stateFor(cardId);
        if (state.value(QStringLiteral("status")).toString() == status)
            return state;
        QTest::qWait(10);
    }
    return service.stateFor(cardId);
}

// A command that appends one byte per run to `counter`, run through the user's
// own `sh -c`: Meez adds no shell, so a redirection is explicit user text.
// QProcess::splitCommand only understands double quotes, so the script is quoted
// with them.
QString countingCommand(const QString &counter)
{
    return QStringLiteral("sh -c \"printf x >> ") + counter + QLatin1Char('"');
}

// A tiny shell script the test writes into its own temporary directory. Used for
// JSON output, where the quotes would otherwise be eaten by splitCommand.
QString writeScript(const QString &dir, const QString &name, const QByteArray &body)
{
    const QString path = dir + QLatin1Char('/') + name;
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return QString();
    file.write(body);
    file.close();
    return path;
}

qint64 counterSize(const QString &counter)
{
    return QFileInfo(counter).size();
}

qint64 readPid(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return -1;
    bool ok = false;
    const qint64 pid = QString::fromLatin1(file.readAll()).trimmed().toLongLong(&ok);
    return ok ? pid : -1;
}

#if defined(Q_OS_UNIX)
bool processExists(qint64 pid)
{
    return pid > 0 && ::kill(static_cast<pid_t>(pid), 0) == 0;
}
#endif

} // namespace

void TestCommand::runRendersStdoutAndState()
{
    CommandService service;
    QSignalSpy changed(&service, &CommandService::statesChanged);
    service.configure(QStringLiteral("run"), QStringLiteral("printf \"build ok\""), 300,
                      QStringLiteral("text"));

    const QVariantMap state = awaitStatus(service, QStringLiteral("run"), QStringLiteral("ok"));
    QCOMPARE(state.value(QStringLiteral("status")).toString(), QStringLiteral("ok"));
    QCOMPARE(state.value(QStringLiteral("output")).toString(), QStringLiteral("build ok"));
    QCOMPARE(state.value(QStringLiteral("exitCode")).toInt(), 0);
    QCOMPARE(state.value(QStringLiteral("truncated")).toBool(), false);
    QVERIFY(state.value(QStringLiteral("message")).toString().isEmpty());
    QVERIFY(!state.value(QStringLiteral("lastRunIso")).toString().isEmpty());
    QVERIFY(changed.count() >= 2); // running, then ok
}

void TestCommand::emptyNewlineNulAndOversizeAreRejected()
{
    QString error;
    QVERIFY(!CommandService::validateCommand(QString(), &error));
    QVERIFY(!error.isEmpty());
    QVERIFY(!CommandService::validateCommand(QStringLiteral("   "), &error));
    QVERIFY(!CommandService::validateCommand(QStringLiteral("echo a\necho b"), &error));
    QVERIFY(!CommandService::validateCommand(QStringLiteral("echo a\recho b"), &error));
    QVERIFY(!CommandService::validateCommand(QStringLiteral("echo a") + QChar(0)
                                             + QStringLiteral("b"), &error));
    QVERIFY(!CommandService::validateCommand(QString(1025, QLatin1Char('x')), &error));
    QVERIFY(CommandService::validateCommand(QStringLiteral("echo ok"), &error));
    QVERIFY(error.isEmpty());

    // R5 caps the command in UTF-8 bytes, not UTF-16 code units: 600 Persian
    // digits are 600 characters but 1200 bytes, and must be refused. The schema
    // measures the same way (tst_settings), so the form and the service agree.
    const QString persianDigits(600, QChar(0x06F1));
    QCOMPARE(persianDigits.toUtf8().size(), 1200);
    QVERIFY(!CommandService::validateCommand(persianDigits, &error));
    QVERIFY(!error.isEmpty());
    QVERIFY(CommandService::validateCommand(QString(1024, QLatin1Char('x')), &error));
    QVERIFY(CommandService::validateCommand(QString(512, QChar(0x06F1)), &error));
    QVERIFY(!CommandService::validateCommand(QString(513, QChar(0x06F1)), &error));

    // configure() stores nothing it refused, and says why.
    CommandService service;
    QSignalSpy errors(&service, &CommandService::error);
    service.configure(QStringLiteral("bad"), QStringLiteral("echo a\necho b"), 300,
                      QStringLiteral("text"));
    QCOMPARE(service.stateFor(QStringLiteral("bad")).value(QStringLiteral("status")).toString(),
             QStringLiteral("empty"));
    QCOMPARE(service.stateFor(QStringLiteral("bad")).value(QStringLiteral("output")).toString(),
             QString());
    QCOMPARE(errors.count(), 1);
    QCOMPARE(errors.constFirst().at(0).toString(), QStringLiteral("bad"));
    QVERIFY(!errors.constFirst().at(1).toString().isEmpty());

    // A byte-oversize command is refused the same way, and the reason reaches
    // stateFor() so the card can show it instead of an empty card with no words.
    service.configure(QStringLiteral("bytes"), QString(600, QChar(0x06F1)), 300,
                      QStringLiteral("text"));
    const QVariantMap refused = service.stateFor(QStringLiteral("bytes"));
    QCOMPARE(refused.value(QStringLiteral("status")).toString(), QStringLiteral("empty"));
    QCOMPARE(refused.value(QStringLiteral("message")).toString(),
             QStringLiteral("The command must be at most 1024 bytes."));
    QCOMPARE(errors.count(), 2);
    QCOMPARE(errors.constLast().at(0).toString(), QStringLiteral("bytes"));
    QCOMPARE(errors.constLast().at(1).toString(), refused.value(QStringLiteral("message")).toString());

    // The same service accepts exactly 1024 bytes, and a valid command clears
    // the refusal sentence.
    QCOMPARE(CommandService::validateCommand(QString(1024, QLatin1Char('x')), nullptr), true);
    service.configure(QStringLiteral("bytes"), QStringLiteral("printf ok"), 300,
                      QStringLiteral("text"));
    QCOMPARE(service.stateFor(QStringLiteral("bytes")).value(QStringLiteral("message")).toString(),
             QString());
    QCOMPARE(awaitStatus(service, QStringLiteral("bytes"), QStringLiteral("ok"))
                 .value(QStringLiteral("message"))
                 .toString(),
             QString());
}

void TestCommand::tildeExpandsForTheProgramOnly()
{
    // HOME is the sandbox from main(), so "~" names a real script and no user
    // file is involved.
    const QString home = QDir::homePath();
    QVERIFY(QDir(home).exists());
    const QString script = home + QStringLiteral("/meez-probe.sh");
    QFile file(script);
    QVERIFY2(file.open(QIODevice::WriteOnly | QIODevice::Truncate), qPrintable(script));
    file.write("#!/bin/sh\nprintf '%s' \"$1\"\n");
    file.close();
    QVERIFY(file.setPermissions(QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner));

    CommandService service;
    service.configure(QStringLiteral("tilde"), QStringLiteral("~/meez-probe.sh \"hello world\""),
                      300, QStringLiteral("text"));
    const QVariantMap state = awaitStatus(service, QStringLiteral("tilde"), QStringLiteral("ok"));
    QCOMPARE(state.value(QStringLiteral("status")).toString(), QStringLiteral("ok"));
    QCOMPARE(state.value(QStringLiteral("output")).toString(), QStringLiteral("hello world"));

    // A "~" in the arguments is data, not a path: only the program is expanded.
    service.configure(QStringLiteral("arg"), QStringLiteral("printf \"%s\" \"~\""), 300,
                      QStringLiteral("text"));
    const QVariantMap literal = awaitStatus(service, QStringLiteral("arg"), QStringLiteral("ok"));
    QCOMPARE(literal.value(QStringLiteral("output")).toString(), QStringLiteral("~"));
}

void TestCommand::repeatedConfigureDoesNotRunTwice()
{
    QTemporaryDir scratch;
    QVERIFY(scratch.isValid());
    const QString counter = scratch.filePath(QStringLiteral("counter"));
    const QString command = countingCommand(counter);

    CommandService service;
    service.configure(QStringLiteral("once"), command, 300, QStringLiteral("text"));
    awaitStatus(service, QStringLiteral("once"), QStringLiteral("ok"));
    QCOMPARE(counterSize(counter), 1);

    // Board.qml calls configure() on creation and on every settings save.
    service.configure(QStringLiteral("once"), command, 300, QStringLiteral("text"));
    service.configure(QStringLiteral("once"), command, 300, QStringLiteral("text"));
    QTest::qWait(500);
    QCOMPARE(counterSize(counter), 1);
}

void TestCommand::intervalFloorAndInactiveBoard()
{
    // R5: the interval floor is 30 s. An interval of one second must not run the
    // command twice.
    QCOMPARE(CommandService::clampInterval(1), 30);
    QCOMPARE(CommandService::clampInterval(29), 30);
    QCOMPARE(CommandService::clampInterval(30), 30);
    QCOMPARE(CommandService::clampInterval(300), 300);
    QCOMPARE(CommandService::clampInterval(10 * 86400), 86400);
    QCOMPARE(CommandService::clampInterval(-5), 30);

    QTemporaryDir scratch;
    QVERIFY(scratch.isValid());
    const QString counter = scratch.filePath(QStringLiteral("interval"));
    const QString first = countingCommand(counter);

    CommandService service;
    service.configure(QStringLiteral("floor"), first, 1, QStringLiteral("text"));
    awaitStatus(service, QStringLiteral("floor"), QStringLiteral("ok"));
    QCOMPARE(counterSize(counter), 1);
    QTest::qWait(1500);
    QCOMPARE(counterSize(counter), 1);

    // R12: a hidden board starts nothing — not a run started by the timer and not
    // one requested by the card's refresh button.
    service.setActive(false);
    service.refresh(QStringLiteral("floor"));
    QTest::qWait(300);
    QCOMPARE(counterSize(counter), 1);

    const QString second = QStringLiteral("sh -c \"printf y >> ") + counter + QLatin1Char('"');
    service.configure(QStringLiteral("hidden"), second, 300, QStringLiteral("text"));
    QTest::qWait(300);
    QCOMPARE(counterSize(counter), 1);

    // Showing the board runs a card that has never run, once.
    service.setActive(true);
    awaitStatus(service, QStringLiteral("hidden"), QStringLiteral("ok"));
    QCOMPARE(counterSize(counter), 2);
    QTest::qWait(1500);
    QCOMPARE(counterSize(counter), 2);
}

void TestCommand::hideDuringRunKillsTheGroupAndStartsNothing()
{
#if defined(Q_OS_UNIX)
    QTemporaryDir scratch;
    QVERIFY(scratch.isValid());
    const QString marker = scratch.filePath(QStringLiteral("hidden-marker"));
    const QString counter = scratch.filePath(QStringLiteral("hidden-runs"));
    const QString childPidFile = scratch.filePath(QStringLiteral("child.pid"));
    const QString grandPidFile = scratch.filePath(QStringLiteral("grand.pid"));

    // The repro: the run would touch `marker` two seconds after it starts. Hiding
    // the board at 300 ms used to leave both the shell and its background
    // grandchild alive, so the marker appeared and the state reported ok.
    const QString command = QStringLiteral("sh -c \"printf x >> ") + counter
                            + QStringLiteral("; printf '%s' $$ > ") + childPidFile
                            + QStringLiteral("; (sleep 2; touch ") + marker
                            + QStringLiteral(") & printf '%s' $! > ") + grandPidFile
                            + QStringLiteral("; wait\"");

    CommandService service;
    service.configure(QStringLiteral("hidden"), command, 300, QStringLiteral("text"));
    QCOMPARE(awaitStatus(service, QStringLiteral("hidden"), QStringLiteral("running"))
                 .value(QStringLiteral("status"))
                 .toString(),
             QStringLiteral("running"));

    qint64 childPid = -1;
    qint64 grandPid = -1;
    QTRY_VERIFY((childPid = readPid(childPidFile)) > 0);
    QTRY_VERIFY((grandPid = readPid(grandPidFile)) > 0);
    QCOMPARE(counterSize(counter), 1);

    QTest::qWait(300);
    service.setActive(false);

    // A cancelled run reads as a stopped run, never as ok, and never as a crash.
    const QVariantMap state = awaitStatus(service, QStringLiteral("hidden"), QStringLiteral("error"));
    QCOMPARE(state.value(QStringLiteral("status")).toString(), QStringLiteral("error"));
    QCOMPARE(state.value(QStringLiteral("message")).toString(),
             QStringLiteral("The command was stopped because the board is hidden."));
    QCOMPARE(state.value(QStringLiteral("exitCode")).toInt(), -1);

    // Nothing starts while hidden, not even a refresh request.
    service.refresh(QStringLiteral("hidden"));
    QTest::qWait(2500);
    QVERIFY2(!QFileInfo::exists(marker), "a hidden board let the run finish");
    QCOMPARE(counterSize(counter), 1);
    QTRY_VERIFY_WITH_TIMEOUT(!processExists(childPid), 3000);
    QTRY_VERIFY_WITH_TIMEOUT(!processExists(grandPid), 3000);
#else
    QSKIP("the process-group kill is a POSIX contract");
#endif
}


void TestCommand::floodIsTruncatedAndDrained()
{
    // ~110 KiB of stdout: the first 64 KiB are kept, the rest is read and thrown
    // away, so the child never blocks on a full pipe and the run still finishes.
    CommandService service;
    QElapsedTimer elapsed;
    elapsed.start();
    service.configure(QStringLiteral("flood"), QStringLiteral("seq 1 20000"), 300,
                      QStringLiteral("text"));
    const QVariantMap state = awaitStatus(service, QStringLiteral("flood"), QStringLiteral("ok"));
    QCOMPARE(state.value(QStringLiteral("status")).toString(), QStringLiteral("ok"));
    QCOMPARE(state.value(QStringLiteral("output")).toString().toUtf8().size(), 65536);
    QCOMPARE(state.value(QStringLiteral("truncated")).toBool(), true);
    QCOMPARE(state.value(QStringLiteral("exitCode")).toInt(), 0);
    QVERIFY2(elapsed.elapsed() < 5000, qPrintable(QString::number(elapsed.elapsed())));
}

void TestCommand::timeoutKillsTheForkedChild()
{
    QTemporaryDir scratch;
    QVERIFY(scratch.isValid());
    const QString marker = scratch.filePath(QStringLiteral("leaked"));
    // The background subshell would touch `marker` at ~7 s. The 5 s deadline has
    // to kill the whole process group, or the marker appears after the timeout.
    const QString command = QStringLiteral("sh -c \"(sleep 7; touch ") + marker
                            + QStringLiteral(") & wait\"");

    CommandService service;
    QElapsedTimer elapsed;
    elapsed.start();
    service.configure(QStringLiteral("hang"), command, 300, QStringLiteral("text"));
    const QVariantMap state = awaitStatus(service, QStringLiteral("hang"), QStringLiteral("timeout"),
                                          10000);
    QCOMPARE(state.value(QStringLiteral("status")).toString(), QStringLiteral("timeout"));
    QVERIFY(!state.value(QStringLiteral("message")).toString().isEmpty());
    QVERIFY2(elapsed.elapsed() < 7000, qPrintable(QString::number(elapsed.elapsed())));

    QTest::qWait(2500);
    QVERIFY2(!QFileInfo::exists(marker), "a forked child outlived the group kill");
}

void TestCommand::stderrIsCapturedAndNeverRendered()
{
    CommandService service;
    service.configure(QStringLiteral("stderr"),
                      QStringLiteral("sh -c \"printf out; printf boom >&2; exit 3\""), 300,
                      QStringLiteral("text"));
    const QVariantMap state = awaitStatus(service, QStringLiteral("stderr"),
                                          QStringLiteral("error"));
    QCOMPARE(state.value(QStringLiteral("status")).toString(), QStringLiteral("error"));
    QCOMPARE(state.value(QStringLiteral("exitCode")).toInt(), 3);
    QCOMPARE(state.value(QStringLiteral("output")).toString(), QStringLiteral("out"));
    QCOMPARE(state.value(QStringLiteral("message")).toString(), QStringLiteral("Exited with code 3."));

    // stderr never reaches the state map at all.
    for (const QString &key : state.keys())
        QVERIFY2(!state.value(key).toString().contains(QStringLiteral("boom")), qPrintable(key));
}

void TestCommand::nonZeroExitShowsOutputAndCode()
{
    CommandService service;
    service.configure(QStringLiteral("fail"), QStringLiteral("sh -c \"printf partial; exit 2\""), 300,
                      QStringLiteral("text"));
    const QVariantMap state = awaitStatus(service, QStringLiteral("fail"), QStringLiteral("error"));
    QCOMPARE(state.value(QStringLiteral("status")).toString(), QStringLiteral("error"));
    QCOMPARE(state.value(QStringLiteral("output")).toString(), QStringLiteral("partial"));
    QCOMPARE(state.value(QStringLiteral("exitCode")).toInt(), 2);
    QCOMPARE(state.value(QStringLiteral("message")).toString(), QStringLiteral("Exited with code 2."));

    // A program that does not exist is an error line, not a hang or a crash.
    service.configure(QStringLiteral("missing"), QStringLiteral("meez-no-such-program"), 300,
                      QStringLiteral("text"));
    const QVariantMap missing = awaitStatus(service, QStringLiteral("missing"),
                                            QStringLiteral("error"));
    QCOMPARE(missing.value(QStringLiteral("status")).toString(), QStringLiteral("error"));
    QVERIFY(!missing.value(QStringLiteral("message")).toString().isEmpty());
    QCOMPARE(missing.value(QStringLiteral("output")).toString(), QString());
}

void TestCommand::jsonModeRendersOneObject()
{
    QTemporaryDir scratch;
    QVERIFY(scratch.isValid());
    const QString dir = scratch.path();

    // Scripts, not `printf '...'`: splitCommand does not treat single quotes as
    // quoting, so JSON with its own double quotes needs a real file.
    const QString str = writeScript(dir, QStringLiteral("str.sh"),
                                    "printf '{\"output\": \"۴۲\"}'\n");
    const QString num = writeScript(dir, QStringLiteral("num.sh"),
                                    "printf '{\"output\": 42}'\n");
    const QString boolean = writeScript(dir, QStringLiteral("bool.sh"),
                                        "printf '{\"output\": true}'\n");
    QVERIFY(!str.isEmpty() && !num.isEmpty() && !boolean.isEmpty());

    CommandService service;
    service.configure(QStringLiteral("str"), QStringLiteral("sh ") + str, 300,
                      QStringLiteral("json"));
    QCOMPARE(awaitStatus(service, QStringLiteral("str"), QStringLiteral("ok"))
                 .value(QStringLiteral("output"))
                 .toString(),
             QStringLiteral("۴۲"));

    service.configure(QStringLiteral("num"), QStringLiteral("sh ") + num, 300,
                      QStringLiteral("json"));
    QCOMPARE(awaitStatus(service, QStringLiteral("num"), QStringLiteral("ok"))
                 .value(QStringLiteral("output"))
                 .toString(),
             QStringLiteral("42"));

    service.configure(QStringLiteral("bool"), QStringLiteral("sh ") + boolean, 300,
                      QStringLiteral("json"));
    QCOMPARE(awaitStatus(service, QStringLiteral("bool"), QStringLiteral("ok"))
                 .value(QStringLiteral("output"))
                 .toString(),
             QStringLiteral("true"));
}

void TestCommand::jsonModeRejectsAnythingElse()
{
    QTemporaryDir scratch;
    QVERIFY(scratch.isValid());
    const QString dir = scratch.path();
    const QString text = writeScript(dir, QStringLiteral("text.sh"), "printf 'not json'\n");
    const QString object = writeScript(dir, QStringLiteral("object.sh"),
                                       "printf '{\"value\": 1}'\n");
    const QString array = writeScript(dir, QStringLiteral("array.sh"),
                                      "printf '[{\"output\": 1}]'\n");
    QVERIFY(!text.isEmpty() && !object.isEmpty() && !array.isEmpty());

    CommandService service;

    // Not JSON at all.
    service.configure(QStringLiteral("text"), QStringLiteral("sh ") + text, 300,
                      QStringLiteral("json"));
    const QVariantMap malformed = awaitStatus(service, QStringLiteral("text"),
                                              QStringLiteral("formatError"));
    QCOMPARE(malformed.value(QStringLiteral("status")).toString(), QStringLiteral("formatError"));
    QVERIFY(!malformed.value(QStringLiteral("message")).toString().isEmpty());

    // An object without an output field.
    service.configure(QStringLiteral("object"), QStringLiteral("sh ") + object, 300,
                      QStringLiteral("json"));
    QCOMPARE(awaitStatus(service, QStringLiteral("object"), QStringLiteral("formatError"))
                 .value(QStringLiteral("status"))
                 .toString(),
             QStringLiteral("formatError"));

    // An array is not one object.
    service.configure(QStringLiteral("array"), QStringLiteral("sh ") + array, 300,
                      QStringLiteral("json"));
    QCOMPARE(awaitStatus(service, QStringLiteral("array"), QStringLiteral("formatError"))
                 .value(QStringLiteral("status"))
                 .toString(),
             QStringLiteral("formatError"));
}

void TestCommand::persianOutputIsByteIdentical()
{
    // R6/KJ6: stdout is data. Persian digits pass through unchanged, in both modes.
    const QString persian = QStringLiteral("\u06F1\u06F2");

    CommandService service;
    service.configure(QStringLiteral("fa"), QStringLiteral("printf \"۱۲\""), 300,
                      QStringLiteral("text"));
    const QVariantMap text = awaitStatus(service, QStringLiteral("fa"), QStringLiteral("ok"));
    QCOMPARE(text.value(QStringLiteral("output")).toString(), persian);
    QCOMPARE(text.value(QStringLiteral("output")).toString().toUtf8(), persian.toUtf8());

    QTemporaryDir scratch;
    QVERIFY(scratch.isValid());
    const QString script = writeScript(scratch.path(), QStringLiteral("fa.sh"),
                                       "printf '{\"output\": \"۱۲\"}'\n");
    QVERIFY(!script.isEmpty());
    service.configure(QStringLiteral("faJson"), QStringLiteral("sh ") + script, 300,
                      QStringLiteral("json"));
    const QVariantMap json = awaitStatus(service, QStringLiteral("faJson"), QStringLiteral("ok"));
    QCOMPARE(json.value(QStringLiteral("output")).toString(), persian);
}

void TestCommand::emptyCommandClearsAndStops()
{
    QTemporaryDir scratch;
    QVERIFY(scratch.isValid());
    const QString counter = scratch.filePath(QStringLiteral("cleared"));

    CommandService service;
    service.configure(QStringLiteral("clear"), countingCommand(counter), 300,
                      QStringLiteral("text"));
    awaitStatus(service, QStringLiteral("clear"), QStringLiteral("ok"));
    QCOMPARE(counterSize(counter), 1);

    // A cleared field stops the card: the state is empty and nothing runs again.
    QSignalSpy errors(&service, &CommandService::error);
    service.configure(QStringLiteral("clear"), QString(), 300, QStringLiteral("text"));
    QCOMPARE(service.stateFor(QStringLiteral("clear")).value(QStringLiteral("status")).toString(),
             QStringLiteral("empty"));
    QCOMPARE(errors.count(), 1);

    service.refresh(QStringLiteral("clear"));
    QTest::qWait(500);
    QCOMPARE(counterSize(counter), 1);
}


void TestCommand::outputStatesAreExposed()
{
    // R6 lists the states the card can show. empty and error/timeout/formatError
    // are pinned elsewhere; this test names idle and running explicitly.
    CommandService service;

    // A command configured while the board is hidden is idle and runs nothing.
    service.setActive(false);
    service.configure(QStringLiteral("idle"), QStringLiteral("printf x"), 300,
                      QStringLiteral("text"));
    QCOMPARE(service.stateFor(QStringLiteral("idle")).value(QStringLiteral("status")).toString(),
             QStringLiteral("idle"));

    // A run in flight reports running before it finishes.
    service.setActive(true);
    service.configure(QStringLiteral("running"), QStringLiteral("sh -c \"sleep 1\""), 300,
                      QStringLiteral("text"));
    QCOMPARE(service.stateFor(QStringLiteral("running")).value(QStringLiteral("status")).toString(),
             QStringLiteral("running"));
    QCOMPARE(awaitStatus(service, QStringLiteral("running"), QStringLiteral("ok"))
                 .value(QStringLiteral("status"))
                 .toString(),
             QStringLiteral("ok"));
}

void TestCommand::stderrOnlyFailureStaysHidden()
{
    // A child that fails with only stderr keeps its stdout empty and never leaks
    // the diagnostic into the state map.
    CommandService service;
    service.configure(QStringLiteral("quiet"), QStringLiteral("sh -c \"printf boom >&2; exit 1\""),
                      300, QStringLiteral("text"));
    const QVariantMap state = awaitStatus(service, QStringLiteral("quiet"),
                                          QStringLiteral("error"));
    QCOMPARE(state.value(QStringLiteral("status")).toString(), QStringLiteral("error"));
    QCOMPARE(state.value(QStringLiteral("output")).toString(), QString());
    QCOMPARE(state.value(QStringLiteral("exitCode")).toInt(), 1);
    for (const QString &key : state.keys())
        QVERIFY2(!state.value(key).toString().contains(QStringLiteral("boom")), qPrintable(key));
}

int main(int argc, char *argv[])
{
    QTemporaryDir sandbox;
    if (!sandbox.isValid())
        return 1;
    qputenv("XDG_CONFIG_HOME", sandbox.filePath(QStringLiteral("config")).toUtf8());
    qputenv("XDG_DATA_HOME", sandbox.filePath(QStringLiteral("data")).toUtf8());
    qputenv("XDG_CACHE_HOME", sandbox.filePath(QStringLiteral("cache")).toUtf8());
    // "~" is expanded with QDir::homePath(), which reads HOME: point it at the
    // sandbox before anything asks for it, so no user file is involved.
    qputenv("HOME", sandbox.filePath(QStringLiteral("home")).toUtf8());
    QDir().mkpath(sandbox.filePath(QStringLiteral("home")));

    QCoreApplication app(argc, argv);
    QCoreApplication::setApplicationName(QStringLiteral("meez"));
    QCoreApplication::setOrganizationName(QString());
    QCoreApplication::setApplicationVersion(QStringLiteral("command-test"));

    TestCommand test;
    return QTest::qExec(&test, argc, argv);
}

#include "tst_command.moc"
