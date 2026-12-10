cmake_minimum_required(VERSION 3.21)
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

project(Auto_Mofen VERSION 1.0.0)

add_library(${PROJECT_NAME} SHARED
    main.cpp
)

add_subdirectory($ENV{GEODE_SDK} geode)

setup_geode_mod(${PROJECT_NAME})
