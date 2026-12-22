#pragma once

#include <QLocalServer>
#include <QObject>
#include <QString>

// Small single-instance channel. M1 deliberately avoids a KF6 dependency; KDBusService
// can replace this later without changing the CLI. See ADR-009.
class SingleInstance : public QObject
{
    Q_OBJECT

public:
    explicit SingleInstance(QObject *parent = nullptr);

    bool notifyExisting();
    bool listen();

signals:
    void showRequested();

private:
    void onNewConnection();

    QString m_name;
    QLocalServer m_server;
};
