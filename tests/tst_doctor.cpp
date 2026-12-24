#include "app/Doctor.h"
#include "core/Config.h"

#include <QCryptographicHash>
#include <QDir>
#include <QDirIterator>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QProcessEnvironment>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QThread>
#include <QtTest>

// R7/R8/R13 without a compositor: the check model takes a probe and the paths, so
// the fixtures are committed hyprctl-shaped JSON and the whole report is
// deterministic. The only spawn is DoctorProbe; the tests replace it, except for
// the two timing slots, which deliberately let the real probe kill a sleeping
// runner. No test needs a display or a Hyprland session.
class TestDoctor : public QObject
{
    Q_OBJECT

private slots:
    void nineIdsInTheFixedOrder();
    void fixturesAreCommitted();
    void noHyprlandSkipsTheCompositorChecks();
    void monitorsCountEmptyAndHanging();
    void twoMonitorsWarnButDoNotFail();
    void boardAbsentSkipsPlacementAndWindowMode();
    void windowModeComparesConfigAndLiveState();
    void zeroReservedAreaWarns();
    void localeCheckReportsConfiguredLocale();
    void fontsCheckRequiresTheInstalledLicence();
    void configIsWarnedMissingAndFailedWhenBroken();
    void dataDirectoriesAreCheckedForUsability();
    void exitCodeIsZeroUnlessACheckFails();
    void renderedTextHasTheDocumentedShape();
    void doctorWritesNothing();
    void reportStaysInsideTheTimeBudget();
    void hangingRunnerIsCappedPerCommand();
    void perfBudget();
    void doctorCliPinsExitCodesAndWritesNothing();
};

namespace {

// Set in main() from the temporary root, so a test can hash the exact trees the
// real doctor would see and prove it never seeds one.
QString g_configHome;
QString g_dataHome;

class FakeProbe : public DoctorProbe
{
public:
    struct Call
    {
        QString program;
        QStringList arguments;
        int timeoutMs = 0;
    };

    QHash<QString, DoctorCommand> answers;
    mutable QList<Call> calls;
    int delayMs = 0;

    DoctorCommand run(const QString &program, const QStringList &arguments,
                      int timeoutMs) const override
    {
        calls.append({program, arguments, timeoutMs});
        if (delayMs > 0)
            QThread::msleep(static_cast<unsigned long>(delayMs));
        return answers.value(key(program, arguments));
    }

    static QString key(const QString &program, const QStringList &arguments)
    {
        return program + QLatin1Char(' ') + arguments.join(QLatin1Char(' '));
    }
};

// A runner that sleeps far past both the 750 ms command timeout and the 1500 ms
// report deadline. The version probe answers so the report reaches the commands
// that share the deadline; spawn() is the production kill path.
class SleepingProbe : public DoctorProbe
{
public:
    DoctorCommand run(const QString &, const QStringList &arguments, int timeoutMs) const override
    {
        if (arguments.contains(QStringLiteral("version"))) {
            DoctorCommand command;
            command.ok = true;
            command.exitCode = 0;
            command.standardOutput = "Hyprland 0.57.0\n";
            return command;
        }
        return spawn(QStringLiteral("sleep"), {QStringLiteral("30")}, timeoutMs);
    }
};

DoctorCommand success(const QByteArray &output)
{
    DoctorCommand command;
    command.ok = true;
    command.exitCode = 0;
    command.standardOutput = output;
    return command;
}

DoctorCommand failure()
{
    DoctorCommand command;
    command.standardError = "not found";
    return command;
}

DoctorCommand timedOut()
{
    DoctorCommand command;
    command.ok = false;
    command.timedOut = true;
    return command;
}

QByteArray fixture(const QString &name)
{
    QFile file(QStringLiteral(MEEZ_DOCTOR_FIXTURES_DIR "/") + name);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    return file.readAll();
}

QString configPath()
{
    return QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation)
           + QStringLiteral("/config.json");
}

// The fonts check wants the installed OFL text beside the binary; tests inject a
// scratch copy so a build-tree binary is not mistaken for a broken package.
QString fontLicense(const QTemporaryDir &sandbox)
{
    const QString path = sandbox.filePath(QStringLiteral("Vazirmatn-OFL-1.1"));
    QFile file(path);
    if (file.open(QIODevice::WriteOnly | QIODevice::Truncate))
        file.write("SIL Open Font License 1.1\n");
    return path;
}

void writeConfig(const QByteArray &content)
{
    QDir().mkpath(QFileInfo(configPath()).absolutePath());
    QFile file(configPath());
    QVERIFY2(file.open(QIODevice::WriteOnly | QIODevice::Truncate), qPrintable(file.fileName()));
    file.write(content);
}

QByteArray readBytes(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    return file.readAll();
}

QByteArray readConfigBytes()
{
    return readBytes(configPath());
}

