#include "services/ClockService.h"

#include <QCalendar>
#include <QLocale>
#include <QTime>
#include <QTimer>

namespace {

// English default UI; the locale becomes a setting in M3. Month and day names are
// Gregorian English, and Jalali dates keep the same names, as before.
QLocale uiLocale()
{
    return QLocale(QLocale::English, QLocale::UnitedStates);
}

} // namespace

ClockService::ClockService(QObject *parent)
    : QObject(parent)
    , m_now(QDateTime::currentDateTime())
{
    m_timer = new QTimer(this);
    m_timer->setInterval(1000);
    m_timer->setTimerType(Qt::CoarseTimer);
    connect(m_timer, &QTimer::timeout, this, &ClockService::update);
    m_timer->start();
}

QString ClockService::formatTime(const QDateTime &now, const QString &format, bool withSeconds)
{
    const bool twelveHour = format == QLatin1String("12h");
    QString pattern;
    if (twelveHour)
        pattern = withSeconds ? QStringLiteral("hh:mm:ss AP") : QStringLiteral("hh:mm AP");
    else
        pattern = withSeconds ? QStringLiteral("HH:mm:ss") : QStringLiteral("HH:mm");
    return uiLocale().toString(now.time(), pattern);
}

QString ClockService::formatDate(const QDate &date, const QString &calendar)
{
    if (calendar == QLatin1String("jalali")) {
        static const QCalendar jalali(QCalendar::System::Jalali);
        return date.toString(QStringLiteral("d MMMM yyyy"), jalali);
    }
    return uiLocale().toString(date, QStringLiteral("dddd, d MMMM yyyy"));
}

QString ClockService::timeText(const QString &format, bool withSeconds) const
{
    return formatTime(m_now, format, withSeconds);
}

QString ClockService::dateText(const QString &calendar) const
{
    return formatDate(m_now.date(), calendar);
}

void ClockService::refresh()
{
    update();
}

void ClockService::setActive(bool active)
{
    if (active) {
        update();
        m_timer->start();
    } else {
        m_timer->stop();
    }
}

void ClockService::update()
{
    m_now = QDateTime::currentDateTime();
    ++m_revision;
    emit tick();
}
