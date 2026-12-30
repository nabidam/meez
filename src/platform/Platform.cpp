#include "platform/Platform.h"

#include "services/ShortcutModel.h"

#include <QElapsedTimer>
#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QLocalSocket>
#include <QProcess>
#include <QRegularExpression>
#include <QSet>
#include <QSharedPointer>
#include <QStandardPaths>
#include <QStringList>
#include <QTimer>

#include <algorithm>
#include <limits>

namespace {

QString hyprctl(const QStringList &arguments, bool *ok = nullptr)
{
    QProcess process;
    process.start(QStringLiteral("hyprctl"), arguments);
    if (!process.waitForFinished(700)) {
        process.kill();
        process.waitForFinished(100);
        if (ok)
            *ok = false;
        return {};
    }
    if (ok)
        *ok = process.exitStatus() == QProcess::NormalExit && process.exitCode() == 0;
    return QString::fromUtf8(process.readAllStandardOutput());
}

QJsonArray clients(bool *ok = nullptr)
{
    const QString output = hyprctl({QStringLiteral("clients"), QStringLiteral("-j")}, ok);
    if (ok && !*ok)
        return {};
    return QJsonDocument::fromJson(output.toUtf8()).array();
}

QJsonArray monitors(bool *ok = nullptr)
{
    const QString output = hyprctl({QStringLiteral("monitors"), QStringLiteral("-j")}, ok);
    if (ok && !*ok)
        return {};
    return QJsonDocument::fromJson(output.toUtf8()).array();
}

QStringList addresses(const QJsonArray &clients)
{
    QStringList result;
    result.reserve(clients.size());
    for (const QJsonValue &value : clients) {
        const QString address = value.toObject().value(QStringLiteral("address")).toString();
        if (!address.isEmpty())
            result.append(address);
    }
    return result;
}

QString clientClass(const QJsonObject &client)
{
    // `class` is what the app has now; `initialClass` is what it declared at map.
    // Some toolkits change the former, so both are checked.
    const QString windowClass = client.value(QStringLiteral("class")).toString();
    if (!windowClass.isEmpty())
        return windowClass;
    return client.value(QStringLiteral("initialClass")).toString();
}

// The board's own window class, as Hyprland reports it and as the snippet matches it.
constexpr auto kBoardClass = "^(meez)$";

// Hyprland's second event socket: one line per compositor event, `name>>data`.
// Only events that can change what is on a monitor or where a window sits are
// allowed through; a window title or an active-window change cannot.
QString eventSocketPath()
{
    const QString runtime = qEnvironmentVariable("XDG_RUNTIME_DIR");
    const QString signature = qEnvironmentVariable("HYPRLAND_INSTANCE_SIGNATURE");
    if (runtime.isEmpty() || signature.isEmpty())
        return {};
    return runtime + QStringLiteral("/hypr/") + signature + QStringLiteral("/.socket2.sock");
}

bool affectsExposure(const QString &event)
{
    static const QSet<QString> names{
        QStringLiteral("workspace"),
        QStringLiteral("workspacev2"),
        QStringLiteral("moveworkspace"),
        QStringLiteral("moveworkspacev2"),
        QStringLiteral("activespecial"),
        QStringLiteral("activespecialv2"),
        QStringLiteral("openwindow"),
        QStringLiteral("closewindow"),
        QStringLiteral("movewindow"),
        QStringLiteral("movewindowv2"),
        QStringLiteral("fullscreen"),
        QStringLiteral("changefloatingmode"),
        QStringLiteral("minimize"),
        QStringLiteral("pin"),
        QStringLiteral("monitoradded"),
        QStringLiteral("monitoraddedv2"),
        QStringLiteral("monitorremoved"),
        QStringLiteral("createworkspace"),
        QStringLiteral("destroyworkspace"),
        QStringLiteral("renameworkspace"),
    };
    return names.contains(event);
}

// The terminal used by the launcher's "Open in a terminal" setting. $TERMINAL
// wins, then the usual Wayland/X11 emulators. The launcher only needs a program
// and one way to hand it a command, not a terminal abstraction.
QStringList terminalSpec()
{
    const QString configured = qEnvironmentVariable("TERMINAL");
    if (!configured.isEmpty()) {
        const QStringList parts = QProcess::splitCommand(configured);
        if (!parts.isEmpty()
            && !QStandardPaths::findExecutable(parts.constFirst()).isEmpty()) {
            return parts;
        }
    }

    static const QStringList candidates{
        QStringLiteral("x-terminal-emulator"), QStringLiteral("kitty"),
        QStringLiteral("alacritty"),           QStringLiteral("foot"),
        QStringLiteral("wezterm"),             QStringLiteral("konsole"),
        QStringLiteral("gnome-terminal"),      QStringLiteral("xfce4-terminal"),
        QStringLiteral("xterm"),
    };
    for (const QString &candidate : candidates) {
        const QString path = QStandardPaths::findExecutable(candidate);
        if (!path.isEmpty())
            return {path};
    }
    return {};
}

// Each terminal spells "run this program" differently. kitty takes the program
// after its options, wezterm needs `start --`, GNOME Terminal needs `--`, and the
// rest accept `-e`.
QStringList terminalInvocation(const QStringList &terminal, const QStringList &command)
{
    if (terminal.isEmpty())
        return {};
    QStringList result = terminal;
    const QString base = QFileInfo(terminal.constFirst()).fileName();
    if (base == QLatin1String("kitty")) {
        result.append(command);
    } else if (base == QLatin1String("wezterm")) {
        result << QStringLiteral("start") << QStringLiteral("--");
        result.append(command);
    } else if (base == QLatin1String("gnome-terminal")) {
        result << QStringLiteral("--");
        result.append(command);
    } else {
        result << QStringLiteral("-e");
        result.append(command);
    }
    return result;
}

} // namespace