// Doctor must be read-only: hash every byte under a tree, run, hash again.
QByteArray treeDigest(const QString &root)
{
    QCryptographicHash hash(QCryptographicHash::Sha256);
    QFileInfo info(root);
    if (!info.exists()) {
        hash.addData(QByteArrayLiteral("missing"));
        return hash.result();
    }
    QStringList paths;
    if (info.isFile())
        paths.append(root);
    else {
        QDirIterator iterator(root, QDir::AllEntries | QDir::Hidden | QDir::System,
                              QDirIterator::Subdirectories);
        while (iterator.hasNext())
            paths.append(iterator.next());
    }
    paths.sort();
    for (const QString &path : paths) {
        hash.addData(path.toUtf8());
        QFile file(path);
        if (file.open(QIODevice::ReadOnly))
            hash.addData(file.readAll());
    }
    return hash.result();
}

const QStringList kIds{
    QStringLiteral("hyprland"),   QStringLiteral("monitors"), QStringLiteral("placement"),
    QStringLiteral("window-mode"), QStringLiteral("config"),   QStringLiteral("data-dirs"),
    QStringLiteral("fonts"),      QStringLiteral("bar-space"), QStringLiteral("locale"),
};

// The data-dirs check looks at the configured root and the resolved notes
// directory. Creating both makes the healthy fixture actually healthy.
void prepareDataDirs(const Config &config, const DoctorPaths &paths)
{
    QDir().mkpath(paths.dataDirectory);
    if (!config.notesDirectory().isEmpty())
        QDir().mkpath(config.notesDirectory());
}

QVector<DoctorResult> healthyRun(FakeProbe &probe, const Config &config, const DoctorPaths &paths,
                                 const QString &monitorsFixture =
                                     QStringLiteral("monitors-one.json"),
                                 const QString &clientsFixture =
                                     QStringLiteral("clients-board-maximized.json"))
{
    probe.answers.insert(
        FakeProbe::key(QStringLiteral("hyprctl"), {QStringLiteral("version")}),
        success("Hyprland 0.57.0\n"));
    probe.answers.insert(
        FakeProbe::key(QStringLiteral("hyprctl"),
                       {QStringLiteral("monitors"), QStringLiteral("-j")}),
        success(fixture(monitorsFixture)));
    probe.answers.insert(
        FakeProbe::key(QStringLiteral("hyprctl"),
                       {QStringLiteral("clients"), QStringLiteral("-j")}),
        success(fixture(clientsFixture)));
    return runChecks(probe, config, paths);
}

} // namespace

void TestDoctor::nineIdsInTheFixedOrder()
{
    QTemporaryDir sandbox;
    QVERIFY(sandbox.isValid());
    writeConfig("{\"version\":3,\"layouts\":{\"12x8\":[]}}");

    Config config;
    QVERIFY(config.loadReadOnly());

    FakeProbe probe;
    const DoctorPaths paths{configPath(), sandbox.filePath(QStringLiteral("data")), QString(),
                            fontLicense(sandbox)};
    prepareDataDirs(config, paths);

    const QVector<DoctorResult> results = healthyRun(probe, config, paths);
    QCOMPARE(results.size(), 9);
    QStringList ids;
    for (const DoctorResult &result : results)
        ids.append(result.id);
    QCOMPARE(ids, kIds);

    // U6 fills the last check: both embedded faces and the installed OFL text.
    QCOMPARE(results.at(0).status, Status::Ok);
    QCOMPARE(results.at(1).status, Status::Ok);
    QCOMPARE(results.at(2).status, Status::Ok);
    QCOMPARE(results.at(3).status, Status::Ok);
    QCOMPARE(results.at(4).status, Status::Ok);
    QCOMPARE(results.at(5).status, Status::Ok);
    QCOMPARE(results.at(6).status, Status::Ok);
    QCOMPARE(results.at(7).status, Status::Ok);
    QCOMPARE(results.at(8).status, Status::Ok);
    QVERIFY2(results.at(6).message.contains(QStringLiteral("Vazirmatn")),
             qPrintable(results.at(6).message));
    QVERIFY2(results.at(6).message.contains(QStringLiteral("OFL")),
             qPrintable(results.at(6).message));

    // Only the live compositor's own output was read; no config parsing, and each
    // hyprctl answer is shared by the checks that need it.
    QCOMPARE(probe.calls.size(), 3);
    QCOMPARE(probe.calls.at(0).program, QStringLiteral("hyprctl"));
    QCOMPARE(probe.calls.at(0).arguments, QStringList{QStringLiteral("version")});
    QCOMPARE(probe.calls.at(1).arguments,
             (QStringList{QStringLiteral("monitors"), QStringLiteral("-j")}));
    QCOMPARE(probe.calls.at(2).arguments,
             (QStringList{QStringLiteral("clients"), QStringLiteral("-j")}));
    for (const FakeProbe::Call &call : probe.calls)
        QVERIFY(call.timeoutMs > 0 && call.timeoutMs <= DoctorProbe::CommandTimeoutMs);
}

