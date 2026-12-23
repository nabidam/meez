#include "services/ClockService.h"

#include <QCalendar>
#include <QLocale>
#include <QTime>
#include <QTimer>

namespace {

// Fixed locales: the app's own `locale` setting is the only switch, so an English
// UI stays English on a Persian system (DESIGN, Direction).
QLocale uiLocale(const QString &language)
{
    return language == QLatin1String("fa") ? QLocale(QLocale::Persian, QLocale::Iran)
                                           : QLocale(QLocale::English, QLocale::UnitedStates);
}

QString normalized(const QString &code)
{
    return code == QLatin1String("fa") ? QStringLiteral("fa") : QStringLiteral("en");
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

QString ClockService::formatTime(const QDateTime &now, const QString &format, bool withSeconds,
                                 const QString &language)
{
    const bool twelveHour = format == QLatin1String("12h");
    QString pattern;
    if (twelveHour)
        pattern = withSeconds ? QStringLiteral("hh:mm:ss AP") : QStringLiteral("hh:mm AP");
    else
        pattern = withSeconds ? QStringLiteral("HH:mm:ss") : QStringLiteral("HH:mm");
    return uiLocale(language).toString(now.time(), pattern);
}

QString ClockService::formatDate(const QDate &date, const QString &calendar,
                                 const QString &language)
{
    if (calendar == QLatin1String("jalali")) {
        static const QCalendar jalali(QCalendar::System::Jalali);
        // Same shape as the Gregorian line: the weekday is the point of R4.
        return uiLocale(language).toString(date, QStringLiteral("dddd, d MMMM yyyy"), jalali);
    }
    return uiLocale(language).toString(date, QStringLiteral("dddd, d MMMM yyyy"));
}

void ClockService::setLanguage(const QString &code)
{
    m_language = normalized(code);
}

QString ClockService::timeText(const QString &format, bool withSeconds) const
{
    return formatTime(m_now, format, withSeconds, m_language);
}

QString ClockService::dateText(const QString &calendar) const
{
    return formatDate(m_now.date(), calendar, m_language);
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
