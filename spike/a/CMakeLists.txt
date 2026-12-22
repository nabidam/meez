cmake_minimum_required(VERSION 3.21)

project(meez_spike_a LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Qt6 6.8 REQUIRED COMPONENTS Quick)

qt_standard_project_setup()

qt_add_executable(meez-spike-a
    main.cpp
)

target_link_libraries(meez-spike-a PRIVATE Qt6::Quick)