Platform::Platform(ShortcutModel *shortcuts, QObject *parent)
    : QObject(parent)
    , m_shortcuts(shortcuts)
{
    bool ok = false;
    hyprctl({QStringLiteral("version")}, &ok);
    m_hyprland = ok;

    // Hyprland 0.57 replaces the classic `dispatch <verb> <args>` grammar with Lua:
    // `dispatch` evaluates `return hl.dispatch(ARG)`, so "focuswindow address:0x…" is a
    // syntax error there. Probe once instead of guessing from a version string.
    if (m_hyprland) {
        bool luaOk = false;
        hyprctl({QStringLiteral("eval"), QStringLiteral("return true")}, &luaOk);
        m_lua = luaOk;
    }

    // Exposure follows the compositor, not a poll: one debounce timer for event
    // bursts and one backoff timer for the socket after a compositor restart.
    m_exposureDebounce = new QTimer(this);
    m_exposureDebounce->setSingleShot(true);
    m_exposureDebounce->setInterval(150);
    connect(m_exposureDebounce, &QTimer::timeout, this, &Platform::evaluateExposureNow);

    m_eventReconnect = new QTimer(this);
    m_eventReconnect->setSingleShot(true);
    connect(m_eventReconnect, &QTimer::timeout, this, &Platform::connectEventSocket);

    if (m_hyprland) {
        connectEventSocket();
        // The board maps after this constructor, so the first capture normally
        // sees no board client and reports not exposed; the openwindow event
        // replaces that once the window is really on a monitor.
        evaluateExposureNow();
    }
}

void Platform::setBoardExposed(bool exposed)
{
    if (m_boardExposed == exposed)
        return;
    m_boardExposed = exposed;
    emit boardExposedChanged(exposed);
}