void TestDoctor::fixturesAreCommitted()
{
    // The shape is reviewable source, not an inline string: every case R7 names
    // has a file, and each JSON fixture parses as the array hyprctl returns.
    const QStringList arrays{
        QStringLiteral("monitors-one.json"),
        QStringLiteral("monitors-two.json"),
        QStringLiteral("monitors-no-reserved.json"),
        QStringLiteral("clients-board-maximized.json"),
        QStringLiteral("clients-board-fullscreen.json"),
        QStringLiteral("clients-no-board.json"),
        QStringLiteral("clients-two-monitors.json"),
    };
    for (const QString &name : arrays) {
        const QByteArray bytes = fixture(name);
        QVERIFY2(!bytes.isEmpty(), qPrintable(name));
        QJsonParseError error{};
        const QJsonDocument document = QJsonDocument::fromJson(bytes, &error);
        QVERIFY2(error.error == QJsonParseError::NoError && document.isArray(),
                 qPrintable(name));
        QVERIFY2(!document.array().isEmpty(), qPrintable(name));
    }
    QVERIFY2(!fixture(QStringLiteral("no-hyprland.txt")).isEmpty(), "no-hyprland.txt");
}

void TestDoctor::noHyprlandSkipsTheCompositorChecks()
{
    QTemporaryDir sandbox;
    QVERIFY(sandbox.isValid());
    writeConfig("{\"version\":3,\"layouts\":{\"12x8\":[]}}");

    Config config;
    QVERIFY(config.loadReadOnly());

    FakeProbe probe;
    DoctorCommand unavailable = failure();
    unavailable.standardError = fixture(QStringLiteral("no-hyprland.txt"));
    QVERIFY(!unavailable.standardError.isEmpty());
    probe.answers.insert(FakeProbe::key(QStringLiteral("hyprctl"), {QStringLiteral("version")}),
                         unavailable);

    const DoctorPaths paths{configPath(), sandbox.filePath(QStringLiteral("data")), QString(),
                            fontLicense(sandbox)};
    QDir().mkpath(paths.dataDirectory);
    const QVector<DoctorResult> results = runChecks(probe, config, paths);

    QCOMPARE(results.at(0).status, Status::Skip);
    QCOMPARE(results.at(1).status, Status::Skip);
    QCOMPARE(results.at(2).status, Status::Skip);
    QCOMPARE(results.at(3).status, Status::Skip);
    QCOMPARE(results.at(7).status, Status::Skip);
    // The compositor is never shelled out to again once the session is absent.
    QCOMPARE(probe.calls.size(), 1);
    // Local checks still answer, and skips never fail the run.
    QCOMPARE(results.at(4).status, Status::Ok);
    QCOMPARE(results.at(8).status, Status::Ok);
    QCOMPARE(exitCode(results), 0);
}

void TestDoctor::monitorsCountEmptyAndHanging()
{
    QTemporaryDir sandbox;
    QVERIFY(sandbox.isValid());
    writeConfig("{\"version\":3,\"layouts\":{\"12x8\":[]}}");
    Config config;
    QVERIFY(config.loadReadOnly());

    const DoctorPaths paths{configPath(), sandbox.filePath(QStringLiteral("data")), QString(),
                            fontLicense(sandbox)};
    QDir().mkpath(paths.dataDirectory);

    {
        FakeProbe probe;
        probe.answers.insert(FakeProbe::key(QStringLiteral("hyprctl"), {QStringLiteral("version")}),
                             success("Hyprland 0.57.0\n"));
        probe.answers.insert(FakeProbe::key(QStringLiteral("hyprctl"),
                                            {QStringLiteral("monitors"), QStringLiteral("-j")}),
                             success("[]"));
        const QVector<DoctorResult> results = runChecks(probe, config, paths);
        QCOMPARE(results.at(1).status, Status::Warn);
    }

    {
        FakeProbe probe;
        probe.answers.insert(FakeProbe::key(QStringLiteral("hyprctl"), {QStringLiteral("version")}),
                             success("Hyprland 0.57.0\n"));
        probe.answers.insert(FakeProbe::key(QStringLiteral("hyprctl"),
                                            {QStringLiteral("monitors"), QStringLiteral("-j")}),
                             timedOut());
        QElapsedTimer elapsed;
        elapsed.start();
        const QVector<DoctorResult> results = runChecks(probe, config, paths);
        QCOMPARE(results.at(1).status, Status::Warn);
        // A timeout is a line, never a hang (R8).
        QVERIFY2(elapsed.elapsed() < 2000, qPrintable(QString::number(elapsed.elapsed())));
    }
}

void TestDoctor::twoMonitorsWarnButDoNotFail()
{
    QTemporaryDir sandbox;
    QVERIFY(sandbox.isValid());
    writeConfig("{\"version\":3,\"layouts\":{\"12x8\":[]}}");
    Config config;
    QVERIFY(config.loadReadOnly());

    FakeProbe probe;
    const DoctorPaths paths{configPath(), sandbox.filePath(QStringLiteral("data")), QString(),
                            fontLicense(sandbox)};
    prepareDataDirs(config, paths);
    const QVector<DoctorResult> results =
        healthyRun(probe, config, paths, QStringLiteral("monitors-two.json"),
                   QStringLiteral("clients-two-monitors.json"));

    // v1 names one monitor in the rule: a second monitor is visible, not fatal.
    QCOMPARE(results.at(1).status, Status::Warn);
    QVERIFY2(results.at(1).message.contains(QStringLiteral("v1")),
             qPrintable(results.at(1).message));
    // Placement still names the board's monitor as the compositor reports it.
    QCOMPARE(results.at(2).status, Status::Ok);
    QVERIFY2(results.at(2).message.contains(QStringLiteral("MONITOR-2")),
             qPrintable(results.at(2).message));
    QCOMPARE(exitCode(results), 0);
}

