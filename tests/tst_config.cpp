#include "core/Config.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStandardPaths>
#include <QStringList>
#include <QTemporaryDir>
#include <QtTest>

namespace {

// Set in main() from the temporary root, so a new test can prove it never saw the
// real user config (CONVENTIONS, tests).
QString g_configHome;
QString g_dataHome;

// The migration fixtures are committed source, read where they live, so a shape
// change is reviewable in the diff (the calendar corpus uses the same rule).
QString fixturePath(const QString &name)
{
    return QStringLiteral(MEEZ_CONFIG_FIXTURES_DIR "/") + name;
}

QJsonObject readJson(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    return QJsonDocument::fromJson(file.readAll()).object();
}

QByteArray readBytes(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    return file.readAll();
}

bool writeJson(const QString &path, const QJsonObject &root)
{
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return false;
    const qint64 written = file.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
    file.close();
    return written > 0;
}

// Copies a fixture over the sandbox config, the way a user's existing file is
// there on the first run of a newer build.
bool installFixture(const QString &name, const QString &destination)
{
    QDir().mkpath(QFileInfo(destination).absolutePath());
    QFile::remove(destination);
    return QFile::copy(fixturePath(name), destination);
}

// QCOMPARE(QJsonObject, QJsonObject) has no printable failure text; compact JSON
// is stable, byte-comparable and readable in a failure.
QByteArray compact(const QJsonValue &value)
{
    if (value.isArray())
        return QJsonDocument(value.toArray()).toJson(QJsonDocument::Compact);
    return QJsonDocument(value.toObject()).toJson(QJsonDocument::Compact);
}

// One JSON value as printable text: objects and arrays keep their shape, scalars
// stay readable in a failure message.
QString jsonText(const QJsonValue &value)
{
    if (value.isArray() || value.isObject())
        return QString::fromUtf8(compact(value));
    return value.toVariant().toString();
}

// Every widget id, rect and settings object in one layout, compared field by
// field: a whole-object compare would hide which entry was lost.
QString layoutDifference(const QJsonArray &actual, const QJsonArray &expected)
{
    if (actual.size() != expected.size())
        return QStringLiteral("widget count %1 != %2")
            .arg(actual.size())
            .arg(expected.size());
    for (int index = 0; index < expected.size(); ++index) {
        const QJsonObject want = expected.at(index).toObject();
        const QJsonObject have = actual.at(index).toObject();
        for (const char *key : {"id", "type", "col", "row", "colSpan", "rowSpan"}) {
            if (have.value(QLatin1String(key)) != want.value(QLatin1String(key))) {
                return QStringLiteral("widget %1: %2 %3 != %4")
                    .arg(index)
                    .arg(QLatin1String(key), jsonText(have.value(QLatin1String(key))),
                         jsonText(want.value(QLatin1String(key))));
            }
        }
        if (have.value(QStringLiteral("settings")) != want.value(QStringLiteral("settings"))) {
            return QStringLiteral("widget %1: settings %2 != %3")
                .arg(index)
                .arg(jsonText(have.value(QStringLiteral("settings"))),
                     jsonText(want.value(QStringLiteral("settings"))));
        }
    }
    return {};
}

} // namespace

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
    void v2FixtureRoundTripsWithoutLoss();
    void v3RehearsesDownToV2AndBack();
    void v1FixtureMigratesWithoutLoss();
    void noLayoutsFixtureDefaultsOnlyLayouts();
    void loadReadOnlyNeverSeeds();
    void loadReadOnlyReadsWithoutChangingBytes();
    void loadReadOnlyReportsBrokenAndRefusesSave();
    void fixturesLiveUnderTemporaryXdg();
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