bool Platform::evaluateExposure(const QJsonArray &clients, const QJsonArray &monitors,
                                bool hyprlandAvailable)
{
    if (!hyprlandAvailable)
        return true;

    bool boardPresent = false;
    QStringList boardWorkspaces;
    for (const QJsonValue &value : clients) {
        const QJsonObject client = value.toObject();
        if (clientClass(client).compare(QLatin1String("meez"), Qt::CaseInsensitive) != 0)
            continue;
        boardPresent = true;
        // A board that is not mapped, or is hidden, is not on screen anywhere.
        if (!client.value(QStringLiteral("mapped")).toBool())
            continue;
        if (client.value(QStringLiteral("hidden")).toBool())
            continue;
        const QString workspace =
            client.value(QStringLiteral("workspace"))
                .toObject()
                .value(QStringLiteral("name"))
                .toString();
        if (!workspace.isEmpty())
            boardWorkspaces.append(workspace);
    }

    // No board client in a successful capture means the board is not on screen
    // yet (startup, before the map event) or has gone. Services must not start
    // on a capture that cannot see the window: the first `openwindow`/
    // `movewindow` capture after it maps exposes it.
    if (!boardPresent)
        return false;
    if (boardWorkspaces.isEmpty())
        return false;
    // An empty monitor capture is an incomplete answer, not proof the user is
    // away; keep services on rather than stopping work on a bad read.
    if (monitors.isEmpty())
        return true;

    for (const QJsonValue &value : monitors) {
        const QJsonObject monitor = value.toObject();
        const QString active = monitor.value(QStringLiteral("activeWorkspace"))
                                   .toObject()
                                   .value(QStringLiteral("name"))
                                   .toString();
        const QString special = monitor.value(QStringLiteral("specialWorkspace"))
                                    .toObject()
                                    .value(QStringLiteral("name"))
                                    .toString();
        if ((!active.isEmpty() && boardWorkspaces.contains(active))
            || (!special.isEmpty() && boardWorkspaces.contains(special))) {
            return true;
        }
    }
    return false;
}

void Platform::connectEventSocket()
{
    if (!m_hyprland)
        return;

    if (!m_eventSocket) {
        m_eventSocket = new QLocalSocket(this);
        connect(m_eventSocket, &QLocalSocket::readyRead, this, &Platform::readEventSocket);
        connect(m_eventSocket, &QLocalSocket::connected, this, [this] {
            // A fresh connection is healthy again: reset the backoff and take one
            // capture, because events during the gap were lost.
            m_reconnectDelayMs = 250;
            evaluateExposureNow();
        });
        connect(m_eventSocket, &QLocalSocket::disconnected, this,
                &Platform::scheduleEventReconnect);
        connect(m_eventSocket, &QLocalSocket::errorOccurred, this,
                [this](QLocalSocket::LocalSocketError) { scheduleEventReconnect(); });
    }

    // connectToServer() while already connected would abort the stream.
    if (m_eventSocket->state() != QLocalSocket::UnconnectedState)
        return;
    const QString path = eventSocketPath();
    if (path.isEmpty())
        return;
    m_eventSocket->connectToServer(path);
}

void Platform::scheduleEventReconnect()
{
    if (!m_hyprland || m_eventReconnect->isActive())
        return;
    m_eventReconnect->start(m_reconnectDelayMs);
    m_reconnectDelayMs = std::min(m_reconnectDelayMs * 2, 5000);
}

void Platform::readEventSocket()
{
    if (!m_eventSocket)
        return;
    m_eventBuffer += m_eventSocket->readAll();
    int newline = -1;
    while ((newline = m_eventBuffer.indexOf('\n')) >= 0) {
        const QByteArray line = m_eventBuffer.left(newline);
        m_eventBuffer.remove(0, newline + 1);
        const int marker = line.indexOf(">>");
        const QString event =
            QString::fromUtf8(marker >= 0 ? line.left(marker) : line).trimmed();
        if (affectsExposure(event))
            scheduleExposureEvaluation();
    }
}

void Platform::scheduleExposureEvaluation()
{
    if (!m_hyprland)
        return;
    m_exposureDebounce->start();
}

void Platform::evaluateExposureNow()
{
    if (!m_hyprland)
        return;
    bool clientsOk = false;
    bool monitorsOk = false;
    const QJsonArray nowClients = clients(&clientsOk);
    const QJsonArray nowMonitors = monitors(&monitorsOk);
    // A transient hyprctl failure keeps the last known answer rather than
    // stopping every timer on a missed capture.
    if (!clientsOk || !monitorsOk)
        return;
    setBoardExposed(evaluateExposure(nowClients, nowMonitors, m_hyprland));
}

