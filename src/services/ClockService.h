#pragma once

#include <QDate>
#include <QDateTime>
#include <QObject>
#include <QString>

class QTimer;

// Clock and date strings, including Jalali. One host timer drives every clock
// card: `revision` changes once per second and each card formats the current
// time with its own settings, so three clocks with three formats still cost one
// timer (docs/06-architecture.md section 8).
class ClockService : public QObject
{
    Q_OBJECT
    Q_PROPERTY(int revision READ revision NOTIFY tick)

public:
    explicit ClockService(QObject *parent = nullptr);

    // Pure formatting, kept static so tests can pin a fixed instant. The language
    // is "en" or "fa"; English is the default so the M1 strings stay exact.
    static QString formatTime(const QDateTime &now, const QString &format, bool withSeconds,
                              const QString &language = QStringLiteral("en"));
    // "gregorian" or "jalali"; anything else falls back to Gregorian. Jalali keeps
    // its weekday, because the Persian pass reads a day name, not only a number.
    static QString formatDate(const QDate &date, const QString &calendar,
                              const QString &language = QStringLiteral("en"));

    Q_INVOKABLE QString timeText(const QString &format, bool withSeconds) const;
    Q_INVOKABLE QString dateText(const QString &calendar) const;

    int revision() const { return m_revision; }

    // The active interface language; main.cpp sets it from Config once, and the
    // persisted switch applies on restart (R2). QML never writes it.
    void setLanguage(const QString &code);
    QString language() const { return m_language; }

    Q_INVOKABLE void refresh();
    Q_INVOKABLE void setActive(bool active);

signals:
    void tick();

private:
    void update();

    QDateTime m_now;
    QString m_language = QStringLiteral("en");
    int m_revision = 0;
    QTimer *m_timer = nullptr;
};
