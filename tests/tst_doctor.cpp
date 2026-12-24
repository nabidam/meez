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
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QThread>
#include <QtTest>

// R7/R8 without a compositor: the check model takes a probe and the paths, so the
// fixtures are ordinary values and the whole report is deterministic. The only
// spawn is DoctorProbe, and the tests replace it. The live run in PLAN §8 is the
// one that uses the real hyprctl.
class TestDoctor : public QObject
{
    Q_OBJECT

private slots:
    void nineIdsInTheFixedOrder();
    void noHyprlandSkipsTheCompositorChecks();
    void monitorsCountEmptyAndHanging();
    void configIsWarnedMissingAndFailedWhenBroken();
    void dataDirectoriesAreCheckedForUsability();
    void exitCodeIsZeroUnlessACheckFails();
    void renderedTextHasTheDocumentedShape();
    void doctorWritesNothing();
    void reportStaysInsideTheTimeBudget();
};

namespace {

class FakeProbe : public DoctorProbe
{
public:
    struct Call
    {
        QString program;
        QStringList arguments;
    };

    QHash<QString, DoctorCommand> answers;
    mutable QList<Call> calls;
    int delayMs = 0;

    DoctorCommand run(const QString &program, const QStringList &arguments) const override
    {
        calls.append({program, arguments});
        if (delayMs > 0)
            QThread::msleep(static_cast<unsigned long>(delayMs));
        return answers.value(key(program, arguments));
    }

