cmake_minimum_required(VERSION 3.21)

# Geode mod project: TrajPath
# Target: Geode 6.1.0, Geometry Dash 2.2091

if (NOT DEFINED ENV{GEODE_SDK})
    message(FATAL_ERROR "Please define the GEODE_SDK environment variable to the path of your Geode SDK clone/install!")
else()
    message(STATUS "Found Geode SDK: $ENV{GEODE_SDK}")
endif()

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

project(TrajPath VERSION 1.0.0)

file(GLOB SOURCES
    src/*.cpp
)

add_library(${PROJECT_NAME} SHARED ${SOURCES})

# GDReplayFormat is vendored locally under libs/ so CI builds don't depend on
# fetching it from GitHub every run (keeps builds fast and avoids hitting
# GitHub rate limits on Actions runners).
add_subdirectory($ENV{GEODE_SDK} ${CMAKE_CURRENT_BINARY_DIR}/geode)

set(LIBGDR_BUILD_TESTS OFF CACHE BOOL "" FORCE)
add_subdirectory(libs/GDReplayFormat)
target_link_libraries(${PROJECT_NAME} libGDR)

setup_geode_mod(${PROJECT_NAME})
