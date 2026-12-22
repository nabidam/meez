#pragma once

#include <QJsonArray>
#include <QJsonObject>
#include <QObject>
#include <QString>

// Owns ~/.config/meez/config.json. The file is the source of truth; the UI never
// holds state the file cannot express (docs/06-architecture.md section 6.2).
class Config : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString configPath READ configPath CONSTANT)
    Q_PROPERTY(QString todoPath READ todoPath CONSTANT)

public:
    explicit Config(QObject *parent = nullptr);

    bool load();
    bool save();

    // Layouts keyed "<columns>x<rows>" ("12x8", "6x8"). `layout()` is the
    // 12-column one, kept for callers that only care about the wide board.
    QJsonObject layouts() const;
    void setLayouts(const QJsonObject &layouts);
    QJsonArray layout() const;

    // "maximized" (bar visible, default) or "fullscreen" (covers the bar).
    // ADR-012.
    QString windowMode() const;

    QString configPath() const;
    QString todoPath() const;

private:
    static QJsonObject defaults();
    static QString configDirectory();

    QJsonObject m_root;
};
