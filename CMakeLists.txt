cmake_minimum_required(VERSION 3.21)

project(meez VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# 6.8 is the floor: it is the LTS Qt that ships on current distros. Do not raise
# it for a convenience feature without updating docs/06-architecture.md.
find_package(Qt6 6.8 REQUIRED COMPONENTS Core Gui Qml Quick QuickControls2 Network LinguistTools)
find_package(KF6CalendarCore 6.8 REQUIRED)

qt_standard_project_setup()

add_library(meez_core STATIC
    src/app/Doctor.cpp
    src/app/Doctor.h
    src/app/Fonts.cpp
    src/app/Fonts.h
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
    src/services/CalendarService.cpp
    src/services/CalendarService.h
    src/services/ClockService.cpp
    src/services/ClockService.h
    src/services/CommandService.cpp
    src/services/CommandService.h
    src/services/IconProvider.cpp
    src/services/IconProvider.h
    src/services/Locale.cpp
    src/services/Locale.h
    src/services/MarkdownRenderer.cpp
    src/services/MarkdownRenderer.h
    src/services/NotesLibrary.cpp
    src/services/NotesLibrary.h
    src/services/ShortcutModel.cpp
    src/services/ShortcutModel.h
    src/services/TodoModel.cpp
    src/services/TodoModel.h
    src/services/TodoFilterModel.cpp
    src/services/TodoFilterModel.h
    src/services/UsageLog.cpp
    src/services/UsageLog.h
    src/services/WeatherService.cpp
    src/services/WeatherService.h
    src/widgets/SettingsSchema.cpp
    src/widgets/SettingsSchema.h
    src/widgets/WidgetCatalog.cpp
    src/widgets/WidgetCatalog.h
)

target_include_directories(meez_core PUBLIC src)
target_link_libraries(meez_core PUBLIC Qt6::Core Qt6::Gui Qt6::Qml
    PRIVATE Qt6::Quick Qt6::Network KF6::CalendarCore)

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
# qrc:/qml/Main.qml is the path main.cpp already loads. They live in meez_core so
# the kernel test loads exactly the QML the app ships.
set(MEEZ_QML_SOURCES
    qml/Main.qml
    qml/Board.qml
    qml/NoteEditor.qml
    qml/SettingsPanel.qml
    qml/Toast.qml
    qml/widgets/AgendaCard.qml
    qml/widgets/CalendarCard.qml
    qml/widgets/ClockCard.qml
    qml/widgets/CommandCard.qml
    qml/widgets/LauncherCard.qml
    qml/widgets/NotesCard.qml
    qml/widgets/ShortcutsCard.qml
    qml/widgets/TodoCard.qml
    qml/widgets/WeatherCard.qml
)

qt_add_resources(meez_core "qml"
    PREFIX "/qml"
    BASE qml
    FILES ${MEEZ_QML_SOURCES}
)

# Vazirmatn Regular and Bold ride inside the binary, so Persian renders without a
# system font. The OFL text is installed beside the binary, not embedded; the
# doctor fonts check proves both halves. The system font remains the fallback.
qt_add_resources(meez_core "fonts"
    PREFIX "/fonts"
    BASE packaging/fonts
    FILES
        packaging/fonts/Vazirmatn-Regular.ttf
        packaging/fonts/Vazirmatn-Bold.ttf
)

# The Persian catalogue is built, not shipped pre-compiled. lupdate extracts the
# QML pages and the meez_core sources into translations/meez_fa.ts (a manual
# target: a normal build never rewrites a reviewed file); lrelease builds
# meez_fa.qm on every build and the executable carries it at :/i18n/meez_fa.qm.
# The tests get the same file path through a compile definition, so neither the
# source tree nor the working directory is assumed.
qt_add_lupdate(SOURCE_TARGETS meez_core
    TS_FILES translations/meez_fa.ts
    SOURCES ${MEEZ_QML_SOURCES}
    OPTIONS -no-obsolete -locations relative
)
qt_add_lrelease(TS_FILES translations/meez_fa.ts
    QM_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/i18n"
    QM_FILES_OUTPUT_VARIABLE MEEZ_QM_FILES
    LRELEASE_TARGET meez_lrelease
)
set(MEEZ_QM_FILE "${MEEZ_QM_FILES}")
set_source_files_properties(${MEEZ_QM_FILE} PROPERTIES GENERATED TRUE)
qt_add_resources(meez "translations"
    PREFIX "/i18n"
    BASE "${CMAKE_BINARY_DIR}/i18n"
    FILES ${MEEZ_QM_FILE}
)
set(MEEZ_TS_FILE "${CMAKE_CURRENT_SOURCE_DIR}/translations/meez_fa.ts")

# The drift gate. `tst_locale` re-runs the same extraction into a scratch .ts and
# compares the message sets with the committed catalogue, so a new `qsTr()` that
# nobody translated fails ctest instead of shipping an English sentence. The file
# list is written here because a compile definition cannot carry a path list.
get_target_property(_meez_core_sources meez_core SOURCES)
set(_meez_lupdate_files "")
foreach(_source IN LISTS _meez_core_sources MEEZ_QML_SOURCES)
    # The target also carries generated entries (the qrc .cpp); only the reviewed
    # sources and QML pages are extraction input.
    if(IS_ABSOLUTE "${_source}")
        continue()
    endif()
    if(_source MATCHES "\\.(cpp|h|qml)$"
       AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/${_source}")
        list(APPEND _meez_lupdate_files "${CMAKE_CURRENT_SOURCE_DIR}/${_source}")
    endif()
endforeach()
string(REPLACE ";" "\n" _meez_lupdate_list "${_meez_lupdate_files}")
file(WRITE "${CMAKE_BINARY_DIR}/lupdate-sources.txt" "${_meez_lupdate_list}\n")

# The complete install set R10 names. The desktop file and window class stay
# `meez` because the shipped Hyprland rule matches them; only the AppStream id is
# org.meez.Board.
install(TARGETS meez RUNTIME DESTINATION bin)
install(FILES packaging/meez.desktop DESTINATION share/applications)
install(FILES data/org.meez.Board.metainfo.xml DESTINATION share/metainfo)
install(FILES packaging/meez.svg DESTINATION share/icons/hicolor/scalable/apps)
install(FILES LICENSE-MIT DESTINATION share/licenses/meez RENAME MIT)
install(FILES LICENSE-APACHE DESTINATION share/licenses/meez RENAME Apache-2.0)
install(FILES packaging/fonts/Vazirmatn-OFL-1.1 DESTINATION share/licenses/meez)

# Release tarball through CMake's own packaging entry point: `cpack` or the
# `package` target. The archive root is the install prefix, so extracting it into
# a clean directory gives bin/meez and share/ directly. Nix and Flatpak are not
# built and are not advertised.
set(CPACK_PACKAGE_NAME "meez")
set(CPACK_PACKAGE_VENDOR "Meez")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "A home board of widgets on a dedicated workspace")
set(CPACK_PACKAGE_VERSION "${PROJECT_VERSION}")
set(CPACK_PACKAGE_FILE_NAME "meez-${PROJECT_VERSION}")
set(CPACK_GENERATOR "TGZ")
set(CPACK_PACKAGING_INSTALL_PREFIX "/")
set(CPACK_RESOURCE_FILE_LICENSE "${CMAKE_CURRENT_SOURCE_DIR}/LICENSE-MIT")
include(CPack)

include(CTest)
if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
