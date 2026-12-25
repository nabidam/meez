cmake_minimum_required(VERSION 3.21)

find_package(Qt6 6.8 REQUIRED COMPONENTS Test)

# Each test binary sets XDG_CONFIG_HOME/XDG_DATA_HOME to a temporary directory
# before constructing the application, so no user file is touched.
add_executable(tst_grid tst_grid.cpp)
target_link_libraries(tst_grid PRIVATE meez_core Qt6::Test)
add_test(NAME grid COMMAND tst_grid)

add_executable(tst_config tst_config.cpp)
target_link_libraries(tst_config PRIVATE meez_core Qt6::Test)
# The migration fixtures are committed source, read where they live: the file a
# v1/v2 upgrade is tested against is reviewable in the diff (same rule as calendar).
target_compile_definitions(tst_config PRIVATE
    MEEZ_CONFIG_FIXTURES_DIR="${CMAKE_SOURCE_DIR}/tests/fixtures")
add_test(NAME config COMMAND tst_config)

add_executable(tst_todo tst_todo.cpp)
target_link_libraries(tst_todo PRIVATE meez_core Qt6::Test)
add_test(NAME todo COMMAND tst_todo)

add_executable(tst_shortcuts tst_shortcuts.cpp)
target_link_libraries(tst_shortcuts PRIVATE meez_core Qt6::Test)
add_test(NAME shortcuts COMMAND tst_shortcuts)

add_executable(tst_usage tst_usage.cpp)
target_link_libraries(tst_usage PRIVATE meez_core Qt6::Test)
add_test(NAME usage COMMAND tst_usage)

add_executable(tst_platform tst_platform.cpp)
target_link_libraries(tst_platform PRIVATE meez_core Qt6::Test)
# The exposure rule is pinned against the same scrubbed hyprctl captures doctor uses.
target_compile_definitions(tst_platform PRIVATE
    MEEZ_DOCTOR_FIXTURES_DIR="${CMAKE_SOURCE_DIR}/tests/fixtures/doctor")
add_test(NAME platform COMMAND tst_platform)

add_executable(tst_board tst_board.cpp)
target_link_libraries(tst_board PRIVATE meez_core Qt6::Test)
add_test(NAME board COMMAND tst_board)

# U2: the notes file lifecycle and the Markdown preview, one binary.
add_executable(tst_notes tst_notes.cpp)
target_link_libraries(tst_notes PRIVATE meez_core Qt6::Test)
add_test(NAME notes COMMAND tst_notes)

add_executable(tst_settings tst_settings.cpp)
target_link_libraries(tst_settings PRIVATE meez_core Qt6::Test)
add_test(NAME settings COMMAND tst_settings)

add_executable(tst_clock tst_clock.cpp)
target_link_libraries(tst_clock PRIVATE meez_core Qt6::Test)
add_test(NAME clock COMMAND tst_clock)

# The Persian catalogue, loaded from the built .qm rather than the source tree.
# The path is a configure-time definition so no test hardcodes a build directory.
add_executable(tst_locale tst_locale.cpp)
target_link_libraries(tst_locale PRIVATE meez_core Qt6::Test)
target_compile_definitions(tst_locale PRIVATE
    MEEZ_QM_FILE="${MEEZ_QM_FILE}"
    MEEZ_TS_FILE="${MEEZ_TS_FILE}"
    MEEZ_LUPDATE_EXE="$<TARGET_FILE:Qt6::lupdate>"
    MEEZ_LUPDATE_FILES_FILE="${CMAKE_BINARY_DIR}/lupdate-sources.txt")
add_dependencies(tst_locale meez_lrelease)
add_test(NAME locale COMMAND tst_locale)

add_executable(tst_snippet tst_snippet.cpp)
target_link_libraries(tst_snippet PRIVATE meez_core Qt6::Test)
add_test(NAME snippet COMMAND tst_snippet)

