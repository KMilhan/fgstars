cmake_minimum_required(VERSION 3.25)

project(starstudio_product LANGUAGES CXX)

set(CMAKE_AUTOMOC ON)
set(CMAKE_CXX_STANDARD 26)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")

if(NOT DEFINED STARSTUDIO_REPO_ROOT)
    message(FATAL_ERROR "STARSTUDIO_REPO_ROOT is required")
endif()

find_package(Qt6 REQUIRED COMPONENTS Core Widgets)

add_subdirectory("${STARSTUDIO_REPO_ROOT}/kstars/starstudio" starstudio-product)
