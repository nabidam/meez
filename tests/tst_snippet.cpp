#include "app/HyprlandSnippet.h"

#include <QtTest>

// The printed rule is the only integration the app has with the compositor, and the
// live session corrected it once already. Pin the parts that were verified.
class TstSnippet : public QObject
{
    Q_OBJECT

private slots:
    void maximizedModeUsesWindowState();
    void fullscreenModeUsesFullscreen();
    void neverReintroducesNoInitialFocus();
    void fillsTheMonitorAndWorkspace();
};

void TstSnippet::maximizedModeUsesWindowState()
{
    const QString snippet = HyprlandSnippet::text(QStringLiteral("DP-1"),
                                                  QStringLiteral("maximized"));
    QVERIFY(snippet.contains(QStringLiteral("fullscreen_state = \"1 1\"")));
    QVERIFY(!snippet.contains(QStringLiteral("fullscreen = true")));
}

void TstSnippet::fullscreenModeUsesFullscreen()
{
    const QString snippet = HyprlandSnippet::text(QStringLiteral("DP-1"),
                                                  QStringLiteral("fullscreen"));
    QVERIFY(snippet.contains(QStringLiteral("fullscreen = true")));
    QVERIFY(!snippet.contains(QStringLiteral("fullscreen_state")));
}

void TstSnippet::neverReintroducesNoInitialFocus()
{
    // On 0.57.2 `no_initial_focus` clears the rule's window state at map.
    for (const QString &mode : {QStringLiteral("maximized"), QStringLiteral("fullscreen")}) {
        const QString snippet = HyprlandSnippet::text(QStringLiteral("DP-1"), mode);
        QVERIFY(!snippet.contains(QStringLiteral("no_initial_focus = true")));
    }
}

void TstSnippet::fillsTheMonitorAndWorkspace()
{
    const QString snippet = HyprlandSnippet::text(QStringLiteral("HDMI-A-1"),
                                                  QStringLiteral("maximized"));
    QVERIFY(snippet.contains(QStringLiteral("monitor = \"HDMI-A-1\"")));
    QVERIFY(snippet.contains(QStringLiteral("workspace = \"name:home silent\"")));
    QVERIFY(snippet.contains(QStringLiteral("title = \"^Meez$\"")));
    QVERIFY(snippet.contains(QStringLiteral("class = \"^(meez)$\"")));
}

QTEST_MAIN(TstSnippet)
#include "tst_snippet.moc"
