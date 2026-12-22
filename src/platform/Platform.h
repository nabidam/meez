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

    // Exposed for tests: strips .desktop field codes without executing anything.
    static QString cleanExec(const QString &exec);

signals:
    void launched(const QString &desktopId);
    void launchFailed(const QString &desktopId, const QString &reason);

private:
    void focusWindow(const QString &address) const;

    ShortcutModel *m_shortcuts = nullptr;
    bool m_hyprland = false;
};
