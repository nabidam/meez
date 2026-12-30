#pragma once

#include <QByteArray>
#include <QJsonArray>
#include <QObject>
#include <QString>

class QLocalSocket;
class QTimer;
class ShortcutModel;

// The only place that talks to the compositor. M1 implements launch + map-then-focus;
// doctor/setup are separate. See ADR-010 and docs/06-architecture.md section 5.3.
class Platform : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool hyprlandAvailable READ hyprlandAvailable CONSTANT)
    // True only while the board is really on screen. Hyprland has no minimize
    // action, so the user puts the board away by switching workspace: the window
    // stays mapped and visible, and only the workspace check can tell. Services
    // bind to this, not to focus. Writable so tests can drive it; production
    // writes it only from the compositor event socket.
    Q_PROPERTY(bool boardExposed READ boardExposed WRITE setBoardExposed NOTIFY boardExposedChanged)

public:
    explicit Platform(ShortcutModel *shortcuts, QObject *parent = nullptr);

    bool hyprlandAvailable() const { return m_hyprland; }
    bool boardExposed() const { return m_boardExposed; }
    void setBoardExposed(bool exposed);

    Q_INVOKABLE void openApp(const QString &desktopId);

    // One launcher tile: an app, a command that overrides it, or both. A command
    // is a shell line, matching how Hyprland's own exec rule runs; an app's Exec
    // line is cleaned of field codes first. `workspaceMode` is "new", "current"
    // or "named"; a non-empty `workspaceName` wins over it. `requestId` routes
    // launchFailed/launched back to the card; empty means the desktop id.
    Q_INVOKABLE void launchTarget(const QString &desktopId, const QString &command,
                                  const QString &workspaceMode, const QString &workspaceName,
                                  bool terminal, const QString &workingDirectory,
                                  const QString &requestId);

    // Bring the board forward: focus its window, never pre-switch a workspace.
    Q_INVOKABLE void showBoard();

    // Exposed for tests: the workspace rule a launcher asks Hyprland for. A
    // non-empty name/number always wins; empty plus "current" means no rule;
    // empty plus "new" (or anything else) returns "emptyn silent", the shortcut
    // launch default.
    static QString workspaceRule(const QString &mode, const QString &name);
    // Exposed for tests: one POSIX shell word. The launcher wraps a working
    // directory and a terminal around a command, and neither may split a path.
    static QString shellQuote(const QString &value);

    // Pure exposure rule, pinned by tst_platform against the scrubbed hyprctl
    // fixtures: the board client is mapped and not hidden, and its workspace is
    // the active workspace of some monitor or a non-empty special workspace shown
    // there. No board client in a successful Hyprland capture means not exposed,
    // so a launch while `home` is hidden runs nothing before the map event. No
    // Hyprland (tests, offscreen) means exposed; an empty monitor capture keeps
    // the last answer.
    static bool evaluateExposure(const QJsonArray &clients, const QJsonArray &monitors,
                                 bool hyprlandAvailable);

    // Exposed for tests: strips .desktop field codes without executing anything.
    static QString cleanExec(const QString &exec);

    // Exposed for tests: Hyprland 0.57 parses `dispatch` as Lua, so every dispatch
    // is built as a Lua expression and quoted rather than passed as legacy text.
    static QString luaString(const QString &value);
    static QString focusWindowLua(const QString &address);
    static QString execLua(const QString &exec);
    static QString execLua(const QString &exec, const QString &workspaceRule);
    static QString focusWorkspaceLua(const QString &workspace);

signals:
    void launched(const QString &desktopId);
    void launchFailed(const QString &desktopId, const QString &reason);
    void boardExposedChanged(bool exposed);

private:
    void focusWindow(const QString &address) const;
    // Address of an existing window for this app, preferring the most recently
    // focused one. Empty when the app is not running.
    QString findWindow(const QString &targetClass, const QString &idBase) const;
    bool dispatch(const QString &expression) const;

    // Compositor events replace polling: every workspace/window/monitor change is
    // coalesced by the debounce, then one clients + monitors capture re-evaluates.
    void connectEventSocket();
    void scheduleEventReconnect();
    void readEventSocket();
    void scheduleExposureEvaluation();
    void evaluateExposureNow();

    ShortcutModel *m_shortcuts = nullptr;
    bool m_hyprland = false;
    bool m_lua = false;
    bool m_boardExposed = true;
    QLocalSocket *m_eventSocket = nullptr;
    QTimer *m_exposureDebounce = nullptr;
    QTimer *m_eventReconnect = nullptr;
    QByteArray m_eventBuffer;
    int m_reconnectDelayMs = 250;
};