void TestDoctor::boardAbsentSkipsPlacementAndWindowMode()
{
    QTemporaryDir sandbox;
    QVERIFY(sandbox.isValid());
    writeConfig("{\"version\":3,\"layouts\":{\"12x8\":[]}}");
    Config config;
    QVERIFY(config.loadReadOnly());

    FakeProbe probe;
    const DoctorPaths paths{configPath(), sandbox.filePath(QStringLiteral("data")), QString(),
                            fontLicense(sandbox)};
    prepareDataDirs(config, paths);
    const QVector<DoctorResult> results =
        healthyRun(probe, config, paths, QStringLiteral("monitors-one.json"),
                   QStringLiteral("clients-no-board.json"));

    // PLAN step 10: a stopped board is a skip, not a failure.
    QCOMPARE(results.at(2).status, Status::Skip);
    QCOMPARE(results.at(3).status, Status::Skip);
    for (int index : {2, 3})
        QVERIFY2(results.at(index).message.contains(QStringLiteral("not running")),
                 qPrintable(results.at(index).message));
    QCOMPARE(exitCode(results), 0);
}

void TestDoctor::windowModeComparesConfigAndLiveState()
{
    QTemporaryDir sandbox;
    QVERIFY(sandbox.isValid());
    const DoctorPaths paths{configPath(), sandbox.filePath(QStringLiteral("data")), QString(),
                            fontLicense(sandbox)};

    {
        // The default config is maximized and the fixture window is maximized.
        writeConfig("{\"version\":3,\"layouts\":{\"12x8\":[]}}");
        Config config;
        QVERIFY(config.loadReadOnly());
        prepareDataDirs(config, paths);
        FakeProbe probe;
        const QVector<DoctorResult> results =
            healthyRun(probe, config, paths, QStringLiteral("monitors-one.json"),
                       QStringLiteral("clients-board-maximized.json"));
        QCOMPARE(results.at(3).status, Status::Ok);
        QVERIFY2(results.at(3).message.contains(QStringLiteral("maximized")),
                 qPrintable(results.at(3).message));
    }

    {
        // Config fullscreen and a fullscreen window agree.
        writeConfig("{\"version\":3,\"window\":{\"mode\":\"fullscreen\"},"
                    "\"layouts\":{\"12x8\":[]}}");
        Config config;
        QVERIFY(config.loadReadOnly());
        prepareDataDirs(config, paths);
        FakeProbe probe;
        const QVector<DoctorResult> results =
            healthyRun(probe, config, paths, QStringLiteral("monitors-one.json"),
                       QStringLiteral("clients-board-fullscreen.json"));
        QCOMPARE(results.at(3).status, Status::Ok);
    }

    {
        // A window left in the old mode warns and names the next action.
        writeConfig("{\"version\":3,\"window\":{\"mode\":\"fullscreen\"},"
                    "\"layouts\":{\"12x8\":[]}}");
        Config config;
        QVERIFY(config.loadReadOnly());
        prepareDataDirs(config, paths);
        FakeProbe probe;
        const QVector<DoctorResult> results =
            healthyRun(probe, config, paths, QStringLiteral("monitors-one.json"),
                       QStringLiteral("clients-board-maximized.json"));
        QCOMPARE(results.at(3).status, Status::Warn);
        QVERIFY2(results.at(3).message.contains(QStringLiteral("relaunch")),
                 qPrintable(results.at(3).message));
        QCOMPARE(exitCode(results), 0);
    }
}

void TestDoctor::zeroReservedAreaWarns()
{
    QTemporaryDir sandbox;
    QVERIFY(sandbox.isValid());
    writeConfig("{\"version\":3,\"layouts\":{\"12x8\":[]}}");
    Config config;
    QVERIFY(config.loadReadOnly());

    const DoctorPaths paths{configPath(), sandbox.filePath(QStringLiteral("data")), QString(),
                            fontLicense(sandbox)};
    prepareDataDirs(config, paths);

    {
        FakeProbe probe;
        const QVector<DoctorResult> results =
            healthyRun(probe, config, paths, QStringLiteral("monitors-one.json"));
        QCOMPARE(results.at(7).status, Status::Ok);
        QVERIFY2(results.at(7).message.contains(QStringLiteral("42")),
                 qPrintable(results.at(7).message));
    }

    {
        FakeProbe probe;
        const QVector<DoctorResult> results =
            healthyRun(probe, config, paths, QStringLiteral("monitors-no-reserved.json"));
        QCOMPARE(results.at(7).status, Status::Warn);
        QVERIFY2(results.at(7).message.contains(QStringLiteral("reserved")),
                 qPrintable(results.at(7).message));
        QCOMPARE(exitCode(results), 0);
    }
}

