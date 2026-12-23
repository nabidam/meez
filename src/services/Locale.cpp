#include "services/Locale.h"

#include <QCalendar>
#include <QDate>
#include <QDateTime>
#include <QLocale>

namespace {

// Fixed locales: the app's own `locale` setting is the only switch, so an English
// UI stays English on a Persian system (DESIGN, Direction).
QLocale englishLocale()
{
    return QLocale(QLocale::English, QLocale::UnitedStates);
}

QLocale persianLocale()
{
    return QLocale(QLocale::Persian, QLocale::Iran);
}

QString normalized(const QString &code)
{
    return code == QLatin1String("fa") ? QStringLiteral("fa") : QStringLiteral("en");
}

QDate parseDate(const QString &isoDate)
{
    return QDate::fromString(isoDate, Qt::ISODate);
}

// "2026-12-22" has no time to show, even though QDateTime::fromString accepts it
// as midnight; only a date followed by a time part ("T09:30" or " 09:30") does.
bool hasTimeComponent(const QString &isoDateTime)
{
    constexpr int isoDateLength = 10; // yyyy-MM-dd
    if (isoDateTime.length() <= isoDateLength)
        return false;
    const QChar separator = isoDateTime.at(isoDateLength);
    return separator == QLatin1Char('T') || separator == QLatin1Char(' ');
}

} // namespace

Locale::Locale(const QString &code, QObject *parent)
    : QObject(parent)
    , m_code(normalized(code))
{
}

QString Locale::languageName() const
{
    return rtl() ? persianLocale().nativeLanguageName() : QStringLiteral("English");
}

void Locale::setCode(const QString &code)
{
    const QString next = normalized(code);
    if (next == m_code)
        return;
    m_code = next;
    emit changed();
}

QString Locale::digits(const QString &text) const
{
    if (!rtl())
        return text;

    // Render-time conversion only: ASCII digits become Persian digits, every other
    // character (including Latin letters and punctuation) is left alone.
    QString converted;
    converted.reserve(text.size());
    for (const QChar character : text) {
        const ushort value = character.unicode();
        if (value >= '0' && value <= '9')
            converted.append(QChar(0x06F0 + (value - '0')));
        else
            converted.append(character);
    }
    return converted;
}

QString Locale::number(int value) const
{
    return rtl() ? persianLocale().toString(value) : QString::number(value);
}

bool Locale::isJalali(const QString &calendar)
{
    return calendar == QLatin1String("jalali");
}

QString Locale::dateLabel(const QString &isoDate, const QString &calendar) const
{
    const QDate date = parseDate(isoDate);
    if (!date.isValid())
        return {};

    const QLocale locale = rtl() ? persianLocale() : englishLocale();
    if (isJalali(calendar)) {
        static const QCalendar jalali(QCalendar::System::Jalali);
        return locale.toString(date, QStringLiteral("dddd, d MMMM yyyy"), jalali);
    }
    return locale.toString(date, QStringLiteral("dddd, d MMMM yyyy"));
}

QString Locale::weekdayLabel(const QString &isoDate, const QString &calendar) const
{
    const QDate date = parseDate(isoDate);
    if (!date.isValid())
        return {};

    const QLocale locale = rtl() ? persianLocale() : englishLocale();
    if (isJalali(calendar)) {
        static const QCalendar jalali(QCalendar::System::Jalali);
        return locale.toString(date, QStringLiteral("dddd"), jalali);
    }
    return locale.toString(date, QStringLiteral("dddd"));
}

QString Locale::monthLabel(const QString &anchorIso, const QString &calendar) const
{
    const QDate date = parseDate(anchorIso);
    if (!date.isValid())
        return {};

    const QLocale locale = rtl() ? persianLocale() : englishLocale();
    if (isJalali(calendar)) {
        static const QCalendar jalali(QCalendar::System::Jalali);
        return locale.toString(date, QStringLiteral("MMMM yyyy"), jalali);
    }
    return locale.toString(date, QStringLiteral("MMMM yyyy"));
}

QString Locale::dayLabel(const QString &isoDate, const QString &calendar) const
{
    const QDate date = parseDate(isoDate);
    if (!date.isValid())
        return {};

    const QLocale locale = rtl() ? persianLocale() : englishLocale();
    if (isJalali(calendar)) {
        static const QCalendar jalali(QCalendar::System::Jalali);
        return locale.toString(date, QStringLiteral("dddd, d MMMM"), jalali);
    }
    return locale.toString(date, QStringLiteral("dddd, d MMMM"));
}

QString Locale::timeLabel(const QString &isoDateTime, bool seconds) const
{
    // A date-only value parses as a valid midnight; printing "00:00" for it would
    // invent a time the event does not have (R9: all-day rows carry no clock).
    if (!hasTimeComponent(isoDateTime))
        return {};

    QDateTime dateTime = QDateTime::fromString(isoDateTime, Qt::ISODate);
    if (!dateTime.isValid())
        return {};
    if (dateTime.timeSpec() != Qt::LocalTime)
        dateTime = dateTime.toLocalTime();

    const QString pattern = seconds ? QStringLiteral("HH:mm:ss") : QStringLiteral("HH:mm");
    const QLocale locale = rtl() ? persianLocale() : englishLocale();
    return locale.toString(dateTime.time(), pattern);
}

int Locale::firstDayOfWeek() const
{
    // QCalendar/Qt day numbers: Monday=1 … Sunday=7. Persian weeks start Saturday.
    return rtl() ? 6 : englishLocale().firstDayOfWeek();
}

QString Locale::todayIso() const
{
    return QDate::currentDate().toString(Qt::ISODate);
}

QString Locale::calendarSystem() const
{
    return rtl() ? QStringLiteral("jalali") : QStringLiteral("gregorian");
}
