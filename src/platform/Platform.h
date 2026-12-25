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

    // Bring the board forward: focus its window, never pre-switch a workspace.
    Q_INVOKABLE void showBoard();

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