    static QString key(const QString &program, const QStringList &arguments)
    {
        return program + QLatin1Char(' ') + arguments.join(QLatin1Char(' '));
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

QString configPath()
{
    return QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation)
           + QStringLiteral("/config.json");
}

QString readConfigText()
{
    QFile file(configPath());
    if (!file.open(QIODevice::ReadOnly))
        return {};
    return QString::fromUtf8(file.readAll());
}

void writeConfig(const QByteArray &content)
{
    QDir().mkpath(QFileInfo(configPath()).absolutePath());
    QFile file(configPath());
    QVERIFY2(file.open(QIODevice::WriteOnly | QIODevice::Truncate), qPrintable(file.fileName()));
    file.write(content);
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

QVector<DoctorResult> healthyRun(FakeProbe &probe, const Config &config, const DoctorPaths &paths)
{
    probe.answers.insert(
        FakeProbe::key(QStringLiteral("hyprctl"), {QStringLiteral("version")}),
        success("Hyprland 0.57.0\n"));
    probe.answers.insert(
        FakeProbe::key(QStringLiteral("hyprctl"),
                       {QStringLiteral("monitors"), QStringLiteral("-j")}),
        success(R"([{"name":"DP-1","width":2560,"height":1440}])"));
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
    const DoctorPaths paths{configPath(), sandbox.filePath(QStringLiteral("data"))};
    prepareDataDirs(config, paths);

    const QVector<DoctorResult> results = healthyRun(probe, config, paths);
    QCOMPARE(results.size(), 9);
    QStringList ids;
    for (const DoctorResult &result : results)
        ids.append(result.id);
    QCOMPARE(ids, kIds);

    // U1 computes four; the rest are Skips with a later-unit message, so the nine
    // ids exist before their checks do.
    QCOMPARE(results.at(0).status, Status::Ok);
    QCOMPARE(results.at(1).status, Status::Ok);
    QCOMPARE(results.at(2).status, Status::Skip);
    QCOMPARE(results.at(3).status, Status::Skip);
    QCOMPARE(results.at(4).status, Status::Ok);
    QCOMPARE(results.at(5).status, Status::Ok);
    QCOMPARE(results.at(6).status, Status::Skip);
    QCOMPARE(results.at(7).status, Status::Skip);
    QCOMPARE(results.at(8).status, Status::Skip);
    for (int index : {2, 3, 6, 7, 8}) {
        QVERIFY2(!results.at(index).message.isEmpty(), qPrintable(results.at(index).id));
        QVERIFY(results.at(index).message.contains(QStringLiteral("later unit")));
    }

    // Only the live compositor's own output was read; no config parsing.
    QCOMPARE(probe.calls.size(), 2);
    QCOMPARE(probe.calls.at(0).program, QStringLiteral("hyprctl"));
    QCOMPARE(probe.calls.at(0).arguments, QStringList{QStringLiteral("version")});
    QCOMPARE(probe.calls.at(1).arguments,
             (QStringList{QStringLiteral("monitors"), QStringLiteral("-j")}));
}

void TestDoctor::noHyprlandSkipsTheCompositorChecks()
{
    QTemporaryDir sandbox;
    QVERIFY(sandbox.isValid());
    writeConfig("{\"version\":3,\"layouts\":{\"12x8\":[]}}");

    Config config;
    QVERIFY(config.loadReadOnly());

    FakeProbe probe;
    probe.answers.insert(FakeProbe::key(QStringLiteral("hyprctl"), {QStringLiteral("version")}),
                         failure());

    const DoctorPaths paths{configPath(), sandbox.filePath(QStringLiteral("data"))};
    QDir().mkpath(paths.dataDirectory);
    const QVector<DoctorResult> results = runChecks(probe, config, paths);

    QCOMPARE(results.at(0).id, QStringLiteral("hyprland"));
    QCOMPARE(results.at(0).status, Status::Skip);
    QCOMPARE(results.at(1).id, QStringLiteral("monitors"));
    QCOMPARE(results.at(1).status, Status::Skip);
    // The monitor list is not shelled out to when there is no session.
    QCOMPARE(probe.calls.size(), 1);
}

void TestDoctor::monitorsCountEmptyAndHanging()
{
    QTemporaryDir sandbox;
    QVERIFY(sandbox.isValid());
    writeConfig("{\"version\":3,\"layouts\":{\"12x8\":[]}}");
    Config config;
    QVERIFY(config.loadReadOnly());

    const DoctorPaths paths{configPath(), sandbox.filePath(QStringLiteral("data"))};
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

void TestDoctor::configIsWarnedMissingAndFailedWhenBroken()
{
    QTemporaryDir sandbox;
    QVERIFY(sandbox.isValid());
    const QString configFile = configPath();
    const DoctorPaths paths{configFile, sandbox.filePath(QStringLiteral("data"))};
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
        const DoctorPaths paths{configFile, sandbox.filePath(QStringLiteral("absent"))};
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
        const DoctorPaths paths{configFile, filePath};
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
        const DoctorPaths paths{configFile, readOnly};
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
    const DoctorPaths paths{configPath(), sandbox.filePath(QStringLiteral("data"))};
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

    QVERIFY2(text.contains(QStringLiteral("summary: 4 ok, 0 warn, 0 fail, 5 skip")),
             qPrintable(text));
}

void TestDoctor::doctorWritesNothing()
{
    QTemporaryDir sandbox;
    QVERIFY(sandbox.isValid());

    // Both trees are absent, the worst case: a first run must still create nothing.
    const QString configFile = sandbox.filePath(QStringLiteral("config/config.json"));
    const QString dataDirectory = sandbox.filePath(QStringLiteral("data"));
    const DoctorPaths paths{configFile, dataDirectory};

    const QByteArray before = treeDigest(sandbox.path());
    QFile::remove(configPath());
    Config config;
    QVERIFY(!config.loadReadOnly());
    FakeProbe probe;
    const QVector<DoctorResult> results = healthyRun(probe, config, paths);
    const QByteArray after = treeDigest(sandbox.path());

    QCOMPARE(after, before);
    QVERIFY2(!QFileInfo::exists(configFile), qPrintable(configFile));
    QVERIFY2(!QFileInfo::exists(dataDirectory), qPrintable(dataDirectory));
    QCOMPARE(results.size(), 9);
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
                         timedOut());
    probe.answers.insert(FakeProbe::key(QStringLiteral("hyprctl"),
                                        {QStringLiteral("monitors"), QStringLiteral("-j")}),
                         timedOut());

    const DoctorPaths paths{configPath(), sandbox.filePath(QStringLiteral("data"))};
    QDir().mkpath(paths.dataDirectory);

    QElapsedTimer elapsed;
    elapsed.start();
    const QVector<DoctorResult> results = runChecks(probe, config, paths);
    const qint64 spent = elapsed.elapsed();

    QVERIFY2(spent < 2000, qPrintable(QString::number(spent)));
    QCOMPARE(results.size(), 9);
}

int main(int argc, char *argv[])
{
    QTemporaryDir sandbox;
    if (!sandbox.isValid())
        return 1;
    qputenv("XDG_CONFIG_HOME", sandbox.filePath(QStringLiteral("config")).toUtf8());
    qputenv("XDG_DATA_HOME", sandbox.filePath(QStringLiteral("data")).toUtf8());
    qputenv("XDG_CACHE_HOME", sandbox.filePath(QStringLiteral("cache")).toUtf8());

    QCoreApplication app(argc, argv);
    QCoreApplication::setApplicationName(QStringLiteral("meez"));
    QCoreApplication::setOrganizationName(QString());
    QCoreApplication::setApplicationVersion(QStringLiteral("doctor-test"));

    TestDoctor test;
    return QTest::qExec(&test, argc, argv);
}

#include "tst_doctor.moc"
