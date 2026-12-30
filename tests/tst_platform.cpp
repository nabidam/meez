#include "platform/Platform.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTest>

// Hyprland 0.57 evaluates `hyprctl dispatch <arg>` as Lua, so the adapter builds Lua
// expressions. These tests pin the exact text that was verified on a live session;
// a change here is a change to what the compositor receives.
//
// The exposure rule is pinned against the same scrubbed `hyprctl clients/monitors`
// captures doctor uses. Hyprland has no minimize: the board is put away by
// switching workspace, where the client stays mapped and visible, so only the
// workspace/monitor comparison can tell that services must stop.
class TstPlatform : public QObject
{
    Q_OBJECT

private slots:
    void quotesPlainText();
    void escapesQuotesAndBackslashes();
    void escapesControlCharacters();
    void focusesByAddress();
    void launchesOnEmptyWorkspace();
    void focusesTheHomeWorkspace();
    void workspaceRulesFollowTheLauncherModes();
    void shellQuotingKeepsOneWord();
    void boardOnAHiddenWorkspaceIsNotExposed();
    void boardOnAnotherMonitorsActiveWorkspaceIsExposed();
    void boardOnAVisibleSpecialIsExposed();
    void boardOnAnInvisibleSpecialIsNotExposed();
    void boardAbsentIsNotExposed();
    void hyprlandAbsentMeansExposed();
};

namespace {

QJsonArray fixture(const char *name)
{
    QFile file(QStringLiteral(MEEZ_DOCTOR_FIXTURES_DIR "/") + QLatin1String(name));
    if (!file.open(QIODevice::ReadOnly))
        return {};
    return QJsonDocument::fromJson(file.readAll()).array();
}

QJsonArray monitorsWith(const QJsonArray &base, const QString &active,
                        const QString &special = QString())
{
    QJsonArray copy = base;
    QJsonObject monitor = copy.at(0).toObject();
    QJsonObject activeWorkspace = monitor.value(QStringLiteral("activeWorkspace")).toObject();
    activeWorkspace.insert(QStringLiteral("name"), active);
    monitor.insert(QStringLiteral("activeWorkspace"), activeWorkspace);
    QJsonObject specialWorkspace = monitor.value(QStringLiteral("specialWorkspace")).toObject();
    specialWorkspace.insert(QStringLiteral("name"), special);
    monitor.insert(QStringLiteral("specialWorkspace"), specialWorkspace);
    copy.replace(0, monitor);
    return copy;
}

QJsonArray boardOn(const QJsonArray &base, const QString &workspace, bool mapped = true,
                   bool hidden = false)
{
    QJsonArray copy = base;
    for (qsizetype i = 0; i < copy.size(); ++i) {
        QJsonObject client = copy.at(i).toObject();
        if (client.value(QStringLiteral("class")).toString() != QLatin1String("meez"))
            continue;
        QJsonObject workspaceObject = client.value(QStringLiteral("workspace")).toObject();
        workspaceObject.insert(QStringLiteral("name"), workspace);
        client.insert(QStringLiteral("workspace"), workspaceObject);
        client.insert(QStringLiteral("mapped"), mapped);
        client.insert(QStringLiteral("hidden"), hidden);
        copy.replace(i, client);
        break;
    }
    return copy;
}

} // namespace

void TstPlatform::quotesPlainText()
{
    QCOMPARE(Platform::luaString(QStringLiteral("meez")), QStringLiteral("\"meez\""));
}

void TstPlatform::escapesQuotesAndBackslashes()
{
    QCOMPARE(Platform::luaString(QStringLiteral("say \"hi\"")),
             QStringLiteral("\"say \\\"hi\\\"\""));
    QCOMPARE(Platform::luaString(QStringLiteral("C:\\tmp")),
             QStringLiteral("\"C:\\\\tmp\""));
}

void TstPlatform::escapesControlCharacters()
{
    QCOMPARE(Platform::luaString(QStringLiteral("a\nb")), QStringLiteral("\"a\\nb\""));
    // Lua decimal escapes are three digits, so \1 would otherwise eat the next char.
    QCOMPARE(Platform::luaString(QStringLiteral("a\x01" "1")),
             QStringLiteral("\"a\\0011\""));
}

