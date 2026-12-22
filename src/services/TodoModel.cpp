#include "services/TodoModel.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStringConverter>
#include <QTextStream>

namespace {

const QRegularExpression &checkboxPattern()
{
    static const QRegularExpression pattern(
        QStringLiteral(R"(^(\s*-\s*\[)([ xX])(\]\s*)(.*)$)"));
    return pattern;
}

} // namespace

TodoModel::TodoModel(const QString &path, QObject *parent)
    : QAbstractListModel(parent)
    , m_path(path)
{
    load();
}

int TodoModel::rowCount(const QModelIndex &parent) const
{
    if (parent.isValid())
        return 0;
    return m_rows.size();
}

QVariant TodoModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_rows.size())
        return {};

    const Row &row = m_rows.at(index.row());
    switch (role) {
    case TextRole:
        return row.text;
    case DoneRole:
        return row.done;
    default:
        return {};
    }
}

QHash<int, QByteArray> TodoModel::roleNames() const
{
    return {
        {TextRole, "text"},
        {DoneRole, "done"},
    };
}

void TodoModel::load()
{
    QFile file(m_path);
    if (!file.exists())
        createDefaultFile();

    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        beginResetModel();
        m_lines.clear();
        m_rows.clear();
        endResetModel();
        emit countChanged();
        return;
    }

    QTextStream stream(&file);
    stream.setEncoding(QStringConverter::Utf8);
    m_lines = stream.readAll().split(QLatin1Char('\n'));

    beginResetModel();
    m_rows.clear();
    for (int i = 0; i < m_lines.size(); ++i) {
        const QRegularExpressionMatch match = checkboxPattern().match(m_lines.at(i));
        if (!match.hasMatch())
            continue;
        Row row;
        row.lineIndex = i;
        row.done = match.captured(2).compare(QLatin1String(" "), Qt::CaseInsensitive) != 0;
        row.text = match.captured(4).trimmed();
        m_rows.append(row);
    }
    endResetModel();
    emit countChanged();
}

void TodoModel::toggle(int row)
{
    if (row < 0 || row >= m_rows.size())
        return;

    Row &item = m_rows[row];
    if (item.lineIndex < 0 || item.lineIndex >= m_lines.size())
        return;

    const QRegularExpressionMatch match = checkboxPattern().match(m_lines.at(item.lineIndex));
    if (!match.hasMatch())
        return;

    item.done = !item.done;
    QString line = m_lines.at(item.lineIndex);
    line[match.capturedStart(2)] = item.done ? QLatin1Char('x') : QLatin1Char(' ');
    m_lines[item.lineIndex] = line;

    if (!save())
        return;

    const QModelIndex modelIndex = index(row, 0);
    emit dataChanged(modelIndex, modelIndex, {DoneRole});
}

void TodoModel::add(const QString &text)
{
    QString cleaned = text.simplified();
    if (cleaned.isEmpty())
        return;

    m_lines.append(QStringLiteral("- [ ] ") + cleaned);
    if (!save())
        return;
    load();
}

void TodoModel::createDefaultFile() const
{
    QDir().mkpath(QFileInfo(m_path).absolutePath());
    QSaveFile file(m_path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text))
        return;
    QTextStream stream(&file);
    stream.setEncoding(QStringConverter::Utf8);
    stream << "# Todo\n\n- [ ] Add a first task\n- [x] Spike A passed\n";
    file.commit();
}

bool TodoModel::save()
{
    QDir().mkpath(QFileInfo(m_path).absolutePath());

    QSaveFile file(m_path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text))
        return false;

    QTextStream stream(&file);
    stream.setEncoding(QStringConverter::Utf8);
    stream << m_lines.join(QLatin1Char('\n'));
    return file.commit();
}