QString Platform::luaString(const QString &value)
{
    QString out;
    out.reserve(value.size() + 2);
    out += QLatin1Char('"');
    for (const QChar character : value) {
        switch (character.unicode()) {
        case u'\\':
            out += QLatin1String("\\\\");
            break;
        case u'"':
            out += QLatin1String("\\\"");
            break;
        case u'\n':
            out += QLatin1String("\\n");
            break;
        case u'\r':
            out += QLatin1String("\\r");
            break;
        default:
            if (character.unicode() < 0x20)
                out += QStringLiteral("\\%1").arg(static_cast<int>(character.unicode()), 3, 10,
                                                 QLatin1Char('0'));
            else
                out += character;
        }
    }
    out += QLatin1Char('"');
    return out;
}

QString Platform::focusWindowLua(const QString &address)
{
    return QStringLiteral("hl.dsp.focus({ window = %1 })")
        .arg(luaString(QStringLiteral("address:") + address));
}

QString Platform::execLua(const QString &exec)
{
    return execLua(exec, QStringLiteral("emptyn silent"));
}

QString Platform::execLua(const QString &exec, const QString &workspaceRule)
{
    if (workspaceRule.isEmpty())
        return QStringLiteral("hl.dsp.exec_cmd(%1)").arg(luaString(exec));
    return QStringLiteral("hl.dsp.exec_cmd(%1, { workspace = %2 })")
        .arg(luaString(exec), luaString(workspaceRule));
}

QString Platform::focusWorkspaceLua(const QString &workspace)
{
    return QStringLiteral("hl.dsp.focus({ workspace = %1 })").arg(luaString(workspace));
}

bool Platform::dispatch(const QString &expression) const
{
    return hyprctl({QStringLiteral("dispatch"), expression}).trimmed()
        == QLatin1String("ok");
}

QString Platform::cleanExec(const QString &exec)
{
    QString cleaned = exec;
    // %% is a literal percent, not a field code.
    cleaned.replace(QStringLiteral("%%"), QStringLiteral("\u0001"));
    static const QRegularExpression fieldCode(QStringLiteral("%[fFuUdDnNickvm]"));
    cleaned.remove(fieldCode);
    cleaned.replace(QStringLiteral("\u0001"), QStringLiteral("%"));
    return cleaned.simplified();
}

void Platform::focusWindow(const QString &address) const
{
    if (m_lua) {
        dispatch(focusWindowLua(address));
        return;
    }
    hyprctl({QStringLiteral("dispatch"), QStringLiteral("focuswindow"),
             QStringLiteral("address:") + address});
}

QString Platform::findWindow(const QString &targetClass, const QString &idBase) const
{
    if (targetClass.isEmpty() && idBase.isEmpty())
        return {};

    const QJsonArray now = clients();
    QString best;
    int bestHistory = std::numeric_limits<int>::max();
    for (const QJsonValue &value : now) {
        const QJsonObject client = value.toObject();
        const QString windowClass = clientClass(client);
        if (windowClass.isEmpty() || windowClass.compare(QLatin1String("meez"),
                                                         Qt::CaseInsensitive) == 0)
            continue;

        const bool matches =
            (!targetClass.isEmpty()
             && windowClass.compare(targetClass, Qt::CaseInsensitive) == 0)
            || (!idBase.isEmpty()
                && windowClass.compare(idBase, Qt::CaseInsensitive) == 0);
        if (!matches)
            continue;

        const QString address = client.value(QStringLiteral("address")).toString();
        if (address.isEmpty())
            continue;

        // 0 is the most recently focused client; a missing field sorts last.
        const int history =
            client.value(QStringLiteral("focusHistoryID")).toInt(bestHistory);
        if (best.isEmpty() || history < bestHistory) {
            best = address;
            bestHistory = history;
        }
    }
    return best;
}

void Platform::showBoard()
{
    if (!m_hyprland)
        return;

    // Focus the window, not the workspace: Hyprland follows the window to its own
    // monitor and workspace, which is right on a multi-monitor setup.
    const QString boardClass = QStringLiteral("class:") + QString::fromLatin1(kBoardClass);

    if (m_lua) {
        if (dispatch(QStringLiteral("hl.dsp.focus({ window = %1 })").arg(luaString(boardClass))))
            return;
        // Not mapped yet: focus the workspace it will land on.
        dispatch(focusWorkspaceLua(QStringLiteral("name:home")));
        return;
    }

    hyprctl({QStringLiteral("dispatch"), QStringLiteral("focuswindow"), boardClass});
}