void TstPlatform::focusesByAddress()
{
    QCOMPARE(Platform::focusWindowLua(QStringLiteral("0x5574fa868dd0")),
             QStringLiteral("hl.dsp.focus({ window = \"address:0x5574fa868dd0\" })"));
}

void TstPlatform::launchesOnEmptyWorkspace()
{
    QCOMPARE(Platform::execLua(QStringLiteral("kitty --class meez-test")),
             QStringLiteral(
                 "hl.dsp.exec_cmd(\"kitty --class meez-test\", "
                 "{ workspace = \"emptyn silent\" })"));
}

void TstPlatform::workspaceRulesFollowTheLauncherModes()
{
    // A typed name or number always wins, whatever mode is stored. This is the
    // direct workspace text box: the user should not have to flip another field.
    QCOMPARE(Platform::workspaceRule(QStringLiteral("new"), QStringLiteral("3")),
             QStringLiteral("3 silent"));
    QCOMPARE(Platform::workspaceRule(QStringLiteral("current"), QStringLiteral("3")),
             QStringLiteral("3 silent"));
    QCOMPARE(Platform::workspaceRule(QStringLiteral("named"), QStringLiteral("3")),
             QStringLiteral("3 silent"));
    QCOMPARE(Platform::workspaceRule(QStringLiteral("named"), QStringLiteral("web")),
             QStringLiteral("name:web silent"));
    QCOMPARE(Platform::workspaceRule(QStringLiteral("new"), QStringLiteral("name:web")),
             QStringLiteral("name:web silent"));
    QCOMPARE(Platform::workspaceRule(QStringLiteral("current"),
                                     QStringLiteral("special:scratch")),
             QStringLiteral("special:scratch silent"));
    QCOMPARE(Platform::workspaceRule(QStringLiteral("new"), QStringLiteral("  web  ")),
             QStringLiteral("name:web silent"));

    // No target: New and an empty Named keep the shortcut default, a fresh empty
    // workspace, silent, so the board stays where it is (ADR-010). Current means
    // no workspace rule at all, so the app opens where the board is.
    QCOMPARE(Platform::workspaceRule(QStringLiteral("new"), QString()),
             QStringLiteral("emptyn silent"));
    QCOMPARE(Platform::workspaceRule(QStringLiteral("named"), QString()),
             QStringLiteral("emptyn silent"));
    QCOMPARE(Platform::workspaceRule(QStringLiteral("current"), QString()),
             QString());
    // An unknown mode is a new workspace, never an accidental current one.
    QCOMPARE(Platform::workspaceRule(QStringLiteral("elsewhere"), QString()),
             QStringLiteral("emptyn silent"));

    // The current-workspace form drops the options argument entirely.
    QCOMPARE(Platform::execLua(QStringLiteral("kitty"), QString()),
             QStringLiteral("hl.dsp.exec_cmd(\"kitty\")"));
    QCOMPARE(Platform::execLua(QStringLiteral("kitty"), QStringLiteral("name:web silent")),
             QStringLiteral("hl.dsp.exec_cmd(\"kitty\", "
                            "{ workspace = \"name:web silent\" })"));
}

void TstPlatform::shellQuotingKeepsOneWord()
{
    QCOMPARE(Platform::shellQuote(QStringLiteral("/home/me/My Projects")),
             QStringLiteral("'/home/me/My Projects'"));
    QCOMPARE(Platform::shellQuote(QStringLiteral("it's")),
             QStringLiteral("'it'\\''s'"));
    QCOMPARE(Platform::shellQuote(QString()), QStringLiteral("''"));
    QCOMPARE(Platform::shellQuote(QStringLiteral("plain")), QStringLiteral("'plain'"));
}

void TstPlatform::focusesTheHomeWorkspace()
{
    QCOMPARE(Platform::focusWorkspaceLua(QStringLiteral("name:home")),
             QStringLiteral("hl.dsp.focus({ workspace = \"name:home\" })"));
}

