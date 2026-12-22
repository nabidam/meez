#include "core/Config.h"

#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QSaveFile>
#include <QStandardPaths>

Config::Config(QObject *parent)
    : QObject(parent)
    , m_root(defaults())
{
}

QString Config::configDirectory()
{
    // applicationName is "meez" and no organization name is set, so this is
    // ~/.config/meez on Linux.
    return QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation);
}

QString Config::windowMode() const
{
    const QString mode = m_root.value(QStringLiteral("window"))
                             .toObject()
                             .value(QStringLiteral("mode"))
                             .toString();
    // Unknown values fall back to the default rather than guessing at a mode the
    // snippet cannot express.
    return mode == QLatin1String("fullscreen") ? QStringLiteral("fullscreen")
                                               : QStringLiteral("maximized");
}

QString Config::configPath() const
{
    return configDirectory() + QStringLiteral("/config.json");
}

QString Config::todoPath() const
{
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
           + QStringLiteral("/todo.md");
}

QJsonObject Config::defaults()
{
    QJsonArray layout{
        QJsonObject{{QStringLiteral("id"), QStringLiteral("clock")},
                    {QStringLiteral("type"), QStringLiteral("clock")},
                    {QStringLiteral("col"), 0},
                    {QStringLiteral("row"), 0},
                    {QStringLiteral("colSpan"), 6},
                    {QStringLiteral("rowSpan"), 2},
                    {QStringLiteral("settings"), QJsonObject{}}},
        QJsonObject{{QStringLiteral("id"), QStringLiteral("todo")},
                    {QStringLiteral("type"), QStringLiteral("todo")},
                    {QStringLiteral("col"), 0},
                    {QStringLiteral("row"), 2},
                    {QStringLiteral("colSpan"), 6},
                    {QStringLiteral("rowSpan"), 6},
                    {QStringLiteral("settings"), QJsonObject{}}},
        QJsonObject{{QStringLiteral("id"), QStringLiteral("shortcuts")},
                    {QStringLiteral("type"), QStringLiteral("shortcuts")},
                    {QStringLiteral("col"), 6},
                    {QStringLiteral("row"), 0},
                    {QStringLiteral("colSpan"), 6},
                    {QStringLiteral("rowSpan"), 8},
                    {QStringLiteral("settings"), QJsonObject{}}},
    };

    return QJsonObject{
        // 2 keys layouts by column count; 1 had a single "layout" array.
        {QStringLiteral("version"), 2},
        {QStringLiteral("window"), QJsonObject{{QStringLiteral("mode"), QStringLiteral("maximized")}}},
        {QStringLiteral("layouts"),
         QJsonObject{{QStringLiteral("12x8"), layout}}},
    };
}

bool Config::load()
{
    const QString path = configPath();
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        m_root = defaults();
        return save();
    }

    QJsonParseError error{};
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &error);
    if (error.error != QJsonParseError::NoError || !doc.isObject()) {
        // Do not overwrite a broken file silently: keep defaults in memory and let
        // the user fix or remove the file.
        m_root = defaults();
        return false;
    }

    m_root = doc.object();

    // M1 wrote one "layout". M2 keys layouts by column count. Migrate in memory;
    // the next save writes the new shape and drops the old key.
    if (!m_root.value(QStringLiteral("layouts")).isObject()) {
        const QJsonArray legacy = m_root.value(QStringLiteral("layout")).toArray();
        if (legacy.isEmpty()) {
            m_root = defaults();
            return false;
        }
        m_root.insert(QStringLiteral("layouts"),
                      QJsonObject{{QStringLiteral("12x8"), legacy}});
    }
    m_root.remove(QStringLiteral("layout"));

    if (m_root.value(QStringLiteral("layouts")).toObject().isEmpty()) {
        m_root = defaults();
        return false;
    }
    return true;
}

bool Config::save()
{
    const QString dir = configDirectory();
    if (!QDir().mkpath(dir))
        return false;

    QSaveFile file(configPath());
    if (!file.open(QIODevice::WriteOnly))
        return false;

    file.write(QJsonDocument(m_root).toJson(QJsonDocument::Indented));
    return file.commit();
}

QJsonObject Config::layouts() const
{
    return m_root.value(QStringLiteral("layouts")).toObject();
}

void Config::setLayouts(const QJsonObject &layouts)
{
    if (layouts.isEmpty())
        return;
    m_root.insert(QStringLiteral("layouts"), layouts);
}

QJsonArray Config::layout() const
{
    return layouts().value(QStringLiteral("12x8")).toArray();
}
