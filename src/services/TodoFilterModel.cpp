#include "services/TodoFilterModel.h"

#include "services/TodoModel.h"

TodoFilterModel::TodoFilterModel(QObject *parent)
    : QSortFilterProxyModel(parent)
{
}

void TodoFilterModel::setShowCompleted(bool showCompleted)
{
    if (m_showCompleted == showCompleted)
        return;
    // begin/endFilterChange is 6.10+; the 6.8 floor uses invalidateRowsFilter.
#if QT_VERSION >= QT_VERSION_CHECK(6, 10, 0)
    beginFilterChange();
    m_showCompleted = showCompleted;
    endFilterChange(QSortFilterProxyModel::Direction::Rows);
#else
    m_showCompleted = showCompleted;
    invalidateRowsFilter();
#endif
    emit showCompletedChanged();
}

void TodoFilterModel::toggle(int row)
{
    auto *todos = qobject_cast<TodoModel *>(sourceModel());
    if (!todos)
        return;
    const QModelIndex source = mapToSource(index(row, 0));
    if (!source.isValid())
        return;
    todos->toggle(source.row());
}

bool TodoFilterModel::filterAcceptsRow(int sourceRow, const QModelIndex &sourceParent) const
{
    if (m_showCompleted || !sourceModel())
        return true;
    const QVariant done = sourceModel()->index(sourceRow, 0, sourceParent).data(TodoModel::DoneRole);
    return !done.toBool();
}