void TestConfig::v2FixtureRoundTripsWithoutLoss()
{
    // R1: a real M2 file. Loads, resolves the v3 keys in memory, and a save
    // writes version 3 without losing a layout, a setting or an unknown key.
    Config config;
    QVERIFY(installFixture(QStringLiteral("config-v2.json"), config.configPath()));
    const QJsonObject source = readJson(config.configPath());
    QVERIFY(!source.isEmpty());
    const QJsonObject sourceLayouts = source.value(QStringLiteral("layouts")).toObject();
    QCOMPARE(sourceLayouts.keys(), (QStringList{QStringLiteral("12x8"), QStringLiteral("6x8")}));

    Config loaded;
    QVERIFY(loaded.load());
    QCOMPARE(compact(loaded.layouts()), compact(sourceLayouts));
    QCOMPARE(loaded.windowMode(), QStringLiteral("fullscreen"));

    // The three v3 keys are absent from the file and resolve to defaults without
    // being written just to be read (R1).
    QCOMPARE(loaded.locale(), QStringLiteral("en"));
    QCOMPARE(loaded.notesDirectory(), g_dataHome + QStringLiteral("/meez/notes"));
    QCOMPARE(loaded.calendarPaths(), QStringList{g_dataHome + QStringLiteral("/meez/calendar")});
    QVERIFY(!source.contains(QStringLiteral("locale")));
    QVERIFY(!source.contains(QStringLiteral("notes")));
    QVERIFY(!source.contains(QStringLiteral("calendar")));

    QVERIFY(loaded.save());

    Config reloaded;
    QVERIFY(reloaded.load());
    for (const QString &key : sourceLayouts.keys()) {
        const QString difference =
            layoutDifference(reloaded.layouts().value(key).toArray(),
                             sourceLayouts.value(key).toArray());
        QVERIFY2(difference.isEmpty(), qPrintable(key + QStringLiteral(": ") + difference));
    }
    QCOMPARE(compact(reloaded.layouts()), compact(sourceLayouts));
    QCOMPARE(reloaded.windowMode(), QStringLiteral("fullscreen"));
    QCOMPARE(reloaded.locale(), QStringLiteral("en"));
    QCOMPARE(reloaded.notesDirectory(), g_dataHome + QStringLiteral("/meez/notes"));

    // On disk: version 3, the layouts byte-for-byte, the unknown key still there.
    const QJsonObject stored = readJson(reloaded.configPath());
    QCOMPARE(stored.value(QStringLiteral("version")).toInt(), 3);
    QCOMPARE(compact(stored.value(QStringLiteral("layouts"))), compact(sourceLayouts));
    QCOMPARE(compact(stored.value(QStringLiteral("window"))),
             compact(source.value(QStringLiteral("window"))));
    QCOMPARE(compact(stored.value(QStringLiteral("unknownFromM2"))),
             compact(source.value(QStringLiteral("unknownFromM2"))));

    // Every setting, spelled out: an id/rect compare alone would accept a file
    // that dropped a settings object.
    const QJsonArray wide = stored.value(QStringLiteral("layouts"))
                                .toObject()
                                .value(QStringLiteral("12x8"))
                                .toArray();
    QCOMPARE(wide.size(), 3);
    QCOMPARE(wide.at(0).toObject().value(QStringLiteral("settings")).toObject()
                 .value(QStringLiteral("format"))
                 .toString(),
             QStringLiteral("12h"));
    QCOMPARE(wide.at(0).toObject().value(QStringLiteral("settings")).toObject()
                 .value(QStringLiteral("calendar"))
                 .toString(),
             QStringLiteral("jalali"));
    QCOMPARE(wide.at(1).toObject().value(QStringLiteral("settings")).toObject()
                 .value(QStringLiteral("title"))
                 .toString(),
             QStringLiteral("Today's tasks"));
    QCOMPARE(wide.at(1).toObject().value(QStringLiteral("settings")).toObject()
                 .value(QStringLiteral("future_key"))
                 .toInt(),
             42);
    QCOMPARE(wide.at(2).toObject().value(QStringLiteral("settings")).toObject()
                 .value(QStringLiteral("columns"))
                 .toInt(),
             4);
}