void TestDoctor::localeCheckReportsConfiguredLocale()
{
    QTemporaryDir sandbox;
    QVERIFY(sandbox.isValid());
    const DoctorPaths paths{configPath(), sandbox.filePath(QStringLiteral("data")),
                            sandbox.filePath(QStringLiteral("meez_fa.qm")), fontLicense(sandbox)};

    {
        writeConfig("{\"version\":3,\"layouts\":{\"12x8\":[]}}");
        Config config;
        QVERIFY(config.loadReadOnly());
        prepareDataDirs(config, paths);
        FakeProbe probe;
        const QVector<DoctorResult> results = healthyRun(probe, config, paths);
        QCOMPARE(results.at(8).status, Status::Ok);
        QVERIFY2(results.at(8).message.contains(QStringLiteral("en")),
                 qPrintable(results.at(8).message));
    }

    {
        writeConfig("{\"version\":3,\"locale\":\"fa\",\"layouts\":{\"12x8\":[]}}");
        Config config;
        QVERIFY(config.loadReadOnly());
        prepareDataDirs(config, paths);

        FakeProbe probe;
        const QVector<DoctorResult> withCatalogue = healthyRun(probe, config, paths);
        QCOMPARE(withCatalogue.at(8).status, Status::Fail);
        QVERIFY2(withCatalogue.at(8).message.contains(QStringLiteral("reinstall")),
                 qPrintable(withCatalogue.at(8).message));
        QCOMPARE(exitCode(withCatalogue), 1);

        QFile catalogue(paths.translationsPath);
        QVERIFY(catalogue.open(QIODevice::WriteOnly));
        catalogue.write("stub");
        catalogue.close();

        FakeProbe present;
        const QVector<DoctorResult> results = healthyRun(present, config, paths);
        QCOMPARE(results.at(8).status, Status::Ok);
        QVERIFY2(results.at(8).message.contains(QStringLiteral("fa")),
                 qPrintable(results.at(8).message));
    }
}

void TestDoctor::fontsCheckRequiresTheInstalledLicence()
{
    QTemporaryDir sandbox;
    QVERIFY(sandbox.isValid());
    writeConfig("{\"version\":3,\"layouts\":{\"12x8\":[]}}");
    Config config;
    QVERIFY(config.loadReadOnly());

    const DoctorPaths missing{configPath(), sandbox.filePath(QStringLiteral("data")),
                              QString(), sandbox.filePath(QStringLiteral("absent-ofl"))};
    FakeProbe probe;
    const QVector<DoctorResult> failed = healthyRun(probe, config, missing);
    QCOMPARE(failed.at(6).status, Status::Fail);
    QVERIFY2(failed.at(6).message.contains(QStringLiteral("OFL")),
             qPrintable(failed.at(6).message));
    QCOMPARE(exitCode(failed), 1);

    const DoctorPaths present{configPath(), sandbox.filePath(QStringLiteral("data")),
                              QString(), fontLicense(sandbox)};
    FakeProbe second;
    const QVector<DoctorResult> passed = healthyRun(second, config, present);
    QCOMPARE(passed.at(6).status, Status::Ok);
}

void TestDoctor::configIsWarnedMissingAndFailedWhenBroken()
{
    QTemporaryDir sandbox;
    QVERIFY(sandbox.isValid());
    const QString configFile = configPath();
    const DoctorPaths paths{configFile, sandbox.filePath(QStringLiteral("data")), QString(),
                            fontLicense(sandbox)};
    QDir().mkpath(paths.dataDirectory);

    {
        // Missing: a warning, and doctor creates nothing (R8).
        QFile::remove(configFile);
        QVERIFY(!QFileInfo::exists(configFile));
        Config config;
        QVERIFY(!config.loadReadOnly());
        FakeProbe probe;
        const QVector<DoctorResult> results = healthyRun(probe, config, paths);
        QCOMPARE(results.at(4).status, Status::Warn);
        QCOMPARE(results.at(8).status, Status::Skip);
        QVERIFY(!QFileInfo::exists(configFile));
    }

    {
        QDir().mkpath(QFileInfo(configFile).absolutePath());
        QFile file(configFile);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("{ this is not json");
        file.close();

        Config config;
        QVERIFY(!config.loadReadOnly());
        FakeProbe probe;
        const QVector<DoctorResult> results = healthyRun(probe, config, paths);
        QCOMPARE(results.at(4).status, Status::Fail);
        QVERIFY(results.at(4).message.contains(configFile));
        QVERIFY2(results.at(4).message.contains(QStringLiteral("fix the JSON")),
                 qPrintable(results.at(4).message));
        QCOMPARE(exitCode(results), 1);
    }
}

