#include "widgets/SettingsSchema.h"

#include <QCoreApplication>
#include <QJsonArray>
#include <QMetaType>
#include <QRegularExpression>

#include <cmath>

namespace {

QString numberText(double value)
{
    return QString::number(value, 'g', 12);
}

QJsonValue toJsonValue(const QVariant &value)
{
    if (!value.isValid())
        return QJsonValue(QJsonValue::Undefined);
    if (value.metaType().id() == QMetaType::QJsonValue)
        return value.toJsonValue();
    return QJsonValue::fromVariant(value);
}

bool isColour(const QString &text)
{
    static const QRegularExpression pattern(QStringLiteral("^#[0-9a-fA-F]{6}$"));
    return pattern.match(text).hasMatch();
}

bool isDesktopId(const QString &text)
{
    // A desktop id is a file name, never a path: reject separators, whitespace
    // and NUL instead of enumerating which letters a packager may use.
    if (!text.endsWith(QLatin1String(".desktop")) || text.size() <= 8)
        return false;
    for (const QChar character : text) {
        if (character == QLatin1Char('/') || character == QLatin1Char('\\')
            || character.isSpace() || character.unicode() == 0) {
            return false;
        }
    }
    return true;
}

} // namespace

QString SettingsField::typeName() const
{
    switch (type) {
    case String:
        return QStringLiteral("string");
    case Number:
        return QStringLiteral("number");
    case Integer:
        return QStringLiteral("integer");
    case Boolean:
        return QStringLiteral("boolean");
    case Enum:
        return QStringLiteral("enum");
    case Color:
        return QStringLiteral("color");
    case Application:
        return QStringLiteral("app");
    }
    return QStringLiteral("string");
}

QVariantMap SettingsField::toVariant() const
{
    QVariantMap map{
        {QStringLiteral("key"), key},
        {QStringLiteral("type"), typeName()},
        {QStringLiteral("title"), title.isEmpty() ? key : title},
        {QStringLiteral("required"), required},
    };
    if (!description.isEmpty())
        map.insert(QStringLiteral("description"), description);
    if (!defaultValue.isUndefined()) {
        QVariant fallback = defaultValue.toVariant();
        if (type == Integer && fallback.metaType().id() == QMetaType::Double)
            fallback = defaultValue.toInt();
        map.insert(QStringLiteral("default"), fallback);
    }
    if (hasMinimum)
        map.insert(QStringLiteral("minimum"), minimum);
    if (hasMaximum)
        map.insert(QStringLiteral("maximum"), maximum);
    if (maxLength >= 0)
        map.insert(QStringLiteral("maxLength"), maxLength);
    if (maxBytes >= 0)
        map.insert(QStringLiteral("maxBytes"), maxBytes);
    if (!values.isEmpty())
        map.insert(QStringLiteral("values"), values);
    return map;
}

