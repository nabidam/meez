#pragma once

#include <QStringList>

// The bundled Vazirmatn faces. The qrc lives in meez_core, which is a static
// library, so every executable that needs the resources calls through here
// instead of relying on a linker-visible initializer.
namespace MeezFonts {

// Registers :/fonts (once per process). Safe to call from a QCoreApplication;
// it touches the resource system, not a GUI font database.
void ensureRegistered();

// Registers the resources and adds Regular and Bold to the application font
// database. Returns the family names the database reported; empty means the
// resources were missing or the faces could not be loaded. Requires a
// QGuiApplication.
QStringList load();

} // namespace MeezFonts
