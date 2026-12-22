#pragma once

#include <QString>
#include <QStringList>

namespace HyprlandSnippet {

// First monitor reported by hyprctl, or "DP-1" when there is no live session.
QString detectMonitor();

// The block the user pastes. Never written into a config by the application.
// `mode` is Config::windowMode(): "maximized" keeps the bar, "fullscreen" covers it.
QString text(const QString &monitor, const QString &mode);

// Binds from the live compositor that collide with the snippet's example binds.
// Empty when no session is running or hyprctl cannot answer.
QStringList bindConflicts();

} // namespace HyprlandSnippet