void TestDoctor::dataDirectoriesAreCheckedForUsability()
{
    QTemporaryDir sandbox;
    QVERIFY(sandbox.isValid());
    writeConfig("{\"version\":3,\"layouts\":{\"12x8\":[]}}");
    Config config;
    QVERIFY(config.loadReadOnly());
    const QString configFile = configPath();

    // Missing working directories are a warning: Meez creates them when needed.
    {
        FakeProbe probe;
        const DoctorPaths paths{configFile, sandbox.filePath(QStringLiteral("absent")), QString(),
                                fontLicense(sandbox)};
        const QVector<DoctorResult> results = healthyRun(probe, config, paths);
        QCOMPARE(results.at(5).status, Status::Warn);
    }

    // A path that exists but is not a directory is a failure.
    {
        const QString filePath = sandbox.filePath(QStringLiteral("a-file"));
        QFile file(filePath);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("x");
        file.close();

        FakeProbe probe;
        const DoctorPaths paths{configFile, filePath, QString(), fontLicense(sandbox)};
        const QVector<DoctorResult> results = healthyRun(probe, config, paths);
        QCOMPARE(results.at(5).status, Status::Fail);
        QCOMPARE(exitCode(results), 1);
    }

    // A directory that cannot be written is also a failure.
    {
        const QString readOnly = sandbox.filePath(QStringLiteral("readonly"));
        QVERIFY(QDir().mkpath(readOnly));
        QVERIFY(QFile::setPermissions(readOnly, QFileDevice::ReadOwner | QFileDevice::ExeOwner));

        FakeProbe probe;
        const DoctorPaths paths{configFile, readOnly, QString(), fontLicense(sandbox)};
        const QVector<DoctorResult> results = healthyRun(probe, config, paths);
        QCOMPARE(results.at(5).status, Status::Fail);

        QFile::setPermissions(readOnly, QFileDevice::ReadOwner | QFileDevice::WriteOwner
                                            | QFileDevice::ExeOwner);
    }
}

void TestDoctor::exitCodeIsZeroUnlessACheckFails()
{
    QCOMPARE(exitCode(QVector<DoctorResult>{
                 {QStringLiteral("hyprland"), Status::Ok, QString()},
                 {QStringLiteral("fonts"), Status::Skip, QString()},
                 {QStringLiteral("config"), Status::Warn, QString()}}),
             0);
    QCOMPARE(exitCode(QVector<DoctorResult>{
                 {QStringLiteral("hyprland"), Status::Ok, QString()},
                 {QStringLiteral("config"), Status::Fail, QString()}}),
             1);
}

void TestDoctor::renderedTextHasTheDocumentedShape()
{
    QTemporaryDir sandbox;
    QVERIFY(sandbox.isValid());
    writeConfig("{\"version\":3,\"layouts\":{\"12x8\":[]}}");
    Config config;
    QVERIFY(config.loadReadOnly());

    FakeProbe probe;
    const DoctorPaths paths{configPath(), sandbox.filePath(QStringLiteral("data")), QString(),
                            fontLicense(sandbox)};
    prepareDataDirs(config, paths);
    const QVector<DoctorResult> results = healthyRun(probe, config, paths);

    const QString text = renderText(results);
    const QStringList lines = text.split(QLatin1Char('\n'));

    // Header: version, Qt, config path.
    QVERIFY2(lines.value(0).startsWith(QStringLiteral("meez ")), qPrintable(lines.value(0)));
    QVERIFY2(lines.value(1).startsWith(QStringLiteral("Qt ")), qPrintable(lines.value(1)));
    QVERIFY2(lines.value(2).startsWith(QStringLiteral("config: ")), qPrintable(lines.value(2)));

    for (int index = 0; index < kIds.size(); ++index) {
        const QString line = lines.value(4 + index);
        QVERIFY2(line.contains(QLatin1Char(' ') + kIds.at(index) + QLatin1Char(' ')),
                 qPrintable(line));
        const QString status = line.section(QLatin1Char(' '), 0, 0);
        QVERIFY2((QStringList{QStringLiteral("ok"), QStringLiteral("warn"),
                              QStringLiteral("fail"), QStringLiteral("skip")})
                     .contains(status),
                 qPrintable(line));
    }

    QVERIFY2(text.contains(QStringLiteral("summary: 9 ok, 0 warn, 0 fail, 0 skip")),
             qPrintable(text));
}

