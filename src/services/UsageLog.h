#pragma once

#include <QObject>
#include <QString>

// Local usage log for the ADR-011 dogfood gate: when the board was focused and how
// many shortcuts were launched. One JSON object per line, no app arguments, no
// window titles, never leaves the machine.
class UsageLog : public QObject
{
    Q_OBJECT

public:
    explicit UsageLog(QObject *parent = nullptr);

    static QString path();

    // Focus changes are paired into durations; a trailing focus with no unfocus is
    // ignored by the report.
    void setActive(bool active);
    void recordLaunch(const QString &desktopId);

    Q_INVOKABLE void record(const QString &event, const QString &detail = {});

    // Human-readable summary of the last `days` calendar days.
    static QString report(int days = 14);

private:
    void append(const QString &event, const QString &detail);

    bool m_active = false;
};
