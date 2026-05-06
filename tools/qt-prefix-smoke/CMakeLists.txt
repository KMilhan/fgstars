cmake_minimum_required(VERSION 3.25)

project(starstudio_qt_prefix_smoke LANGUAGES CXX)

set(CMAKE_AUTOMOC ON)
set(CMAKE_CXX_STANDARD 26)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT DEFINED STARSTUDIO_REPO_ROOT)
    message(FATAL_ERROR "STARSTUDIO_REPO_ROOT is required")
endif()

find_package(Qt6 REQUIRED COMPONENTS Core Widgets)

add_subdirectory("${STARSTUDIO_REPO_ROOT}/kstars/starstudio" starstudio-product)

add_executable(starstudio_qt_prefix_smoke qt_prefix_smoke.cpp)
target_include_directories(starstudio_qt_prefix_smoke PRIVATE "${STARSTUDIO_REPO_ROOT}/kstars")
target_link_libraries(starstudio_qt_prefix_smoke PRIVATE starstudio_runtime starstudio_shell)
