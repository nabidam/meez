#include "services/IconProvider.h"

#include <QIcon>

IconProvider::IconProvider()
    : QQuickImageProvider(QQuickImageProvider::Pixmap)
{
}

QPixmap IconProvider::requestPixmap(const QString &id, QSize *size, const QSize &requestedSize)
{
    const QString name = QString::fromUtf8(QByteArray::fromPercentEncoding(id.toUtf8()));
    if (name.isEmpty())
        return {};

    QIcon icon = QIcon::fromTheme(name);
    if (icon.isNull() && name.startsWith(QLatin1Char('/')))
        icon = QIcon(name);
    if (icon.isNull())
        return {};

    const QSize target = requestedSize.isValid() ? requestedSize : QSize(64, 64);
    const QPixmap pixmap = icon.pixmap(target);
    if (size)
        *size = pixmap.size();
    return pixmap;
}
