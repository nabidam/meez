#pragma once

#include <QDateTime>
#include <QObject>
#include <QString>

class QTimer;

// Clock and date strings, including Jalali. The timer runs only once per second
// while the board is visible; the QML side owns visibility.
class ClockService : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString time READ time NOTIFY tick)
    Q_PROPERTY(QString date READ date NOTIFY tick)
    Q_PROPERTY(QString jalaliDate READ jalaliDate NOTIFY tick)

public:
    explicit ClockService(QObject *parent = nullptr);

    QString time() const;
    QString date() const;
    QString jalaliDate() const;

    Q_INVOKABLE void refresh();
    Q_INVOKABLE void setActive(bool active);

signals:
    void tick();

private:
    void update();

    QDateTime m_now;
    QTimer *m_timer = nullptr;
};