SettingsSchema SettingsSchema::parse(const QJsonObject &schema)
{
    SettingsSchema parsed;
    for (auto it = schema.begin(); it != schema.end(); ++it) {
        const QString key = it.key();
        if (key.isEmpty()) {
            parsed.m_errors.append(
                QCoreApplication::translate("SettingsSchema", "A settings field has no key."));
            continue;
        }
        if (!it.value().isObject()) {
            parsed.m_errors.append(QCoreApplication::translate("SettingsSchema",
                                                               "%1 is not an object.").arg(key));
            continue;
        }

        const QJsonObject raw = it.value().toObject();
        SettingsField field;
        field.key = key;

        const QString type = raw.value(QStringLiteral("type")).toString();
        if (type == QLatin1String("string")) {
            field.type = SettingsField::String;
        } else if (type == QLatin1String("number")) {
            field.type = SettingsField::Number;
        } else if (type == QLatin1String("integer")) {
            field.type = SettingsField::Integer;
        } else if (type == QLatin1String("boolean")) {
            field.type = SettingsField::Boolean;
        } else if (type == QLatin1String("enum")) {
            field.type = SettingsField::Enum;
        } else if (type == QLatin1String("color")) {
            field.type = SettingsField::Color;
        } else if (type == QLatin1String("app")) {
            field.type = SettingsField::Application;
        } else {
            parsed.m_errors.append(
                QCoreApplication::translate("SettingsSchema",
                                            "%1 has an unsupported type '%2'.")
                    .arg(key, type.isEmpty() ? QStringLiteral("(missing)") : type));
            continue;
        }

        field.title = raw.value(QStringLiteral("title")).toString();
        field.description = raw.value(QStringLiteral("description")).toString();
        field.required = raw.value(QStringLiteral("required")).toBool(false);
        if (!raw.value(QStringLiteral("required")).isUndefined()
            && !raw.value(QStringLiteral("required")).isBool()) {
            parsed.m_errors.append(QCoreApplication::translate(
                "SettingsSchema", "%1: \"required\" must be true or false.").arg(key));
            continue;
        }

        const QJsonValue minimum = raw.value(QStringLiteral("minimum"));
        const QJsonValue maximum = raw.value(QStringLiteral("maximum"));
        if (minimum.isDouble()) {
            field.hasMinimum = true;
            field.minimum = minimum.toDouble();
        } else if (!minimum.isUndefined()) {
            parsed.m_errors.append(QCoreApplication::translate(
                "SettingsSchema", "%1: \"minimum\" must be a number.").arg(key));
            continue;
        }
        if (maximum.isDouble()) {
            field.hasMaximum = true;
            field.maximum = maximum.toDouble();
        } else if (!maximum.isUndefined()) {
            parsed.m_errors.append(QCoreApplication::translate(
                "SettingsSchema", "%1: \"maximum\" must be a number.").arg(key));
            continue;
        }
        if (field.hasMinimum && field.hasMaximum && field.minimum > field.maximum) {
            parsed.m_errors.append(QCoreApplication::translate(
                "SettingsSchema", "%1: minimum is larger than maximum.").arg(key));
            continue;
        }

        const QJsonValue maxLength = raw.value(QStringLiteral("maxLength"));
        if (maxLength.isDouble()) {
            const double length = maxLength.toDouble();
            if (length < 0 || std::floor(length) != length) {
                parsed.m_errors.append(QCoreApplication::translate(
                    "SettingsSchema", "%1: \"maxLength\" must be a positive integer.").arg(key));
                continue;
            }
            field.maxLength = static_cast<int>(length);
        } else if (!maxLength.isUndefined()) {
            parsed.m_errors.append(QCoreApplication::translate(
                "SettingsSchema", "%1: \"maxLength\" must be an integer.").arg(key));
            continue;
        }

        const QJsonValue maxBytes = raw.value(QStringLiteral("maxBytes"));
        if (maxBytes.isDouble()) {
            const double length = maxBytes.toDouble();
            if (length < 0 || std::floor(length) != length) {
                parsed.m_errors.append(QCoreApplication::translate(
                    "SettingsSchema", "%1: \"maxBytes\" must be a positive integer.").arg(key));
                continue;
            }
            field.maxBytes = static_cast<int>(length);
        } else if (!maxBytes.isUndefined()) {
            parsed.m_errors.append(QCoreApplication::translate(
                "SettingsSchema", "%1: \"maxBytes\" must be an integer.").arg(key));
            continue;
        }

        const QJsonValue values = raw.value(QStringLiteral("values"));
        if (field.type == SettingsField::Enum) {
            if (!values.isArray() || values.toArray().isEmpty()) {
                parsed.m_errors.append(QCoreApplication::translate(
                    "SettingsSchema", "%1: an enum needs a non-empty \"values\" list.").arg(key));
                continue;
            }
            for (const QJsonValue &value : values.toArray()) {
                if (!value.isString()) {
                    parsed.m_errors.append(QCoreApplication::translate(
                        "SettingsSchema", "%1: enum values must be strings.").arg(key));
                    break;
                }
                field.values.append(value.toString());
            }
            if (field.values.size() != values.toArray().size())
                continue;
        } else if (!values.isUndefined()) {
            parsed.m_errors.append(QCoreApplication::translate(
                "SettingsSchema", "%1: \"values\" is only meaningful for an enum.").arg(key));
            continue;
        }

        const QJsonValue fallback = raw.value(QStringLiteral("default"));
        if (!fallback.isUndefined()) {
            field.defaultValue = fallback;
            const QString problem = parsed.errorFor(field, fallback);
            if (!problem.isEmpty()) {
                parsed.m_errors.append(QCoreApplication::translate(
                    "SettingsSchema", "%1: default %2").arg(key, problem));
                continue;
            }
        }

        parsed.m_fields.append(field);
    }
    return parsed;
}

