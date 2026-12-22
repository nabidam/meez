#pragma once

#include <QQuickImageProvider>

// Serves freedesktop theme icons to QML as image://theme/<name>. Qt Quick has no
// public type for themed icons (IconImage is a private QtQuick.Controls.impl type),
// so the lookup happens here with QIcon::fromTheme.
class IconProvider : public QQuickImageProvider
{
public:
    IconProvider();

    QPixmap requestPixmap(const QString &id, QSize *size, const QSize &requestedSize) override;
};
