#include "app/Fonts.h"

#include <QFile>
#include <QFontDatabase>

namespace {

const QStringList kFontResources{
    QStringLiteral(":/fonts/Vazirmatn-Regular.ttf"),
    QStringLiteral(":/fonts/Vazirmatn-Bold.ttf"),
};

} // namespace

// Q_INIT_RESOURCE declares qInitResources_fonts at global scope; calling it from
// inside MeezFonts would make the compiler look for MeezFonts::qInitResources_fonts.
static void registerFontResources()
{
    Q_INIT_RESOURCE(fonts);
}

namespace MeezFonts {

void ensureRegistered()
{
    static bool registered = false;
    if (registered)
        return;
    // meez_core is static, so the qrc initializer is dropped unless something
    // references it. This is the one reference, and the guard keeps a second
    // call from registering the same tree twice.
    registerFontResources();
    registered = true;
}

QStringList load()
{
    ensureRegistered();

    QStringList families;
    for (const QString &path : kFontResources) {
        if (!QFile::exists(path))
            continue;
        const int id = QFontDatabase::addApplicationFont(path);
        if (id < 0)
            continue;
        for (const QString &family : QFontDatabase::applicationFontFamilies(id)) {
            if (!families.contains(family))
                families.append(family);
        }
    }
    return families;
}

} // namespace MeezFonts