void TestDoctor::doctorWritesNothing()
{
    // Both trees are absent, the worst case: a first run must still create nothing.
    const QString configTree = QFileInfo(configPath()).absolutePath();
    const QString dataTree = QDir(g_dataHome).filePath(QStringLiteral("meez"));
    QDir(configTree).removeRecursively();
    QDir(dataTree).removeRecursively();
    QVERIFY2(!QFileInfo::exists(configTree), qPrintable(configTree));
    QVERIFY2(!QFileInfo::exists(dataTree), qPrintable(dataTree));

    const QByteArray configBefore = treeDigest(configTree);
    const QByteArray dataBefore = treeDigest(dataTree);

    Config config;
    QVERIFY(!config.loadReadOnly());
    FakeProbe probe;
    const QVector<DoctorResult> results = healthyRun(probe, config, DoctorPaths{});

    QCOMPARE(results.size(), 9);
    QCOMPARE(treeDigest(configTree), configBefore);
    QCOMPARE(treeDigest(dataTree), dataBefore);
    QVERIFY2(!QFileInfo::exists(configTree), qPrintable(configTree));
    QVERIFY2(!QFileInfo::exists(dataTree), qPrintable(dataTree));

    // And an existing tree keeps every byte, config included.
    writeConfig("{\"version\":3,\"layouts\":{\"12x8\":[]}}");
    QDir().mkpath(dataTree + QStringLiteral("/notes"));
    QFile note(dataTree + QStringLiteral("/notes/keep.md"));
    QVERIFY(note.open(QIODevice::WriteOnly));
    note.write("# keep\n");
    note.close();

    const QByteArray configBytes = readConfigBytes();
    const QByteArray existingConfig = treeDigest(configTree);
    const QByteArray existingData = treeDigest(dataTree);

    Config loaded;
    QVERIFY(loaded.loadReadOnly());
    FakeProbe second;
    const QVector<DoctorResult> again = healthyRun(second, loaded, DoctorPaths{});
    QCOMPARE(again.size(), 9);
    QCOMPARE(treeDigest(configTree), existingConfig);
    QCOMPARE(treeDigest(dataTree), existingData);
    QCOMPARE(readConfigBytes(), configBytes);
}

void TestDoctor::reportStaysInsideTheTimeBudget()
{
    QTemporaryDir sandbox;
    QVERIFY(sandbox.isValid());
    writeConfig("{\"version\":3,\"layouts\":{\"12x8\":[]}}");
    Config config;
    QVERIFY(config.loadReadOnly());

    // The real probe caps each command at 750 ms; this stand-in spends 800 ms per
    // spawn so the report-level 1500 ms deadline is the thing under test.
    FakeProbe probe;
    probe.delayMs = 800;
    probe.answers.insert(FakeProbe::key(QStringLiteral("hyprctl"), {QStringLiteral("version")}),
                         success("Hyprland 0.57.0\n"));
    probe.answers.insert(FakeProbe::key(QStringLiteral("hyprctl"),
                                        {QStringLiteral("monitors"), QStringLiteral("-j")}),
                         timedOut());
    probe.answers.insert(FakeProbe::key(QStringLiteral("hyprctl"),
                                        {QStringLiteral("clients"), QStringLiteral("-j")}),
                         timedOut());

    const DoctorPaths paths{configPath(), sandbox.filePath(QStringLiteral("data")), QString(),
                            fontLicense(sandbox)};
    QDir().mkpath(paths.dataDirectory);

    QElapsedTimer elapsed;
    elapsed.start();
    const QVector<DoctorResult> results = runChecks(probe, config, paths);
    const qint64 spent = elapsed.elapsed();

    QVERIFY2(spent < 2000, qPrintable(QString::number(spent)));
    QCOMPARE(results.size(), 9);
}

void TestDoctor::hangingRunnerIsCappedPerCommand()
{
    // R8's per-command ceiling, measured through the real kill path.
    SleepingProbe probe;
    QElapsedTimer elapsed;
    elapsed.start();
    const DoctorCommand command = probe.run(QStringLiteral("hyprctl"),
                                            {QStringLiteral("monitors"), QStringLiteral("-j")},
                                            DoctorProbe::CommandTimeoutMs);
    const qint64 spent = elapsed.elapsed();

    QVERIFY(command.timedOut);
    QVERIFY2(spent >= 700, qPrintable(QString::number(spent)));
    QVERIFY2(spent < 1500, qPrintable(QString::number(spent)));
}

void TestDoctor::perfBudget()
{
    // R13 as a real Qt benchmark (run with -v1 to read the median). The runner
    // sleeps 30 s, far past both the 750 ms command timeout and the 1500 ms
    // report deadline, so a median under 2000 ms is the deadline doing its job.
    QTemporaryDir sandbox;
    QVERIFY(sandbox.isValid());
    writeConfig("{\"version\":3,\"layouts\":{\"12x8\":[]}}");
    Config config;
    QVERIFY(config.loadReadOnly());

    const DoctorPaths paths{configPath(), sandbox.filePath(QStringLiteral("data")), QString(),
                            fontLicense(sandbox)};
    QDir().mkpath(paths.dataDirectory);

    SleepingProbe probe;
    QVector<DoctorResult> results;
    qint64 lastReportMs = 0;

    QBENCHMARK
    {
        QElapsedTimer timer;
        timer.start();
        results = runChecks(probe, config, paths);
        lastReportMs = timer.elapsed();
    }

    QCOMPARE(results.size(), 9);
    QVERIFY2(lastReportMs < 2000, qPrintable(QString::number(lastReportMs)));
}