QString Platform::workspaceRule(const QString &mode, const QString &name)
{
    // A typed workspace name or number always wins, whatever "Open on" says. The
    // text box is the direct path; New/Current only decide where an empty target
    // goes. `named` stays accepted for configs written before the text box was
    // the way to choose a workspace.
    const QString target = name.trimmed();
    if (!target.isEmpty()) {
        bool numeric = false;
        target.toInt(&numeric);
        const QString qualified =
            numeric || target.startsWith(QLatin1String("name:"))
            || target.startsWith(QLatin1String("special:"))
                ? target
                : QStringLiteral("name:") + target;
        return qualified + QStringLiteral(" silent");
    }

    if (mode == QLatin1String("current"))
        return {};

    // "new", "named" with no name, or an unknown mode: a fresh empty workspace,
    // silent, which is the shortcut launch default (ADR-010).
    return QStringLiteral("emptyn silent");
}

QString Platform::shellQuote(const QString &value)
{
    QString quoted;
    quoted.reserve(value.size() + 2);
    quoted += QLatin1Char('\'');
    for (const QChar character : value) {
        if (character == QLatin1Char('\''))
            quoted += QLatin1String("'\\''");
        else
            quoted += character;
    }
    quoted += QLatin1Char('\'');
    return quoted;
}

void Platform::openApp(const QString &desktopId)
{
    launchTarget(desktopId, {}, QStringLiteral("new"), {}, false, {}, desktopId);
}

