#pragma once

#include <QAbstractListModel>
#include <QJsonArray>
#include <QJsonObject>
#include <QString>
#include <QVector>

struct WidgetInstance
{
    QString id;
    QString type;
    int col = 0;
    int row = 0;
    int colSpan = 1;
    int rowSpan = 1;
    QJsonObject settings;
};

class BoardModel : public QAbstractListModel
{
    Q_OBJECT

public:
    enum Roles {
        IdRole = Qt::UserRole + 1,
        TypeRole,
        ColRole,
        RowRole,
        ColSpanRole,
        RowSpanRole,
    };

    explicit BoardModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    void setLayout(const QJsonArray &layout);

private:
    QVector<WidgetInstance> m_widgets;
};