void TestDoctor::doctorCliPinsExitCodesAndWritesNothing()
{
    // R8 end to end: the real binary staged in an install-shaped prefix, a
    // temporary XDG root and no compositor. The fonts check needs the OFL text
    // beside the binary, which only a packaged tree has.
    const QString built = QStringLiteral(MEEZ_BIN);
    QVERIFY2(QFileInfo::exists(built), qPrintable(built));

    QTemporaryDir cli;
    QVERIFY(cli.isValid());
    const QString prefix = cli.filePath(QStringLiteral("prefix"));
    QVERIFY(QDir().mkpath(prefix + QStringLiteral("/bin")));
    QVERIFY(QDir().mkpath(prefix + QStringLiteral("/share/licenses/meez")));
    const QString binary = prefix + QStringLiteral("/bin/meez");
    QVERIFY2(QFile::copy(built, binary), qPrintable(built));
    QVERIFY(QFile::setPermissions(binary, QFileDevice::ReadOwner | QFileDevice::WriteOwner
                                               | QFileDevice::ExeOwner | QFileDevice::ReadGroup
                                               | QFileDevice::ExeGroup | QFileDevice::ReadOther
                                               | QFileDevice::ExeOther));
    QFile ofl(prefix + QStringLiteral("/share/licenses/meez/Vazirmatn-OFL-1.1"));
    QVERIFY(ofl.open(QIODevice::WriteOnly | QIODevice::Truncate));
    ofl.write("SIL Open Font License 1.1\n");
    ofl.close();

    const QString configHome = cli.filePath(QStringLiteral("config"));
    const QString dataHome = cli.filePath(QStringLiteral("data"));
    const QString cacheHome = cli.filePath(QStringLiteral("cache"));
    const QString configTree = configHome + QStringLiteral("/meez");
    QVERIFY(QDir().mkpath(dataHome + QStringLiteral("/meez/notes")));

    struct Run
    {
        int code = -1;
        QByteArray output;
        QByteArray errors;
    };

    auto run = [&](const QStringList &arguments) {
        QProcess process;
        QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
        environment.insert(QStringLiteral("XDG_CONFIG_HOME"), configHome);
        environment.insert(QStringLiteral("XDG_DATA_HOME"), dataHome);
        environment.insert(QStringLiteral("XDG_CACHE_HOME"), cacheHome);
        environment.insert(QStringLiteral("QT_QPA_PLATFORM"), QStringLiteral("offscreen"));
        process.setProcessEnvironment(environment);
        process.start(binary, arguments);
        if (!process.waitForFinished(15000)) {
            process.kill();
            process.waitForFinished(1000);
            return Run{-1, process.readAllStandardOutput(), process.readAllStandardError()};
        }
        return Run{process.exitStatus() == QProcess::NormalExit ? process.exitCode() : -1,
                   process.readAllStandardOutput(), process.readAllStandardError()};
    };

    {
        // Missing config tree: reported, exit 0 because a warning is not a failure,
        // and the tree is still missing afterwards.
        QDir(configTree).removeRecursively();
        const Run missing = run({QStringLiteral("doctor")});
        QCOMPARE(missing.code, 0);
        QVERIFY2(missing.output.contains("warn config"), missing.output.constData());
        QVERIFY2(!QFileInfo::exists(configTree), qPrintable(configTree));
    }

    {
        QVERIFY(QDir().mkpath(configTree));
        const QString configFile = configTree + QStringLiteral("/config.json");
        QFile broken(configFile);
        QVERIFY(broken.open(QIODevice::WriteOnly));
        broken.write("{ this is not json");
        broken.close();
        const QByteArray before = readBytes(configFile);

        const Run failing = run({QStringLiteral("doctor")});
        QCOMPARE(failing.code, 1);
        QVERIFY2(failing.output.contains("fail config"), failing.output.constData());
        QCOMPARE(readBytes(configFile), before);
    }

    {
        const QString configFile = configTree + QStringLiteral("/config.json");
        QFile clean(configFile);
        QVERIFY(clean.open(QIODevice::WriteOnly | QIODevice::Truncate));
        clean.write("{\"version\":3,\"layouts\":{\"12x8\":[]}}");
        clean.close();
        const QByteArray before = readBytes(configFile);

        const Run passing = run({QStringLiteral("doctor")});
        QCOMPARE(passing.code, 0);
        QCOMPARE(readBytes(configFile), before);
    }

    {
        // A doctor invocation takes no arguments: exit 2, bad invocation.
        const Run bad = run({QStringLiteral("doctor"), QStringLiteral("--json")});
        QCOMPARE(bad.code, 2);
        QVERIFY2(bad.errors.contains("usage: meez doctor"), bad.errors.constData());
    }
}

int main(int argc, char *argv[])
{
    QTemporaryDir sandbox;
    if (!sandbox.isValid())
        return 1;
    g_configHome = sandbox.filePath(QStringLiteral("config"));
    g_dataHome = sandbox.filePath(QStringLiteral("data"));
    qputenv("XDG_CONFIG_HOME", g_configHome.toUtf8());
    qputenv("XDG_DATA_HOME", g_dataHome.toUtf8());
    qputenv("XDG_CACHE_HOME", sandbox.filePath(QStringLiteral("cache")).toUtf8());

    QCoreApplication app(argc, argv);
    QCoreApplication::setApplicationName(QStringLiteral("meez"));
    QCoreApplication::setOrganizationName(QString());
    QCoreApplication::setApplicationVersion(QStringLiteral("doctor-test"));

    TestDoctor test;
    return QTest::qExec(&test, argc, argv);
}

#include "tst_doctor.moc"