const SettingsField *SettingsSchema::field(const QString &key) const
{
    for (const SettingsField &candidate : m_fields) {
        if (candidate.key == key)
            return &candidate;
    }
    return nullptr;
}

QJsonObject SettingsSchema::defaults() const
{
    QJsonObject result;
    for (const SettingsField &field : m_fields) {
        if (!field.defaultValue.isUndefined())
            result.insert(field.key, field.defaultValue);
    }
    return result;
}

QJsonObject SettingsSchema::resolved(const QJsonObject &stored) const
{
    QJsonObject result = stored;
    for (const SettingsField &field : m_fields) {
        const auto it = stored.constFind(field.key);
        const bool present = it != stored.constEnd() && !it->isNull() && !it->isUndefined();
        if (present && errorFor(field, it.value()).isEmpty())
            continue;

        if (!field.defaultValue.isUndefined())
            result.insert(field.key, field.defaultValue);
        else
            result.remove(field.key);
    }
    return result;
}

QString SettingsSchema::errorFor(const SettingsField &field, const QJsonValue &value) const
{
    if (value.isUndefined() || value.isNull())
        return QCoreApplication::translate("SettingsSchema", "A value is required.");

    switch (field.type) {
    case SettingsField::String: {
        if (!value.isString())
            return QCoreApplication::translate("SettingsSchema", "Must be text.");
        const QString text = value.toString();
        if (field.required && text.trimmed().isEmpty())
            return QCoreApplication::translate("SettingsSchema", "A value is required.");
        if (field.maxLength >= 0 && text.size() > field.maxLength) {
            return QCoreApplication::translate("SettingsSchema",
                                               "Must be at most %1 characters.")
                .arg(field.maxLength);
        }
        // R5: the command's cap is bytes, not UTF-16 code units, so a Persian
        // command is measured the way the service measures it.
        if (field.maxBytes >= 0 && text.toUtf8().size() > field.maxBytes) {
            return QCoreApplication::translate("SettingsSchema", "Must be at most %1 bytes.")
                .arg(field.maxBytes);
        }
        return {};
    }
    case SettingsField::Number:
    case SettingsField::Integer: {
        if (!value.isDouble()) {
            if (field.type == SettingsField::Integer)
                return QCoreApplication::translate("SettingsSchema", "Must be a whole number.");
            return QCoreApplication::translate("SettingsSchema", "Must be a number.");
        }
        const double number = value.toDouble();
        if (!std::isfinite(number))
            return QCoreApplication::translate("SettingsSchema", "Must be a number.");
        if (field.type == SettingsField::Integer && std::floor(number) != number)
            return QCoreApplication::translate("SettingsSchema", "Must be a whole number.");
        if (field.hasMinimum && number < field.minimum) {
            return QCoreApplication::translate("SettingsSchema", "Must be at least %1.")
                .arg(numberText(field.minimum));
        }
        if (field.hasMaximum && number > field.maximum) {
            return QCoreApplication::translate("SettingsSchema", "Must be at most %1.")
                .arg(numberText(field.maximum));
        }
        return {};
    }
    case SettingsField::Boolean:
        if (value.isBool())
            return {};
        return QCoreApplication::translate("SettingsSchema", "Must be on or off.");
    case SettingsField::Enum:
        if (!value.isString() || !field.values.contains(value.toString())) {
            return QCoreApplication::translate("SettingsSchema", "Must be one of: %1.")
                .arg(field.values.join(QStringLiteral(", ")));
        }
        return {};
    case SettingsField::Color:
        if (!value.isString() || !isColour(value.toString()))
            return QCoreApplication::translate("SettingsSchema", "Must be a colour like #1a2b3c.");
        return {};
    case SettingsField::Application: {
        if (!value.isString())
            return QCoreApplication::translate("SettingsSchema", "Must be an application id.");
        const QString text = value.toString();
        if (text.trimmed().isEmpty()) {
            if (field.required)
                return QCoreApplication::translate("SettingsSchema", "A value is required.");
            return {};
        }
        if (!isDesktopId(text))
            return QCoreApplication::translate("SettingsSchema",
                                               "Choose an installed application.");
        return {};
    }
    }
    return {};
}

