#pragma once

#include <QSortFilterProxyModel>

// Per-card view of the shared todo file. `showCompleted` off hides done rows
// without touching todo.md or the shared TodoModel, and toggle() maps the visible
// row back to the source so adding and ticking keep working.
class TodoFilterModel : public QSortFilterProxyModel
{
    Q_OBJECT
    Q_PROPERTY(bool showCompleted READ showCompleted WRITE setShowCompleted NOTIFY
                   showCompletedChanged)

public:
    explicit TodoFilterModel(QObject *parent = nullptr);

    bool showCompleted() const { return m_showCompleted; }
    void setShowCompleted(bool showCompleted);

    Q_INVOKABLE void toggle(int row);

signals:
    void showCompletedChanged();

protected:
    bool filterAcceptsRow(int sourceRow, const QModelIndex &sourceParent) const override;

private:
    bool m_showCompleted = true;
};
