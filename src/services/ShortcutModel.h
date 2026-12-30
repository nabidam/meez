#pragma once

#include <QAbstractListModel>
#include <QString>
#include <QVector>

struct ShortcutEntry
{
    QString id;
    QString name;
    QString exec;
    QString icon;
    // StartupWMClass when declared, otherwise the desktop id without ".desktop".
    // Used to recognise a window that an already-running app raised (ADR-010).
    QString windowClass;
};

class ShortcutModel : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY reloaded)

public:
    enum Roles {
        IdRole = Qt::UserRole + 1,
        NameRole,
        IconRole,
    };

    explicit ShortcutModel(QObject *parent = nullptr);
    // Tests and future overrides: read only these directories.
    explicit ShortcutModel(const QStringList &directories, QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    int count() const { return m_shortcuts.size(); }

    void reload();

    Q_INVOKABLE QString idAt(int row) const;
    Q_INVOKABLE QString nameAt(int row) const;
    Q_INVOKABLE QString iconAt(int row) const;
    Q_INVOKABLE QString execForId(const QString &id) const;
    Q_INVOKABLE QString windowClassForId(const QString &id) const;
    Q_INVOKABLE QString nameForId(const QString &id) const;
    Q_INVOKABLE QString iconForId(const QString &id) const;

signals:
    void reloaded();

private:
    QVector<ShortcutEntry> m_shortcuts;
    QStringList m_directories;
};