QString SettingsSchema::errorFor(const QString &key, const QVariant &value) const
{
    const SettingsField *field = this->field(key);
    if (!field)
        return QCoreApplication::translate("SettingsSchema", "Unknown setting.");
    return errorFor(*field, toJsonValue(value));
}

QVariantMap SettingsSchema::errorsFor(const QVariantMap &values) const
{
    return errorsForJson(QJsonObject::fromVariantMap(values));
}

QVariantMap SettingsSchema::errorsForJson(const QJsonObject &values) const
{
    QVariantMap errors;
    for (const SettingsField &field : m_fields) {
        const auto it = values.constFind(field.key);
        const bool present = it != values.constEnd() && !it->isNull() && !it->isUndefined();

        if (!present) {
            if (field.required && field.defaultValue.isUndefined())
                errors.insert(
                    field.key,
                    QCoreApplication::translate("SettingsSchema", "A value is required."));
            continue;
        }

        // An empty optional editor (an integer with no default, say) means
        // "unset" rather than an invalid value.
        if (it->isString() && it->toString().isEmpty()
            && field.type != SettingsField::String) {
            if (field.required)
                errors.insert(
                    field.key,
                    QCoreApplication::translate("SettingsSchema", "A value is required."));
            continue;
        }

        const QString problem = errorFor(field, it.value());
        if (!problem.isEmpty())
            errors.insert(field.key, problem);
    }
    return errors;
}

QJsonObject SettingsSchema::sanitize(const QJsonObject &incoming, const QJsonObject &stored,
                                     bool *ok) const
{
    if (ok)
        *ok = false;
    if (!errorsForJson(incoming).isEmpty())
        return {};

    // Unknown keys already in the file belong to the instance, not to the form,
    // so a save through the generated form cannot drop them.
    QJsonObject result;
    for (auto it = stored.begin(); it != stored.end(); ++it) {
        if (!field(it.key()))
            result.insert(it.key(), it.value());
    }

    for (const SettingsField &field : m_fields) {
        const auto it = incoming.constFind(field.key);
        if (it != incoming.constEnd() && !it->isNull() && !it->isUndefined()) {
            result.insert(field.key, it.value());
            continue;
        }
        // Missing keys are written out with their default on an explicit save.
        if (!field.defaultValue.isUndefined())
            result.insert(field.key, field.defaultValue);
    }

    if (ok)
        *ok = true;
    return result;
}

QVariantList SettingsSchema::toVariantList() const
{
    QVariantList list;
    list.reserve(m_fields.size());
    for (const SettingsField &field : m_fields)
        list.append(field.toVariant());
    return list;
}