void TestConfig::v3RehearsesDownToV2AndBack()
{
    // R1's rehearsal (PLAN §4, migration obligations): v2 -> v3 -> v2 -> v3, where
    // the down step removes only the three v3 keys and sets "version": 2. Rollback
    // is that hand edit, not git revert, and layouts/settings survive every step.
    Config config;
    QVERIFY(installFixture(QStringLiteral("config-v2.json"), config.configPath()));
    QVERIFY(config.load());
    const QJsonObject layouts = config.layouts();

    // Make it a genuine v3 file: the three keys point at non-default paths.
    const QString notes = g_dataHome + QStringLiteral("/notes-v3");
    const QString calendar = g_dataHome + QStringLiteral("/calendar-v3");
    QJsonObject stored = readJson(config.configPath());
    stored.insert(QStringLiteral("locale"), QStringLiteral("fa"));
    stored.insert(QStringLiteral("notes"),
                  QJsonObject{{QStringLiteral("directory"), notes}});
    stored.insert(QStringLiteral("calendar"),
                  QJsonObject{{QStringLiteral("paths"), QJsonArray{calendar}}});
    QVERIFY(writeJson(config.configPath(), stored));

    Config v3;
    QVERIFY(v3.load());
    QCOMPARE(v3.locale(), QStringLiteral("fa"));
    QCOMPARE(v3.notesDirectory(), notes);
    QCOMPARE(v3.calendarPaths(), QStringList{calendar});
    QVERIFY(v3.save());
    QCOMPARE(readJson(v3.configPath()).value(QStringLiteral("version")).toInt(), 3);
    QCOMPARE(compact(readJson(v3.configPath()).value(QStringLiteral("layouts"))), compact(layouts));

    // Down: remove exactly the three v3 keys, set version 2, nothing else.
    QJsonObject down = readJson(v3.configPath());
    down.remove(QStringLiteral("locale"));
    down.remove(QStringLiteral("notes"));
    down.remove(QStringLiteral("calendar"));
    down.insert(QStringLiteral("version"), 2);
    QVERIFY(writeJson(v3.configPath(), down));

    Config v2;
    QVERIFY(v2.load());
    QCOMPARE(compact(v2.layouts()), compact(layouts));
    QCOMPARE(v2.windowMode(), QStringLiteral("fullscreen"));
    QCOMPARE(compact(readJson(v2.configPath()).value(QStringLiteral("unknownFromM2"))),
             compact(readJson(v3.configPath()).value(QStringLiteral("unknownFromM2"))));

    // The v3 keys default again, in memory only.
    QCOMPARE(v2.locale(), QStringLiteral("en"));
    QCOMPARE(v2.notesDirectory(), g_dataHome + QStringLiteral("/meez/notes"));
    QCOMPARE(v2.calendarPaths(), QStringList{g_dataHome + QStringLiteral("/meez/calendar")});

    // Up again: the next save is version 3 and the layouts are unchanged.
    QVERIFY(v2.save());
    Config back;
    QVERIFY(back.load());
    QCOMPARE(readJson(back.configPath()).value(QStringLiteral("version")).toInt(), 3);
    QCOMPARE(compact(back.layouts()), compact(layouts));
    QCOMPARE(back.locale(), QStringLiteral("en"));

    // The app never stores a backup next to the config (PLAN §4).
    QVERIFY(!QFileInfo::exists(back.configPath() + QStringLiteral(".bak")));
    QVERIFY(!QFileInfo::exists(back.configPath() + QLatin1Char('~')));
}

void TestConfig::v1FixtureMigratesWithoutLoss()
{
    // R1: a version 1 file with one "layout" array still migrates in memory and
    // writes the keyed shape on the next save, unknown key included.
    Config config;
    QVERIFY(installFixture(QStringLiteral("config-v1.json"), config.configPath()));
    const QJsonObject source = readJson(config.configPath());
    QVERIFY(!source.isEmpty());
    const QJsonArray legacy = source.value(QStringLiteral("layout")).toArray();
    QVERIFY(!legacy.isEmpty());

    Config migrated;
    QVERIFY(migrated.load());
    QCOMPARE(migrated.layouts().keys(), QStringList{QStringLiteral("12x8")});
    QCOMPARE(compact(migrated.layout()), compact(legacy));
    QCOMPARE(migrated.windowMode(), QStringLiteral("maximized"));
    // v1 had no v3 keys either; they resolve, not written yet.
    QCOMPARE(migrated.locale(), QStringLiteral("en"));
    QCOMPARE(migrated.calendarPaths(), QStringList{g_dataHome + QStringLiteral("/meez/calendar")});

    QVERIFY(migrated.save());
    const QJsonObject stored = readJson(migrated.configPath());
    QCOMPARE(stored.value(QStringLiteral("version")).toInt(), 3);
    QVERIFY2(!stored.contains(QStringLiteral("layout")), "the v1 key survived a save");
    QCOMPARE(compact(stored.value(QStringLiteral("layouts")).toObject()
                         .value(QStringLiteral("12x8"))),
             compact(legacy));
    QCOMPARE(compact(stored.value(QStringLiteral("unknownFromM1"))),
             compact(source.value(QStringLiteral("unknownFromM1"))));

    Config reloaded;
    QVERIFY(reloaded.load());
    QCOMPARE(layoutDifference(reloaded.layout(), legacy), QString());
    QCOMPARE(reloaded.windowMode(), QStringLiteral("maximized"));
}

void TestConfig::noLayoutsFixtureDefaultsOnlyLayouts()
{
    // R1: a missing layouts block defaults that key and never replaces the parsed
    // root. load() reports the defaulted key through its false return; the file is
    // still considered parsed, so a save is allowed and keeps the rest.
    Config config;
    QVERIFY(installFixture(QStringLiteral("config-no-layouts.json"), config.configPath()));
    const QJsonObject source = readJson(config.configPath());
    QVERIFY(!source.contains(QStringLiteral("layouts")));

    Config loaded;
    QVERIFY(!loaded.load());
    QVERIFY(loaded.isLoaded());
    QVERIFY(!loaded.layout().isEmpty());
    QCOMPARE(loaded.windowMode(), QStringLiteral("fullscreen"));

    QVERIFY(loaded.save());
    const QJsonObject stored = readJson(loaded.configPath());
    QCOMPARE(stored.value(QStringLiteral("version")).toInt(), 3);
    QVERIFY(!stored.value(QStringLiteral("layouts")).toObject().isEmpty());
    QCOMPARE(compact(stored.value(QStringLiteral("window"))),
             compact(source.value(QStringLiteral("window"))));
    QCOMPARE(compact(stored.value(QStringLiteral("unknownWithoutLayouts"))),
             compact(source.value(QStringLiteral("unknownWithoutLayouts"))));

    Config reloaded;
    QVERIFY(reloaded.load());
    QVERIFY(!reloaded.layout().isEmpty());
    QCOMPARE(reloaded.windowMode(), QStringLiteral("fullscreen"));
    QCOMPARE(compact(readJson(reloaded.configPath()).value(QStringLiteral("unknownWithoutLayouts"))),
             compact(source.value(QStringLiteral("unknownWithoutLayouts"))));
}

