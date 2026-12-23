#pragma once

#include <QObject>
#include <QString>

// The QML-facing formatter and direction source for the interface locale. It
// holds no clock and no state beyond "en" or "fa": the agenda and month cards ask
// it for today's date and for the calendar system, so the services never keep a
// second clock of their own (docs/06-architecture.md section 8).
//
// Persian digits are applied at render time only. Stored JSON, Markdown and .ics
// content is never converted, and strings are never reversed by hand.
class Locale : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString code READ code NOTIFY changed)
    Q_PROPERTY(bool rtl READ rtl NOTIFY changed)
    Q_PROPERTY(QString languageName READ languageName NOTIFY changed)

public:
    explicit Locale(const QString &code = QStringLiteral("en"), QObject *parent = nullptr);

    // "en" | "fa"; anything else is treated as "en".
    QString code() const { return m_code; }
    bool rtl() const { return m_code == QLatin1String("fa"); }
    // The language's own name: "English", «فارسی».
    QString languageName() const;

    // Changes the formatter's language and emits changed() once. QML never writes
    // it: the persisted setting is Config's `locale`.
    void setCode(const QString &code);

    // Persian digits for fa, unchanged text for en. Render-time only.
    Q_INVOKABLE QString number(int value) const;
    Q_INVOKABLE QString digits(const QString &text) const;

    // Calendar names in the given system ("gregorian" or "jalali"). Every label
    // takes a Gregorian ISO date, because the stored and .ics dates are ISO.
    Q_INVOKABLE QString dateLabel(const QString &isoDate, const QString &calendar) const;
    Q_INVOKABLE QString weekdayLabel(const QString &isoDate, const QString &calendar) const;
    Q_INVOKABLE QString monthLabel(const QString &anchorIso, const QString &calendar) const;
    Q_INVOKABLE QString dayLabel(const QString &isoDate, const QString &calendar) const;
    // 24-hour time, matching the clock card's default. Accepts an ISO string with
    // or without an offset; the result is the local wall-clock time.
    Q_INVOKABLE QString timeLabel(const QString &isoDateTime, bool seconds = false) const;

    // Qt day number: Monday=1 … Sunday=7. fa starts on Saturday (6); en follows
    // the English locale.
    Q_INVOKABLE int firstDayOfWeek() const;

    // Today's Gregorian ISO date. The one source of "today" for the cards.
    Q_INVOKABLE QString todayIso() const;

    // A card's "auto" setting: "jalali" when the locale is fa, else "gregorian".
    Q_INVOKABLE QString calendarSystem() const;

signals:
    void changed();

private:
    static bool isJalali(const QString &calendar);
    QString m_code;
};
