cmake_minimum_required(VERSION 3.16)
project(gddr VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

find_package(Qt6 REQUIRED COMPONENTS Widgets)

qt_add_executable(gddr
    main.cpp
    mainwindow.h
    mainwindow.cpp
    device_scanner.h
)

target_compile_options(gddr PRIVATE -O2 -Wall -Wextra)
target_link_libraries(gddr PRIVATE Qt6::Widgets)