void Platform::launchTarget(const QString &desktopId, const QString &command,
                            const QString &workspaceMode, const QString &workspaceName,
                            bool terminal, const QString &workingDirectory,
                            const QString &requestId)
{
    const QString card = requestId.isEmpty() ? desktopId : requestId;

    QString raw = command;
    if (raw.isEmpty()) {
        const QString rawExec = m_shortcuts ? m_shortcuts->execForId(desktopId) : QString();
        if (rawExec.isEmpty()) {
            emit launchFailed(card, desktopId.isEmpty()
                                        ? tr("Choose an app or enter a command.")
                                        : tr("No Exec line for this shortcut."));
            return;
        }
        raw = cleanExec(rawExec);
        if (raw.isEmpty()) {
            emit launchFailed(card, tr("The shortcut has no runnable command."));
            return;
        }
    }

    if (raw.contains(QLatin1Char('\n')) || raw.contains(QLatin1Char('\r'))
        || raw.contains(QChar(0))) {
        emit launchFailed(card, tr("The command must be a single line."));
        return;
    }
    if (raw.toUtf8().size() > 1024) {
        emit launchFailed(card, tr("The command must be at most 1024 bytes."));
        return;
    }
    if (QProcess::splitCommand(raw).isEmpty()) {
        emit launchFailed(card, tr("Enter a command to run."));
        return;
    }

    QString directory = workingDirectory.trimmed();
    if (directory == QLatin1String("~"))
        directory = QDir::homePath();
    else if (directory.startsWith(QLatin1String("~/")))
        directory = QDir::homePath() + directory.mid(1);
    if (directory.contains(QLatin1Char('\n')) || directory.contains(QLatin1Char('\r'))
        || directory.contains(QChar(0))) {
        emit launchFailed(card, tr("The working directory must be a single line."));
        return;
    }
    if (!directory.isEmpty() && !QDir::isAbsolutePath(directory)) {
        emit launchFailed(card, tr("The working directory must be an absolute path."));
        return;
    }

    QStringList terminalProgram;
    if (terminal) {
        terminalProgram = terminalSpec();
        if (terminalProgram.isEmpty()) {
            emit launchFailed(card, tr("No terminal emulator was found."));
            return;
        }
    }

    const QString directoryPrefix =
        directory.isEmpty()
            ? QString()
            : QStringLiteral("cd -- %1 && ").arg(shellQuote(directory));
    QString line;
    if (!terminalProgram.isEmpty()) {
        const QStringList invocation =
            terminalInvocation(terminalProgram, {QStringLiteral("sh"), QStringLiteral("-c"), raw});
        QStringList quoted;
        quoted.reserve(invocation.size());
        for (const QString &part : invocation)
            quoted.append(shellQuote(part));
        line = directoryPrefix + quoted.join(QLatin1Char(' '));
    } else {
        line = directoryPrefix + raw;
    }

    if (!m_hyprland) {
        // Degraded: no workspace placement, but the command still runs, with its
        // working directory. sh is the same shell Hyprland's exec rule uses.
        if (!QProcess::startDetached(QStringLiteral("/bin/sh"),
                                     {QStringLiteral("-c"), line}, directory)) {
            emit launchFailed(card, tr("Could not start the command."));
            return;
        }
        emit launched(card);
        return;
    }

    const bool expectWindow = !desktopId.isEmpty();
    QString idBase = desktopId;
    if (idBase.endsWith(QLatin1String(".desktop")))
        idBase.chop(8);
    const QString targetClass =
        m_shortcuts ? m_shortcuts->windowClassForId(desktopId) : QString();

    // Focus-first. A live check showed that the "launch first" flow opens a second
    // window for apps that do not reuse their instance (Dolphin, Firefox). If a
    // window for this app already exists, bring it forward and do not launch at
    // all. ADR-010 is updated with this result. A command-only launcher has no
    // class to look for and always runs, and a command that overrides the app's
    // Exec must run even when the app is already open.
    const bool focusExisting = command.isEmpty();
    if (focusExisting && expectWindow) {
        const QString existing = findWindow(targetClass, idBase);
        if (!existing.isEmpty()) {
            focusWindow(existing);
            emit launched(card);
            return;
        }
    }

    // Snapshot before launch: an app that raises an existing window creates no new
    // client, so the adapter must not focus an empty workspace (ADR-010).
    const QStringList before = addresses(clients());

    const QString rule = workspaceRule(workspaceMode, workspaceName);
    bool ok = false;
    if (m_lua) {
        hyprctl({QStringLiteral("dispatch"), execLua(line, rule)}, &ok);
    } else {
        const QString rulePrefix =
            rule.isEmpty() ? QString() : QStringLiteral("[workspace %1] ").arg(rule);
        hyprctl({QStringLiteral("dispatch"), QStringLiteral("exec"), rulePrefix + line},
                &ok);
    }
    if (!ok) {
        emit launchFailed(card, tr("Hyprland rejected the launch."));
        return;
    }
    emit launched(card);

    auto elapsed = QSharedPointer<QElapsedTimer>::create();
    elapsed->start();

    auto *timer = new QTimer(this);
    timer->setInterval(250);
    connect(timer, &QTimer::timeout, this,
            [this, timer, elapsed, before, card, idBase, targetClass, expectWindow,
             focusExisting] {
                const QJsonArray now = clients();

                // 1. A new client mapped: focus it, which moves to its workspace.
                const QSet<QString> oldWindows(before.begin(), before.end());
                for (const QJsonValue &value : now) {
                    const QString address =
                        value.toObject().value(QStringLiteral("address")).toString();
                    if (!address.isEmpty() && !oldWindows.contains(address)) {
                        focusWindow(address);
                        timer->stop();
                        timer->deleteLater();
                        return;
                    }
                }

                // 2. No new window, but the app may have raised its own. Look for a
                //    client that declares the shortcut's class (ADR-010 step 4).
                const bool giveUp = elapsed->elapsed() > 5000;
                const bool reuseWindow = elapsed->elapsed() > 1200;
                if (focusExisting && reuseWindow && !targetClass.isEmpty()) {
                    for (const QJsonValue &value : now) {
                        const QJsonObject client = value.toObject();
                        const QString windowClass = clientClass(client);
                        const QString address =
                            client.value(QStringLiteral("address")).toString();
                        if (address.isEmpty())
                            continue;
                        if (windowClass.compare(targetClass, Qt::CaseInsensitive) == 0
                            || windowClass.compare(idBase, Qt::CaseInsensitive) == 0) {
                            focusWindow(address);
                            timer->stop();
                            timer->deleteLater();
                            return;
                        }
                    }
                }

                if (giveUp) {
                    timer->stop();
                    timer->deleteLater();
                    // Staying on the board is the correct failure: never pre-switch.
                    // A command-only launcher may legitimately open no window.
                    if (expectWindow) {
                        emit launchFailed(
                            card,
                            tr("No window appeared; check that the app can start."));
                    }
                }
            });
    timer->start();
}
