#pragma once

#include <QObject>
#include <QString>

class ShortcutModel;

// The only place that talks to the compositor. M1 implements launch + map-then-focus;
// doctor/setup are separate. See ADR-010 and docs/06-architecture.md section 5.3.
class Platform : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool hyprlandAvailable READ hyprlandAvailable CONSTANT)

public:
    explicit Platform(ShortcutModel *shortcuts, QObject *parent = nullptr);

    bool hyprlandAvailable() const { return m_hyprland; }

    Q_INVOKABLE void openApp(const QString &desktopId);

    // Bring the board forward: focus its window, never pre-switch a workspace.
    Q_INVOKABLE void showBoard();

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

private:
    void focusWindow(const QString &address) const;
    // Address of an existing window for this app, preferring the most recently
    // focused one. Empty when the app is not running.
    QString findWindow(const QString &targetClass, const QString &idBase) const;
    bool dispatch(const QString &expression) const;

    ShortcutModel *m_shortcuts = nullptr;
    bool m_hyprland = false;
    bool m_lua = false;
};
