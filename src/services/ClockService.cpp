#include "services/ClockService.h"

#include <QCalendar>
#include <QLocale>
#include <QTimer>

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

QString ClockService::time() const
{
    // English default UI; locale becomes a setting in M3.
    static const QLocale locale(QLocale::English, QLocale::UnitedStates);
    return locale.toString(m_now.time(), QStringLiteral("HH:mm:ss"));
}

QString ClockService::date() const
{
    static const QLocale locale(QLocale::English, QLocale::UnitedStates);
    return locale.toString(m_now.date(), QStringLiteral("dddd, d MMMM yyyy"));
}

QString ClockService::jalaliDate() const
{
    static const QCalendar calendar(QCalendar::System::Jalali);
    return m_now.date().toString(QStringLiteral("d MMMM yyyy"), calendar);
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
    emit tick();
}
