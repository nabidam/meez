#include "core/Config.h"

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QStandardPaths>
#include <QtTest>

class TestConfig : public QObject
{
    Q_OBJECT

private slots:
    void firstRunCreatesTheFile();
    void defaultsDescribeTheBoard();
    void saveRoundTripsALayout();
    void legacyLayoutMigrates();
    void layoutsRoundTrip();
    void settingsRoundTrip();
    void brokenJsonIsNotOverwritten();
    void unreadableFileIsNotOverwritten();
    void missingLayoutFallsBackToDefaults();
    void windowModeDefaultsToMaximized();
    void windowModeReadsFullscreen();
    void unknownWindowModeFallsBack();
    void cleanup();
};

void TestConfig::firstRunCreatesTheFile()
{
    QFile::remove(QDir(QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation))
                      .filePath(QStringLiteral("config.json")));

    Config config;
    QVERIFY(config.load());
    QVERIFY(QFile::exists(config.configPath()));
    QVERIFY(config.todoPath().endsWith(QStringLiteral("/todo.md")));
}

void TestConfig::defaultsDescribeTheBoard()
{
    Config config;
    QVERIFY(config.load());
    const QJsonArray layout = config.layout();
    QVERIFY(!layout.isEmpty());

    bool sawClock = false;
    bool sawTodo = false;
    for (const QJsonValue &value : layout) {
        const QJsonObject widget = value.toObject();
        QVERIFY(widget.value(QStringLiteral("col")).toInt() >= 0);
        QVERIFY(widget.value(QStringLiteral("colSpan")).toInt() >= 1);
        QVERIFY(widget.value(QStringLiteral("settings")).isObject());
        if (widget.value(QStringLiteral("type")).toString() == QLatin1String("clock"))
            sawClock = true;
        if (widget.value(QStringLiteral("type")).toString() == QLatin1String("todo"))
            sawTodo = true;
    }
    QVERIFY(sawClock);
    QVERIFY(sawTodo);

    // Every default widget must fit the 12x8 grid.
    for (const QJsonValue &value : layout) {
        const QJsonObject widget = value.toObject();
        QVERIFY(widget.value(QStringLiteral("col")).toInt()
                    + widget.value(QStringLiteral("colSpan")).toInt()
                <= 12);
        QVERIFY(widget.value(QStringLiteral("row")).toInt()
                    + widget.value(QStringLiteral("rowSpan")).toInt()
                <= 8);
    }
}

void TestConfig::saveRoundTripsALayout()
{
    Config config;
    QVERIFY(config.load());

    QFile file(config.configPath());
    QVERIFY(file.open(QIODevice::ReadOnly));
    QJsonObject root = QJsonDocument::fromJson(file.readAll()).object();
    file.close();

    QJsonObject layouts = root.value(QStringLiteral("layouts")).toObject();
    QJsonArray layout = layouts.value(QStringLiteral("12x8")).toArray();
    QVERIFY(!layout.isEmpty());
    QJsonObject first = layout.at(0).toObject();
    first.insert(QStringLiteral("col"), 7);
    first.insert(QStringLiteral("row"), 5);
    first.insert(QStringLiteral("colSpan"), 5);
    first.insert(QStringLiteral("rowSpan"), 3);
    layout.replace(0, first);
    layouts.insert(QStringLiteral("12x8"), layout);
    root.insert(QStringLiteral("layouts"), layouts);

    QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
    file.write(QJsonDocument(root).toJson());
    file.close();

    Config reloaded;
    QVERIFY(reloaded.load());
    const QJsonObject stored = reloaded.layout().at(0).toObject();
    QCOMPARE(stored.value(QStringLiteral("col")).toInt(), 7);
    QCOMPARE(stored.value(QStringLiteral("row")).toInt(), 5);
    QCOMPARE(stored.value(QStringLiteral("colSpan")).toInt(), 5);
    QCOMPARE(stored.value(QStringLiteral("rowSpan")).toInt(), 3);
}

void TestConfig::legacyLayoutMigrates()
{
    Config config;
    QVERIFY(config.load());

    // M1 shape: one "layout" array, no "layouts" object.
    const QJsonArray legacy = config.layout();
    QFile file(config.configPath());
    QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
    file.write(QJsonDocument(QJsonObject{{QStringLiteral("version"), 1},
                                         {QStringLiteral("layout"), legacy}})
                   .toJson());
    file.close();

    Config migrated;
    QVERIFY(migrated.load());
    QVERIFY(migrated.layouts().contains(QStringLiteral("12x8")));
    QCOMPARE(migrated.layout().size(), legacy.size());
}

void TestConfig::layoutsRoundTrip()
{
    Config config;
    QVERIFY(config.load());
    QJsonObject layouts = config.layouts();
    QVERIFY(!layouts.isEmpty());

    QJsonArray narrow = layouts.value(QStringLiteral("12x8")).toArray();
    layouts.insert(QStringLiteral("6x8"), narrow);
    config.setLayouts(layouts);
    QVERIFY(config.save());

    Config reloaded;
    QVERIFY(reloaded.load());
    QVERIFY(reloaded.layouts().contains(QStringLiteral("6x8")));
    QCOMPARE(reloaded.layouts().value(QStringLiteral("6x8")).toArray().size(), narrow.size());
}

