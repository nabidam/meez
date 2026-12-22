#include "platform/Platform.h"

#include <QTest>

// Hyprland 0.57 evaluates `hyprctl dispatch <arg>` as Lua, so the adapter builds Lua
// expressions. These tests pin the exact text that was verified on a live session;
// a change here is a change to what the compositor receives.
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
};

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

void TstPlatform::focusesTheHomeWorkspace()
{
    QCOMPARE(Platform::focusWorkspaceLua(QStringLiteral("name:home")),
             QStringLiteral("hl.dsp.focus({ workspace = \"name:home\" })"));
}

QTEST_MAIN(TstPlatform)
#include "tst_platform.moc"
