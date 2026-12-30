#pragma once

#include <QJsonObject>
#include <QJsonValue>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>
#include <QVector>

// One declarative settings field. This is the schema-lite subset settled in
// docs/13-plugin-platform.md section 7: string, number, integer, boolean, enum
// and color, with title, description, default, required, minimum/maximum,
// maxLength and enum values. There is no external validator dependency.
struct SettingsField
{
    enum Type {
        String,
        Number,
        Integer,
        Boolean,
        Enum,
        Color,
        // A .desktop id, rendered as a picker over the installed applications.
        // It is a built-in-only convenience: the v1.1 package schema still uses
        // the six generic types in docs/13-plugin-platform.md section 7.
        Application,
    };

    QString key;
    Type type = String;
    QString title;
    QString description;
    // Undefined when the field has no default at all; the card then falls back
    // to its own behaviour (shortcuts' automatic column count does this).
    QJsonValue defaultValue = QJsonValue(QJsonValue::Undefined);
    bool required = false;
    bool hasMinimum = false;
    double minimum = 0;
    bool hasMaximum = false;
    double maximum = 0;
    int maxLength = -1;
    // A UTF-8 byte budget, for a field whose consumer caps bytes rather than
    // characters (the command string's 1024-byte limit). Checked after
    // maxLength, so a value can be refused by either.
    int maxBytes = -1;
    QStringList values;

    QString typeName() const;
    // Form shape for QML: key, type, title, description, default, required,
    // minimum, maximum, maxLength, maxBytes, values (only what the field uses).
    QVariantMap toVariant() const;
};

// A parsed settings schema. Parsing never mutates the input, and resolving
// defaults never mutates stored settings: a board load or an opened form cannot
// rewrite config.json (docs/13 section 7).
class SettingsSchema
{
public:
    static SettingsSchema parse(const QJsonObject &schema);

    bool isValid() const { return m_errors.isEmpty(); }
    QStringList errors() const { return m_errors; }

    const QVector<SettingsField> &fields() const { return m_fields; }
    const SettingsField *field(const QString &key) const;

    // Defaults alone, as they would be written on an explicit save.
    QJsonObject defaults() const;

    // Stored values with defaults filled in for missing keys. Invalid stored
    // values are replaced by their default (or dropped when there is none), and
    // unknown keys are left untouched so a widget can still read them.
    QJsonObject resolved(const QJsonObject &stored) const;

    // Empty when the value is acceptable, otherwise a translated message.
    QString errorFor(const SettingsField &field, const QJsonValue &value) const;
    QString errorFor(const QString &key, const QVariant &value) const;

    // Per-key messages for a form submission. An absent key is fine unless the
    // field is required and has no default; an empty string means "unset".
    QVariantMap errorsFor(const QVariantMap &values) const;

    // Validate a submission and merge it with the unknown keys already stored.
    // `ok` is false when any value is invalid, and the result is then empty.
    QJsonObject sanitize(const QJsonObject &incoming, const QJsonObject &stored, bool *ok) const;

    // Fast path used by the board: resolve + validate in one pass.
    QVariantList toVariantList() const;

private:
    QVariantMap errorsForJson(const QJsonObject &values) const;

    QVector<SettingsField> m_fields;
    QStringList m_errors;
};
