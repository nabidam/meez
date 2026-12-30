#include "services/ShortcutModel.h"

#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QIcon>
#include <QSet>
#include <QStandardPaths>
#include <QStringConverter>
#include <QTextStream>

#include <algorithm>

namespace {

QHash<QString, QString> parseDesktopFile(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return {};

    QHash<QString, QString> entry;
    QTextStream stream(&file);
    stream.setEncoding(QStringConverter::Utf8);

    QString group;
    while (!stream.atEnd()) {
        const QString line = stream.readLine().trimmed();
        if (line.isEmpty() || line.startsWith(QLatin1Char('#')))
            continue;
        if (line.startsWith(QLatin1Char('[')) && line.endsWith(QLatin1Char(']'))) {
            group = line.mid(1, line.size() - 2);
            continue;
        }
        if (group != QLatin1String("Desktop Entry"))
            continue;

        const qsizetype equals = line.indexOf(QLatin1Char('='));
        if (equals <= 0)
            continue;
        entry.insert(line.left(equals), line.mid(equals + 1));
    }
    return entry;
}

bool isTrue(const QHash<QString, QString> &entry, const QString &key)
{
    return entry.value(key).compare(QLatin1String("true"), Qt::CaseInsensitive) == 0;
}

} // namespace

ShortcutModel::ShortcutModel(QObject *parent)
    : QAbstractListModel(parent)
{
    reload();
}

ShortcutModel::ShortcutModel(const QStringList &directories, QObject *parent)
    : QAbstractListModel(parent)
    , m_directories(directories)
{
    reload();
}

int ShortcutModel::rowCount(const QModelIndex &parent) const
{
    if (parent.isValid())
        return 0;
    return m_shortcuts.size();
}

QVariant ShortcutModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_shortcuts.size())
        return {};

    const ShortcutEntry &entry = m_shortcuts.at(index.row());
    switch (role) {
    case IdRole:
        return entry.id;
    case NameRole:
        return entry.name;
    case IconRole:
        return entry.icon;
    default:
        return {};
    }
}

QHash<int, QByteArray> ShortcutModel::roleNames() const
{
    return {
        {IdRole, "shortcutId"},
        {NameRole, "name"},
        {IconRole, "icon"},
    };
}

QString ShortcutModel::idAt(int row) const
{
    if (row < 0 || row >= m_shortcuts.size())
        return {};
    return m_shortcuts.at(row).id;
}

QString ShortcutModel::nameAt(int row) const
{
    if (row < 0 || row >= m_shortcuts.size())
        return {};
    return m_shortcuts.at(row).name;
}

QString ShortcutModel::iconAt(int row) const
{
    if (row < 0 || row >= m_shortcuts.size())
        return {};
    return m_shortcuts.at(row).icon;
}

QString ShortcutModel::execForId(const QString &id) const
{
    for (const ShortcutEntry &entry : m_shortcuts) {
        if (entry.id == id)
            return entry.exec;
    }
    return {};
}

QString ShortcutModel::windowClassForId(const QString &id) const
{
    for (const ShortcutEntry &entry : m_shortcuts) {
        if (entry.id == id)
            return entry.windowClass;
    }
    return {};
}

QString ShortcutModel::nameForId(const QString &id) const
{
    for (const ShortcutEntry &entry : m_shortcuts) {
        if (entry.id == id)
            return entry.name;
    }
    return {};
}

QString ShortcutModel::iconForId(const QString &id) const
{
    for (const ShortcutEntry &entry : m_shortcuts) {
        if (entry.id == id)
            return entry.icon;
    }
    return {};
}

void ShortcutModel::reload()
{
    beginResetModel();
    m_shortcuts.clear();

    QSet<QString> seen;
    const QStringList directories =
        m_directories.isEmpty()
            ? QStandardPaths::standardLocations(QStandardPaths::ApplicationsLocation)
            : m_directories;

    for (const QString &directory : directories) {
        QDirIterator iterator(directory, {QStringLiteral("*.desktop")}, QDir::Files,
                              QDirIterator::Subdirectories);
        while (iterator.hasNext()) {
            const QString path = iterator.next();
            const QString id = QFileInfo(path).fileName();
            if (seen.contains(id))
                continue;
            seen.insert(id);

            const QHash<QString, QString> entry = parseDesktopFile(path);
            if (entry.value(QStringLiteral("Type")) != QLatin1String("Application"))
                continue;
            if (isTrue(entry, QStringLiteral("NoDisplay")) || isTrue(entry, QStringLiteral("Hidden")))
                continue;

            const QString name = entry.value(QStringLiteral("Name")).trimmed();
            const QString exec = entry.value(QStringLiteral("Exec")).trimmed();
            if (name.isEmpty() || exec.isEmpty())
                continue;

            ShortcutEntry shortcut;
            shortcut.id = id;
            shortcut.name = name;
            shortcut.exec = exec;
            shortcut.icon = entry.value(QStringLiteral("Icon")).trimmed();
            // Keep only icons that actually resolve, so QML falls back to the letter
            // tile instead of logging an image-provider error for every bad name.
            if (!shortcut.icon.isEmpty()) {
                const bool absolute = shortcut.icon.startsWith(QLatin1Char('/'));
                const bool resolvable = absolute ? QFile::exists(shortcut.icon)
                                                 : QIcon::hasThemeIcon(shortcut.icon);
                if (!resolvable)
                    shortcut.icon.clear();
            }

            shortcut.windowClass = entry.value(QStringLiteral("StartupWMClass")).trimmed();
            if (shortcut.windowClass.isEmpty())
                shortcut.windowClass = id.chopped(8); // strip ".desktop"
            m_shortcuts.append(shortcut);
        }
    }

    std::sort(m_shortcuts.begin(), m_shortcuts.end(),
              [](const ShortcutEntry &a, const ShortcutEntry &b) {
                  return QString::localeAwareCompare(a.name, b.name) < 0;
              });

    endResetModel();
    emit reloaded();
}