void TstPlatform::boardOnAHiddenWorkspaceIsNotExposed()
{
    // Live step 5: board on `home`, compositor on workspace 3. The client stays
    // mapped and visible, so only the workspace comparison can see it.
    const QJsonArray clients = fixture("clients-board-maximized.json");
    const QJsonArray monitors = monitorsWith(fixture("monitors-one.json"), QStringLiteral("3"));
    QVERIFY(!Platform::evaluateExposure(clients, monitors, true));

    // A missing workspace with no monitor showing it is equally not exposed.
    QVERIFY(!Platform::evaluateExposure(clients,
                                        monitorsWith(fixture("monitors-one.json"),
                                                     QStringLiteral("9")),
                                        true));

    // The same board on the monitor's own workspace is exposed.
    QVERIFY(Platform::evaluateExposure(clients,
                                       monitorsWith(fixture("monitors-one.json"),
                                                    QStringLiteral("home")),
                                       true));

    // A hidden or unmapped client is never exposed, even on the active workspace.
    const QJsonArray hiddenMonitors =
        monitorsWith(fixture("monitors-one.json"), QStringLiteral("home"));
    QVERIFY(!Platform::evaluateExposure(boardOn(clients, QStringLiteral("home"), true, true),
                                        hiddenMonitors, true));
    QVERIFY(!Platform::evaluateExposure(boardOn(clients, QStringLiteral("home"), false, false),
                                        hiddenMonitors, true));
}

void TstPlatform::boardOnAnotherMonitorsActiveWorkspaceIsExposed()
{
    // BOARD on MONITOR-2 while MONITOR-1 is focused: off-focus but on screen.
    const QJsonArray clients = fixture("clients-two-monitors.json");
    const QJsonArray monitors = fixture("monitors-two.json");
    QVERIFY(Platform::evaluateExposure(clients, monitors, true));
}

void TstPlatform::boardOnAVisibleSpecialIsExposed()
{
    const QJsonArray clients =
        boardOn(fixture("clients-board-maximized.json"), QStringLiteral("special:minimized"));
    const QJsonArray monitors = monitorsWith(fixture("monitors-one.json"), QStringLiteral("6"),
                                             QStringLiteral("special:minimized"));
    QVERIFY(Platform::evaluateExposure(clients, monitors, true));
}

void TstPlatform::boardOnAnInvisibleSpecialIsNotExposed()
{
    // The board still lives on `special:minimized`, but no monitor shows it.
    const QJsonArray clients =
        boardOn(fixture("clients-board-maximized.json"), QStringLiteral("special:minimized"));
    const QJsonArray monitors = monitorsWith(fixture("monitors-one.json"), QStringLiteral("6"));
    QVERIFY(!Platform::evaluateExposure(clients, monitors, true));
}

void TstPlatform::boardAbsentIsNotExposed()
{
    // Startup: Hyprland answers clearly but the board has not mapped yet. Nothing
    // is exposed, so a launch while `home` is hidden runs nothing; the next capture
    // with the board on the active workspace exposes it.
    const QJsonArray absent = fixture("clients-no-board.json");
    const QJsonArray hidden = monitorsWith(fixture("monitors-one.json"), QStringLiteral("3"));
    QVERIFY(!Platform::evaluateExposure(absent, hidden, true));

    const QJsonArray board = fixture("clients-board-maximized.json");
    const QJsonArray shown = monitorsWith(fixture("monitors-one.json"), QStringLiteral("home"));
    QVERIFY(Platform::evaluateExposure(board, shown, true));
}

void TstPlatform::hyprlandAbsentMeansExposed()
{
    // Tests and offscreen runs have no compositor; services keep working.
    const QJsonArray clients = fixture("clients-board-maximized.json");
    const QJsonArray monitors = monitorsWith(fixture("monitors-one.json"), QStringLiteral("3"));
    QVERIFY(Platform::evaluateExposure(clients, monitors, false));
}

QTEST_MAIN(TstPlatform)
#include "tst_platform.moc"
