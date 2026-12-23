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

    // Pure formatting, kept static so tests can pin a fixed instant.
    static QString formatTime(const QDateTime &now, const QString &format, bool withSeconds);
    // "gregorian" or "jalali"; anything else falls back to Gregorian.
    static QString formatDate(const QDate &date, const QString &calendar);

    Q_INVOKABLE QString timeText(const QString &format, bool withSeconds) const;
    Q_INVOKABLE QString dateText(const QString &calendar) const;

    int revision() const { return m_revision; }

    Q_INVOKABLE void refresh();
    Q_INVOKABLE void setActive(bool active);

signals:
    void tick();

private:
    void update();

    QDateTime m_now;
    int m_revision = 0;
    QTimer *m_timer = nullptr;
};
