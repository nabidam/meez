#include "app/HyprlandSnippet.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>

namespace HyprlandSnippet {

QString detectMonitor()
{
    QProcess process;
    process.start(QStringLiteral("hyprctl"), {QStringLiteral("monitors"), QStringLiteral("-j")});
    if (!process.waitForFinished(700))
        return QStringLiteral("DP-1");

    const QJsonArray monitors = QJsonDocument::fromJson(process.readAllStandardOutput()).array();
    if (monitors.isEmpty())
        return QStringLiteral("DP-1");
    const QString name = monitors.first().toObject().value(QStringLiteral("name")).toString();
    return name.isEmpty() ? QStringLiteral("DP-1") : name;
}

QString text(const QString &monitor, const QString &mode)
{
    // ADR-012: maximized keeps the bar visible, fullscreen covers it.
    const QString windowState =
        mode == QLatin1String("fullscreen")
            ? QStringLiteral("    fullscreen = true,\n")
            : QStringLiteral("    -- Maximized, not fullscreen: fullscreen covers the DMS bar.\n"
                             "    fullscreen_state = \"1 1\",\n");

    return QStringLiteral(R"LUA(
-- Meez: a normal window on a persistent named workspace, one monitor.
-- Paste after your existing startup rules. Do not put this inside the DMS markers.
-- Window mode comes from %2, key "window": {"mode": "maximized"|"fullscreen"}.
hl.window_rule({
    name = "meez-home",
    match = { class = "^(meez)$", title = "^Meez$" },
    workspace = "name:home silent",
    monitor = "%1",
%3    -- No no_initial_focus: "silent" already keeps focus, and setting it stops the
    -- rule applying the window state at map (Window.cpp:1539). Measured 2026-12-22.
    suppress_event = "activate activatefocus",
    -- `no_border` is a workspace_rule field only; decorate=false drops border,
    -- rounding and shadow on the window itself.
    no_blur = true, no_dim = true, no_shadow = true, decorate = false,
})

hl.workspace_rule({
    workspace = "name:home", persistent = true,
    gaps_in = 0, gaps_out = 0, no_border = true, no_rounding = true,
    no_shadow = true, decorate = false,
})

-- Change these if they are taken. Do not use SUPER+1 or SUPER+D.
hl.bind("SUPER + B", hl.dsp.focus({ workspace = "name:home" }))
hl.bind("SUPER + SHIFT + B", hl.dsp.exec_cmd("meez show"))
)LUA")
        .arg(monitor, QStringLiteral("~/.config/meez/config.json"), windowState);
}

QStringList bindConflicts()
{
    QProcess process;
    process.start(QStringLiteral("hyprctl"),
                  {QStringLiteral("binds"), QStringLiteral("-j")});
    if (!process.waitForFinished(700))
        return {};

    QJsonParseError error{};
    const QJsonDocument document =
        QJsonDocument::fromJson(process.readAllStandardOutput(), &error);
    if (error.error != QJsonParseError::NoError || !document.isArray())
        return {};

    // Hyprland's modmask: SHIFT = 1, SUPER = 64.
    constexpr int kSuper = 64;
    constexpr int kShift = 1;

    QStringList conflicts;
    for (const QJsonValue &value : document.array()) {
        const QJsonObject bind = value.toObject();
        if (!bind.value(QStringLiteral("submap")).toString().isEmpty())
            continue;

        const int mask = bind.value(QStringLiteral("modmask")).toInt();
        const QString key = bind.value(QStringLiteral("key")).toString();
        if (key.compare(QLatin1String("b"), Qt::CaseInsensitive) != 0)
            continue;
        if ((mask & kSuper) == 0)
            continue;

        const QString label = (mask & kShift) ? QStringLiteral("SUPER + SHIFT + B")
                                              : QStringLiteral("SUPER + B");
        if (!conflicts.contains(label))
            conflicts.append(label);
    }
    return conflicts;
}

} // namespace HyprlandSnippet
