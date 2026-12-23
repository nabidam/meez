cmake_minimum_required(VERSION 3.21)

project(meez VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# 6.8 is the floor: it is the LTS Qt that ships on current distros. Do not raise
# it for a convenience feature without updating docs/06-architecture.md.
find_package(Qt6 6.8 REQUIRED COMPONENTS Core Gui Qml Quick QuickControls2)

qt_standard_project_setup()

add_library(meez_core STATIC
    src/app/HyprlandSnippet.cpp
    src/app/HyprlandSnippet.h
    src/app/SingleInstance.cpp
    src/app/SingleInstance.h
    src/board/BoardModel.cpp
    src/board/BoardModel.h
    src/board/GridGeometry.cpp
    src/board/GridGeometry.h
    src/core/Config.cpp
    src/core/Config.h
    src/platform/Platform.cpp
    src/platform/Platform.h
    src/services/ClockService.cpp
    src/services/ClockService.h
    src/services/IconProvider.cpp
    src/services/IconProvider.h
    src/services/ShortcutModel.cpp
    src/services/ShortcutModel.h
    src/services/TodoModel.cpp
    src/services/TodoModel.h
    src/services/TodoFilterModel.cpp
    src/services/TodoFilterModel.h
    src/services/UsageLog.cpp
    src/services/UsageLog.h
    src/widgets/SettingsSchema.cpp
    src/widgets/SettingsSchema.h
    src/widgets/WidgetCatalog.cpp
    src/widgets/WidgetCatalog.h
)

target_include_directories(meez_core PUBLIC src)
target_link_libraries(meez_core PUBLIC Qt6::Core Qt6::Gui Qt6::Qml PRIVATE Qt6::Quick)

qt_add_executable(meez
    src/main.cpp
)

target_link_libraries(meez PRIVATE
    meez_core
    Qt6::Quick
    Qt6::QuickControls2
)

target_compile_definitions(meez PRIVATE MEEZ_VERSION="${PROJECT_VERSION}")

# Plain resources rather than a QML module: M1 has no importable QML types, and
# qrc:/qml/Main.qml is the path main.cpp already loads.
qt_add_resources(meez "qml"
    PREFIX "/qml"
    BASE qml
    FILES
        qml/Main.qml
        qml/Board.qml
        qml/SettingsPanel.qml
        qml/Toast.qml
        qml/widgets/ClockCard.qml
        qml/widgets/ShortcutsCard.qml
        qml/widgets/TodoCard.qml
)

install(TARGETS meez RUNTIME DESTINATION bin)
install(FILES packaging/meez.desktop DESTINATION share/applications)
install(FILES packaging/meez.svg DESTINATION share/icons/hicolor/scalable/apps)

include(CTest)
if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