void TestConfig::loadReadOnlyNeverSeeds()
{
    // R8: doctor reads through this path, so a missing tree must stay missing.
    Config config;
    const QString tree = QFileInfo(config.configPath()).absolutePath();
    QDir(tree).removeRecursively();
    QVERIFY2(!QFileInfo::exists(tree), qPrintable(tree));

    QVERIFY(!config.loadReadOnly());
    QVERIFY(!config.isLoaded());
    QVERIFY(!config.save());
    QVERIFY2(!QFileInfo::exists(tree), qPrintable(tree));
    QVERIFY(!QFileInfo::exists(config.configPath()));
}

void TestConfig::loadReadOnlyReadsWithoutChangingBytes()
{
    Config config;
    QVERIFY(installFixture(QStringLiteral("config-v2.json"), config.configPath()));
    const QByteArray before = readBytes(config.configPath());
    QVERIFY(!before.isEmpty());

    QVERIFY(config.loadReadOnly());
    QVERIFY(config.isLoaded());
    QCOMPARE(compact(config.layouts()),
             compact(readJson(config.configPath()).value(QStringLiteral("layouts"))));
    // v2 resolves the v3 keys in memory and writes nothing just to be read.
    QCOMPARE(config.locale(), QStringLiteral("en"));
    QCOMPARE(readBytes(config.configPath()), before);

    // A parsed file without layouts is readable (unlike load(), which reports the
    // defaulted key through its return value) and the key is defaulted in memory.
    QFile file(config.configPath());
    QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
    file.write("{\"version\": 1}");
    file.close();
    const QByteArray noLayouts = readBytes(config.configPath());

    Config incomplete;
    QVERIFY(incomplete.loadReadOnly());
    QVERIFY(incomplete.isLoaded());
    QVERIFY(!incomplete.layout().isEmpty());
    QCOMPARE(readBytes(config.configPath()), noLayouts);
}

void TestConfig::loadReadOnlyReportsBrokenAndRefusesSave()
{
    Config config;
    const QString tree = QFileInfo(config.configPath()).absolutePath();
    QVERIFY(QDir().mkpath(tree));
    {
        QFile file(config.configPath());
        QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
        file.write("{ this is not json");
    }
    const QByteArray before = readBytes(config.configPath());

    Config broken;
    QVERIFY(!broken.loadReadOnly());
    QVERIFY(!broken.isLoaded());
    QVERIFY(!broken.layout().isEmpty()); // in memory only
    QVERIFY(!broken.save());
    QCOMPARE(readBytes(config.configPath()), before);
}

void TestConfig::fixturesLiveUnderTemporaryXdg()
{
    // No test in this binary may read or write the real user config.
    QVERIFY(!g_configHome.isEmpty());
    QVERIFY(!g_dataHome.isEmpty());
    QCOMPARE(qEnvironmentVariable("XDG_CONFIG_HOME"), g_configHome);
    QCOMPARE(qEnvironmentVariable("XDG_DATA_HOME"), g_dataHome);

    Config config;
    QVERIFY(config.configPath().startsWith(g_configHome + QLatin1Char('/')));
    QVERIFY(config.todoPath().startsWith(g_dataHome + QLatin1Char('/')));

    // The committed fixtures are where the compile definition says they are.
    QVERIFY(QFileInfo::exists(fixturePath(QStringLiteral("config-v1.json"))));
    QVERIFY(QFileInfo::exists(fixturePath(QStringLiteral("config-v2.json"))));
    QVERIFY(QFileInfo::exists(fixturePath(QStringLiteral("config-no-layouts.json"))));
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
    g_configHome = sandbox.filePath(QStringLiteral("config"));
    g_dataHome = sandbox.filePath(QStringLiteral("data"));

    QCoreApplication app(argc, argv);
    QCoreApplication::setApplicationName(QStringLiteral("meez"));
    QCoreApplication::setOrganizationName(QString());

    TestConfig test;
    return QTest::qExec(&test, argc, argv);
}

#include "tst_config.moc"