void TestConfig::settingsRoundTrip()
{
    Config config;
    QVERIFY(config.load());

    QJsonObject layouts = config.layouts();
    QJsonArray wide = layouts.value(QStringLiteral("12x8")).toArray();
    QVERIFY(!wide.isEmpty());
    QJsonObject first = wide.at(0).toObject();
    first.insert(QStringLiteral("settings"),
                 QJsonObject{{QStringLiteral("format"), QStringLiteral("12h")},
                             {QStringLiteral("seconds"), false},
                             {QStringLiteral("calendar"), QStringLiteral("jalali")},
                             {QStringLiteral("future_key"), 42}});
    wide.replace(0, first);
    layouts.insert(QStringLiteral("12x8"), wide);
    config.setLayouts(layouts);
    QVERIFY(config.save());

    Config reloaded;
    QVERIFY(reloaded.load());
    const QJsonObject stored = reloaded.layout().at(0).toObject()
                                   .value(QStringLiteral("settings")).toObject();
    QCOMPARE(stored.value(QStringLiteral("format")).toString(), QStringLiteral("12h"));
    QCOMPARE(stored.value(QStringLiteral("seconds")).toBool(), false);
    QCOMPARE(stored.value(QStringLiteral("calendar")).toString(), QStringLiteral("jalali"));
    // Settings stay with the instance, unknown keys included (docs/13 section 9).
    QCOMPARE(stored.value(QStringLiteral("future_key")).toInt(), 42);
}

void TestConfig::brokenJsonIsNotOverwritten()
{
    Config config;
    QVERIFY(config.load());

    QFile file(config.configPath());
    QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
    file.write("{ this is not json");
    file.close();

    Config broken;
    QVERIFY(!broken.load());
    QVERIFY(!broken.layout().isEmpty()); // in memory, not on disk

    QFile after(config.configPath());
    QVERIFY(after.open(QIODevice::ReadOnly));
    QCOMPARE(after.readAll(), QByteArray("{ this is not json"));
}

void TestConfig::unreadableFileIsNotOverwritten()
{
    Config config;
    QVERIFY(config.load());
    QVERIFY(config.save());

    const QString path = config.configPath();
    QByteArray before;
    {
        QFile file(path);
        QVERIFY(file.open(QIODevice::ReadOnly));
        before = file.readAll();
    }
    QVERIFY(!before.isEmpty());

    QVERIFY(QFile::setPermissions(path, QFile::Permissions()));

    // Root and some filesystems ignore file permissions. Restore the file and say
    // so instead of asserting something the environment cannot express.
    bool stillReadable = false;
    {
        QFile probe(path);
        stillReadable = probe.open(QIODevice::ReadOnly);
        probe.close();
    }
    if (stillReadable) {
        QVERIFY(QFile::setPermissions(path, QFileDevice::ReadOwner | QFileDevice::WriteOwner));
        QSKIP("file permissions are not enforced here; cannot make the config unreadable");
    }

    // An existing but unreadable file is not a first run: the loaded flag stays
    // false, the defaults stay in memory only, and save() refuses (R1).
    Config unreadable;
    QVERIFY(!unreadable.load());
    QVERIFY(!unreadable.isLoaded());
    QVERIFY(!unreadable.layout().isEmpty());
    QVERIFY(!unreadable.save());

    QVERIFY(QFile::setPermissions(path, QFileDevice::ReadOwner | QFileDevice::WriteOwner));

    QFile after(path);
    QVERIFY(after.open(QIODevice::ReadOnly));
    QCOMPARE(after.readAll(), before);
}

void TestConfig::missingLayoutFallsBackToDefaults()
{
    Config config;
    QVERIFY(config.load());

    QFile file(config.configPath());
    QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
    file.write("{\"version\": 1}");
    file.close();

    Config incomplete;
    QVERIFY(!incomplete.load());
    QVERIFY(!incomplete.layout().isEmpty());
}

void TestConfig::windowModeDefaultsToMaximized()
{
    Config config;
    QVERIFY(config.load());
    QCOMPARE(config.windowMode(), QStringLiteral("maximized"));
}

void TestConfig::windowModeReadsFullscreen()
{
    Config config;
    QVERIFY(config.load());
    QVERIFY(config.save());

    QFile file(config.configPath());
    QVERIFY(file.open(QIODevice::ReadOnly));
    QJsonObject root = QJsonDocument::fromJson(file.readAll()).object();
    file.close();
    root.insert(QStringLiteral("window"),
                QJsonObject{{QStringLiteral("mode"), QStringLiteral("fullscreen")}});
    QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
    file.write(QJsonDocument(root).toJson());
    file.close();

    Config reloaded;
    QVERIFY(reloaded.load());
    QCOMPARE(reloaded.windowMode(), QStringLiteral("fullscreen"));
}

void TestConfig::unknownWindowModeFallsBack()
{
    Config config;
    QVERIFY(config.load());

    QFile file(config.configPath());
    QVERIFY(file.open(QIODevice::ReadOnly));
    QJsonObject root = QJsonDocument::fromJson(file.readAll()).object();
    file.close();
    root.insert(QStringLiteral("window"),
                QJsonObject{{QStringLiteral("mode"), QStringLiteral("cover-bar")}});
    QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
    file.write(QJsonDocument(root).toJson());
    file.close();

    Config reloaded;
    QVERIFY(reloaded.load());
    QCOMPARE(reloaded.windowMode(), QStringLiteral("maximized"));
}

void TestConfig::cleanup()
{
    QFile::remove(QDir(QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation))
                      .filePath(QStringLiteral("config.json")));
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

    TestConfig test;
    return QTest::qExec(&test, argc, argv);
}

#include "tst_config.moc"
