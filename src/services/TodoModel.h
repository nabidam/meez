#pragma once

#include <QAbstractListModel>
#include <QString>
#include <QStringList>
#include <QVector>

class TodoModel : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY countChanged)

public:
    enum Roles {
        TextRole = Qt::UserRole + 1,
        DoneRole,
    };

    explicit TodoModel(const QString &path, QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    int count() const { return m_rows.size(); }

    void load();

    Q_INVOKABLE void toggle(int row);
    Q_INVOKABLE void add(const QString &text);

signals:
    void countChanged();

private:
    struct Row
    {
        int lineIndex = -1;
        QString text;
        bool done = false;
    };

    bool save();
    void createDefaultFile() const;

    QString m_path;
    QStringList m_lines;
    QVector<Row> m_rows;
};
