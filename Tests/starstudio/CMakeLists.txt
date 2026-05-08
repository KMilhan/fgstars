add_executable(test_starstudio_product test_starstudio_product.cpp)
target_link_libraries(test_starstudio_product Qt6::Test starstudio_assets starstudio_astro starstudio_boundary_state starstudio_capture starstudio_devices starstudio_feedback starstudio_runtime starstudio_settings starstudio_shell starstudio_style)

add_test(NAME TestStarStudioProductBoundary COMMAND test_starstudio_product)
add_test(NAME StarStudioSettings COMMAND test_starstudio_product settingsPersistAcrossTwoLaunches)
add_test(NAME StarStudioFeedback COMMAND test_starstudio_product feedbackUsesStarStudioLanguage)
add_test(NAME StarStudioAssets COMMAND test_starstudio_product catalogRuntimeManagerKeepsDownloadsOutOfFirstLaunch)
add_test(NAME StarStudioCoreSplit COMMAND test_starstudio_product coreModelsStayStarStudioOwned)
add_test(NAME StarStudioDevices COMMAND test_starstudio_product deviceModelKeepsPerDeviceActivation)
add_test(NAME StarStudioCaptureBoundary COMMAND test_starstudio_product captureModelUsesDeviceBoundary)
add_test(NAME StarStudioProcessBoundaryContract COMMAND test_starstudio_product serializesDeviceAndCaptureStateAcrossProcessBoundary)
add_test(NAME StarStudioDeviceBoundaryIncludes
    COMMAND bash "${CMAKE_SOURCE_DIR}/tools/eval_starstudio_device_boundary.sh" "${CMAKE_SOURCE_DIR}"
)
add_test(NAME StarStudioCaptureBoundaryIncludes
    COMMAND bash "${CMAKE_SOURCE_DIR}/tools/eval_starstudio_capture_boundary.sh" "${CMAKE_SOURCE_DIR}"
)
add_test(NAME StarStudioProcessBoundaryContractIncludes
    COMMAND bash "${CMAKE_SOURCE_DIR}/tools/eval_starstudio_process_boundary_contract.sh" "${CMAKE_SOURCE_DIR}"
)
set_tests_properties(TestStarStudioProductBoundary PROPERTIES
    LABELS "star-studio;product;ui;ux"
    TIMEOUT 120
    RESOURCE_LOCK "kstars-ui"
    WORKING_DIRECTORY "${CMAKE_BINARY_DIR}"
    ENVIRONMENT "QT_QPA_PLATFORM=xcb;GDK_BACKEND=x11;XDG_SESSION_TYPE=x11"
)
set_tests_properties(StarStudioSettings PROPERTIES
    LABELS "star-studio;settings"
    TIMEOUT 120
)
set_tests_properties(StarStudioFeedback PROPERTIES
    LABELS "star-studio;feedback;ui;ux"
    TIMEOUT 120
    ENVIRONMENT "QT_QPA_PLATFORM=xcb;GDK_BACKEND=x11;XDG_SESSION_TYPE=x11"
)
set_tests_properties(StarStudioAssets PROPERTIES
    LABELS "star-studio;assets"
    TIMEOUT 120
)
set_tests_properties(StarStudioCoreSplit PROPERTIES
    LABELS "star-studio;core"
    TIMEOUT 120
)
set_tests_properties(StarStudioDevices PROPERTIES
    LABELS "star-studio;devices"
    TIMEOUT 120
)
set_tests_properties(StarStudioCaptureBoundary PROPERTIES
    LABELS "star-studio;capture"
    TIMEOUT 120
)
set_tests_properties(StarStudioProcessBoundaryContract PROPERTIES
    LABELS "star-studio;process;boundary"
    TIMEOUT 120
)
set_tests_properties(StarStudioDeviceBoundaryIncludes PROPERTIES
    LABELS "star-studio;devices;boundary"
    TIMEOUT 120
)
set_tests_properties(StarStudioCaptureBoundaryIncludes PROPERTIES
    LABELS "star-studio;capture;boundary"
    TIMEOUT 120
)
set_tests_properties(StarStudioProcessBoundaryContractIncludes PROPERTIES
    LABELS "star-studio;process;boundary"
    TIMEOUT 120
)
