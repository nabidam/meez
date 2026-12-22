#include "services/UsageLog.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMap>
#include <QStandardPaths>
#include <QStringConverter>
#include <QTextStream>

namespace {

constexpr QLatin1String kFocus("focus");
constexpr QLatin1String kUnfocus("unfocus");
constexpr QLatin1String kLaunch("launch");
constexpr QLatin1String kDetail("detail");
constexpr QLatin1String kAt("at");

} // namespace

UsageLog::UsageLog(QObject *parent)
    : QObject(parent)
{
}

QString UsageLog::path()
{
    const QString base =
        QStandardPaths::writableLocation(QStandardPaths::GenericStateLocation);
    return base + QStringLiteral("/meez/usage.jsonl");
}

void UsageLog::setActive(bool active)
{
    if (m_active == active)
        return;
    m_active = active;
    append(active ? kFocus : kUnfocus, {});
}

void UsageLog::recordLaunch(const QString &desktopId)
{
    append(kLaunch, desktopId);
}

void UsageLog::record(const QString &event, const QString &detail)
{
    append(event, detail);
}

void UsageLog::append(const QString &event, const QString &detail)
{
    const QString filePath = path();
    if (!QDir().mkpath(QFileInfo(filePath).absolutePath()))
        return;

    QJsonObject line{
        {QStringLiteral("at"), QDateTime::currentDateTimeUtc().toString(Qt::ISODate)},
        {QStringLiteral("event"), event},
    };
    if (!detail.isEmpty())
        line.insert(QStringLiteral("detail"), detail);

    QFile file(filePath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text))
        return;
    file.write(QJsonDocument(line).toJson(QJsonDocument::Compact));
    file.write("\n");
}

QString UsageLog::report(int days)
{
    QFile file(path());
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return QStringLiteral("no usage recorded yet (%1)\n").arg(path());

    const QDate today = QDate::currentDate();
    const QDate first = today.addDays(-(days - 1));

    struct Day
    {
        qint64 focusedSeconds = 0;
        int launches = 0;
    };
    QMap<QDate, Day> perDay;
    QDateTime focusStart;

    QTextStream stream(&file);
    stream.setEncoding(QStringConverter::Utf8);
    while (!stream.atEnd()) {
        const QJsonObject line = QJsonDocument::fromJson(stream.readLine().toUtf8()).object();
        const QDateTime at = QDateTime::fromString(line.value(kAt).toString(), Qt::ISODate);
        if (!at.isValid())
            continue;
        const QDate day = at.toLocalTime().date();
        if (day < first || day > today)
            continue;

        const QString event = line.value(QStringLiteral("event")).toString();
        if (event == kFocus) {
            focusStart = at;
        } else if (event == kUnfocus) {
            if (focusStart.isValid() && focusStart <= at) {
                const QDate startDay = focusStart.toLocalTime().date();
                perDay[startDay].focusedSeconds += focusStart.secsTo(at);
                focusStart = {};
            }
        } else if (event == kLaunch) {
            ++perDay[day].launches;
        }
    }

    QString out = QStringLiteral("day         focused  launches\n");
    qint64 totalSeconds = 0;
    int totalLaunches = 0;
    int activeDays = 0;
    for (QDate day = first; day <= today; day = day.addDays(1)) {
        const Day summary = perDay.value(day);
        if (summary.focusedSeconds == 0 && summary.launches == 0)
            continue;
        ++activeDays;
        totalSeconds += summary.focusedSeconds;
        totalLaunches += summary.launches;
        out += QStringLiteral("%1  %2  %3\n")
                   .arg(day.toString(Qt::ISODate),
                        QStringLiteral("%1m").arg(summary.focusedSeconds / 60, 7),
                        QString::number(summary.launches));
    }
    out += QStringLiteral("\n%1 days with use, %2 focused, %3 launches, window %4-%5\n")
               .arg(activeDays)
               .arg(QStringLiteral("%1h %2m").arg(totalSeconds / 3600).arg((totalSeconds % 3600) / 60))
               .arg(totalLaunches)
               .arg(first.toString(Qt::ISODate), today.toString(Qt::ISODate));
    return out;
}
