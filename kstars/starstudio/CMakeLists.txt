add_library(starstudio_translation STATIC
    translation.cpp
    translation.h
)
target_include_directories(starstudio_translation PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)
target_link_libraries(starstudio_translation PUBLIC Qt::Core)

add_library(starstudio_runtime STATIC
    runtime.cpp
    runtime.h
)
target_include_directories(starstudio_runtime PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)
target_link_libraries(starstudio_runtime PUBLIC Qt::Core starstudio_translation)

add_library(starstudio_astro STATIC
    astro.cpp
    astro.h
)
target_include_directories(starstudio_astro PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)
target_link_libraries(starstudio_astro PUBLIC Qt::Core starstudio_translation)

add_library(starstudio_capture STATIC
    capture.cpp
    capture.h
)
target_include_directories(starstudio_capture PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)
target_link_libraries(starstudio_capture PUBLIC Qt::Core starstudio_devices starstudio_translation)

add_library(starstudio_boundary_state STATIC
    boundary_state.cpp
    boundary_state.h
)
target_include_directories(starstudio_boundary_state PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)
target_link_libraries(starstudio_boundary_state PUBLIC Qt::Core starstudio_capture starstudio_devices)

add_library(starstudio_devices STATIC
    devices.cpp
    devices.h
)
target_include_directories(starstudio_devices PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)
target_link_libraries(starstudio_devices PUBLIC Qt::Core starstudio_astro starstudio_translation)

add_library(starstudio_settings STATIC
    settings.cpp
    settings.h
)
target_include_directories(starstudio_settings PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)
target_link_libraries(starstudio_settings PUBLIC Qt::Core starstudio_translation)

add_library(starstudio_feedback STATIC
    feedback.cpp
    feedback.h
)
target_include_directories(starstudio_feedback PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)
target_link_libraries(starstudio_feedback PUBLIC Qt::Widgets starstudio_runtime starstudio_translation)

add_library(starstudio_assets STATIC
    assets.cpp
    assets.h
)
target_include_directories(starstudio_assets PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)
target_link_libraries(starstudio_assets PUBLIC Qt::Core starstudio_runtime starstudio_translation)

add_library(starstudio_style STATIC
    style.cpp
    style.h
)
target_include_directories(starstudio_style PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)
target_link_libraries(starstudio_style PUBLIC Qt::Widgets)

add_library(starstudio_ui STATIC
    workspace.cpp
    workspace.h
)
target_include_directories(starstudio_ui PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)
target_link_libraries(starstudio_ui PUBLIC Qt::Widgets starstudio_assets starstudio_astro starstudio_capture starstudio_devices starstudio_feedback starstudio_settings starstudio_style starstudio_translation)

add_library(starstudio_shell STATIC
    shellwindow.cpp
    shellwindow.h
)
target_include_directories(starstudio_shell PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)
target_link_libraries(starstudio_shell PUBLIC Qt::Widgets starstudio_runtime starstudio_ui)

add_executable(starstudio main.cpp)
target_link_libraries(starstudio starstudio_runtime starstudio_shell starstudio_style)
