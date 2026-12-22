#include "platform/Platform.h"

#include "services/ShortcutModel.h"

#include <QElapsedTimer>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QRegularExpression>
#include <QSet>
#include <QSharedPointer>
#include <QTimer>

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
    return client.value(QStringLiteral("class")).toString();
}

} // namespace

Platform::Platform(ShortcutModel *shortcuts, QObject *parent)
    : QObject(parent)
    , m_shortcuts(shortcuts)
{
    bool ok = false;
    hyprctl({QStringLiteral("version")}, &ok);
    m_hyprland = ok;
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
    hyprctl({QStringLiteral("dispatch"), QStringLiteral("focuswindow"),
             QStringLiteral("address:") + address});
}

void Platform::openApp(const QString &desktopId)
{
    const QString rawExec = m_shortcuts ? m_shortcuts->execForId(desktopId) : QString();
    if (rawExec.isEmpty()) {
        emit launchFailed(desktopId, tr("No Exec line for this shortcut."));
        return;
    }

    const QString exec = cleanExec(rawExec);
    if (exec.isEmpty()) {
        emit launchFailed(desktopId, tr("The shortcut has no runnable command."));
        return;
    }

    if (!m_hyprland) {
        // Degraded: no workspace placement. Still better than a dead tile.
        const QStringList parts = QProcess::splitCommand(exec);
        if (parts.isEmpty() || !QProcess::startDetached(parts.constFirst(), parts.mid(1))) {
            emit launchFailed(desktopId, tr("Could not start the application."));
            return;
        }
        emit launched(desktopId);
        return;
    }

    // Snapshot before launch: an app that raises an existing window creates no new
    // client, so the adapter must not focus an empty workspace (ADR-010).
    const QStringList before = addresses(clients());

    bool ok = false;
    hyprctl({QStringLiteral("dispatch"), QStringLiteral("exec"),
             QStringLiteral("[workspace emptyn silent] ") + exec},
            &ok);
    if (!ok) {
        emit launchFailed(desktopId, tr("Hyprland rejected the launch."));
        return;
    }
    emit launched(desktopId);

    QString idBase = desktopId;
    if (idBase.endsWith(QLatin1String(".desktop")))
        idBase.chop(8);
    const QString targetClass =
        m_shortcuts ? m_shortcuts->windowClassForId(desktopId) : QString();

    auto elapsed = QSharedPointer<QElapsedTimer>::create();
    elapsed->start();

    auto *timer = new QTimer(this);
    timer->setInterval(250);
    connect(timer, &QTimer::timeout, this,
            [this, timer, elapsed, before, desktopId, idBase, targetClass] {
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
                if (reuseWindow && !targetClass.isEmpty()) {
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
                    emit launchFailed(
                        desktopId,
                        tr("No window appeared; check that the app can start."));
                }
            });
    timer->start();
}