# The calendar corpus is committed source: the tests read the .ics files where
# they live, so a fixture change is reviewable in the diff.
add_executable(tst_calendar tst_calendar.cpp)
target_link_libraries(tst_calendar PRIVATE meez_core Qt6::Test)
target_compile_definitions(tst_calendar PRIVATE
    MEEZ_FIXTURES_DIR="${CMAKE_SOURCE_DIR}/tests/fixtures/calendar")
add_test(NAME calendar COMMAND tst_calendar)

# U1: the weather parser against an in-process fake server, and the doctor check
# model. The fake serves committed JSON, so ctest never reaches Open-Meteo.
add_executable(tst_weather tst_weather.cpp)
target_link_libraries(tst_weather PRIVATE meez_core Qt6::Network Qt6::Test)
target_compile_definitions(tst_weather PRIVATE
    MEEZ_WEATHER_FIXTURES_DIR="${CMAKE_SOURCE_DIR}/tests/fixtures/weather")
add_test(NAME weather COMMAND tst_weather)

# U2: the command service against real child processes. Every scratch path is a
# QTemporaryDir, and ctest never needs a display.
add_executable(tst_command tst_command.cpp)
target_link_libraries(tst_command PRIVATE meez_core Qt6::Test)
add_test(NAME command COMMAND tst_command)

add_executable(tst_doctor tst_doctor.cpp)
target_link_libraries(tst_doctor PRIVATE meez_core Qt6::Test)
# The doctor fixtures are committed source, read where they live; MEEZ_BIN is the
# real binary the exit-code slot drives with its own temporary XDG roots.
target_compile_definitions(tst_doctor PRIVATE
    MEEZ_DOCTOR_FIXTURES_DIR="${CMAKE_SOURCE_DIR}/tests/fixtures/doctor"
    MEEZ_BIN="$<TARGET_FILE:meez>")
add_dependencies(tst_doctor meez)
add_test(NAME doctor COMMAND tst_doctor)

# The offscreen kernel journey loads the real qrc QML, so it needs the Quick
# runtime, not only the core library.
add_executable(tst_kernel tst_kernel.cpp)
target_link_libraries(tst_kernel PRIVATE meez_core Qt6::Test Qt6::Quick Qt6::Qml)
target_compile_definitions(tst_kernel PRIVATE
    MEEZ_QM_FILE="${MEEZ_QM_FILE}"
    MEEZ_WEATHER_FIXTURES_DIR="${CMAKE_SOURCE_DIR}/tests/fixtures/weather"
    MEEZ_DOCTOR_FIXTURES_DIR="${CMAKE_SOURCE_DIR}/tests/fixtures/doctor")
add_dependencies(tst_kernel meez_lrelease)
add_test(NAME kernel COMMAND tst_kernel)

# A source check, not a rendered one: the QML files are read from the source tree
# so the control list is auditable next to the file it talks about.
add_executable(tst_a11y tst_a11y.cpp)
target_link_libraries(tst_a11y PRIVATE meez_core Qt6::Test)
target_compile_definitions(tst_a11y PRIVATE MEEZ_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
add_test(NAME a11y COMMAND tst_a11y)

# U6: the real install rules into a temporary prefix, the AppStream file, the
# embedded Vazirmatn faces and the installed binary. The build directory is a
# configure-time definition because the test drives `cmake --install`.
add_executable(tst_packaging tst_packaging.cpp)
target_link_libraries(tst_packaging PRIVATE meez_core Qt6::Test)
target_compile_definitions(tst_packaging PRIVATE
    MEEZ_CMAKE_COMMAND="${CMAKE_COMMAND}"
    MEEZ_BUILD_DIR="${CMAKE_BINARY_DIR}"
    MEEZ_PACKAGED_VERSION="${PROJECT_VERSION}")
add_dependencies(tst_packaging meez meez_lrelease)
add_test(NAME packaging COMMAND tst_packaging)

# meez_core links QtGui, so QTEST_MAIN constructs a QGuiApplication. The tests are
# headless: never require a Wayland session to run them.
set_tests_properties(grid config board notes todo shortcuts usage platform snippet
    settings clock locale kernel a11y calendar weather command doctor packaging
    PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
