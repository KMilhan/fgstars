SET(KSTARS_UI_TESTS_SRC
    kstars_ui_tests.cpp
    kstars_ui_tests.h
    test_kstars_startup.cpp
    test_kstars_startup.h)

include_directories(${CFITSIO_INCLUDE_DIR})

ECM_ADD_APP_ICON(KSTARS_UI_TESTS_SRC ICONS
        ../../kstars/icons/16-apps-kstars.png
        ../../kstars/icons/32-apps-kstars.png
        ../../kstars/icons/48-apps-kstars.png
        ../../kstars/icons/64-apps-kstars.png
        ../../kstars/icons/128-apps-kstars.png
        )

QT6_ADD_RESOURCES(KSTARS_UI_TESTS_SRC ../../kstars/data/kstars.qrc)

ecm_qt_declare_logging_category(KSTARS_UI_TESTS_SRC HEADER test_ekos_debug.h IDENTIFIER KSTARS_EKOS_TEST CATEGORY_NAME org.kde.kstars.ekos.test)

IF (INDI_FOUND)

INCLUDE_DIRECTORIES(${INDI_INCLUDE_DIR})
if(TARGET kstars_indi_test_runtime)
    add_compile_definitions(
        KSTARS_TEST_VENDORED_INDI_SERVER="${KSTARS_VENDORED_INDI_SERVER}"
        KSTARS_TEST_VENDORED_INDI_DRIVERS_DIR="${KSTARS_VENDORED_INDI_PREFIX}/share/indi"
    )
    set(KSTARS_UI_TEST_ENVIRONMENT
        "KSTARS_TEST_INDI_SERVER=${KSTARS_VENDORED_INDI_SERVER};KSTARS_TEST_INDI_DRIVERS_DIR=${KSTARS_VENDORED_INDI_PREFIX}/share/indi"
    )
endif()
set(KSTARS_UI_DISPLAY_ENVIRONMENT
    "QT_QPA_PLATFORM=xcb;GDK_BACKEND=x11;XDG_SESSION_TYPE=x11"
)
if(KSTARS_UI_TEST_ENVIRONMENT)
    set(KSTARS_UI_TEST_RUNTIME_ENVIRONMENT
        "${KSTARS_UI_DISPLAY_ENVIRONMENT};${KSTARS_UI_TEST_ENVIRONMENT}"
    )
else()
    set(KSTARS_UI_TEST_RUNTIME_ENVIRONMENT
        "${KSTARS_UI_DISPLAY_ENVIRONMENT}"
    )
endif()
SET(KSTARS_UI_EKOS_SRC ${KSTARS_UI_TESTS_SRC})
SET(KSTARS_UI_EKOS_LIBS ${TEST_LIBRARIES} ${CFITSIO_LIBRARIES} ${INDI_CLIENT_LIBRARIES} ${NOVA_LIBRARIES} z)

SET(KSTARS_UI_MOCK_SRC mockmodules.cpp)
qt6_add_dbus_adaptor(KSTARS_UI_MOCK_SRC org.kde.mockkstars.MockEkos.MockFocus.xml mockmodules.h Ekos::MockFocus)
qt6_add_dbus_adaptor(KSTARS_UI_MOCK_SRC org.kde.mockkstars.MockEkos.MockMount.xml mockmodules.h Ekos::MockMount)
qt6_add_dbus_adaptor(KSTARS_UI_MOCK_SRC org.kde.mockkstars.MockEkos.MockCapture.xml mockmodules.h Ekos::MockCapture)
qt6_add_dbus_adaptor(KSTARS_UI_MOCK_SRC org.kde.mockkstars.MockEkos.MockAlign.xml mockmodules.h Ekos::MockAlign)
qt6_add_dbus_adaptor(KSTARS_UI_MOCK_SRC org.kde.mockkstars.MockEkos.MockGuide.xml mockmodules.h Ekos::MockGuide)
qt6_add_dbus_adaptor(KSTARS_UI_MOCK_SRC org.kde.mockkstars.MockEkos.xml mockmodules.h Ekos::MockEkos)

# FIXME: this particular test crashes when done on the EGLFS platform
# Disabling until we find the reason, other tests do cover this scenario

# ADD_EXECUTABLE(test_ekos ${KSTARS_UI_EKOS_SRC} test_ekos.cpp)
# TARGET_LINK_LIBRARIES(test_ekos ${KSTARS_UI_EKOS_LIBS})
# ADD_TEST(NAME TestEkosProfiles COMMAND test_ekos)
# SET_TESTS_PROPERTIES( TestEkosProfiles PROPERTIES LABELS "stable;ui")

ADD_EXECUTABLE(test_ekos_wizard ${KSTARS_UI_TESTS_SRC} test_ekos_wizard.cpp test_ekos_wizard.h)
TARGET_LINK_LIBRARIES(test_ekos_wizard ${KSTARS_UI_EKOS_LIBS})
ADD_TEST(NAME TestEkosWizard COMMAND test_ekos_wizard)
set_tests_properties(TestEkosWizard PROPERTIES ENVIRONMENT "${KSTARS_UI_TEST_RUNTIME_ENVIRONMENT}")
if(TARGET kstars_indi_test_runtime)
    add_dependencies(test_ekos_wizard kstars_indi_test_runtime)
endif()

ADD_EXECUTABLE(test_headless_ux_screenshot ${KSTARS_UI_EKOS_SRC} test_headless_ux_screenshot.cpp test_headless_ux_screenshot.h)
TARGET_LINK_LIBRARIES(test_headless_ux_screenshot ${KSTARS_UI_EKOS_LIBS})
ADD_TEST(NAME TestHeadlessUxScreenshot COMMAND test_headless_ux_screenshot)
set_tests_properties(TestHeadlessUxScreenshot PROPERTIES ENVIRONMENT "${KSTARS_UI_TEST_RUNTIME_ENVIRONMENT}")
if(TARGET kstars_indi_test_runtime)
    add_dependencies(test_headless_ux_screenshot kstars_indi_test_runtime)
endif()


ADD_EXECUTABLE(test_ekos_simulator ${KSTARS_UI_EKOS_SRC} test_ekos_simulator.cpp test_ekos_simulator.h)
TARGET_LINK_LIBRARIES(test_ekos_simulator ${KSTARS_UI_EKOS_LIBS})
ADD_TEST(NAME TestEkosSimulator COMMAND test_ekos_simulator)
set_tests_properties(TestEkosSimulator PROPERTIES ENVIRONMENT "${KSTARS_UI_TEST_RUNTIME_ENVIRONMENT}")
if(TARGET kstars_indi_test_runtime)
    add_dependencies(test_ekos_simulator kstars_indi_test_runtime)
endif()
# SET_TESTS_PROPERTIES( TestEkosSimulator PROPERTIES LABELS "stable;ui")

ADD_EXECUTABLE(test_ekos_focus ${KSTARS_UI_EKOS_SRC} test_ekos_focus.cpp test_ekos_focus.h test_ekos_helper.cpp test_ekos_helper.h)
TARGET_LINK_LIBRARIES(test_ekos_focus ${KSTARS_UI_EKOS_LIBS})
ADD_TEST(NAME TestEkosFocus COMMAND test_ekos_focus)
set_tests_properties(TestEkosFocus PROPERTIES ENVIRONMENT "${KSTARS_UI_TEST_RUNTIME_ENVIRONMENT}")
if(TARGET kstars_indi_test_runtime)
    add_dependencies(test_ekos_focus kstars_indi_test_runtime)
endif()
# SET_TESTS_PROPERTIES( TestEkosFocus PROPERTIES LABELS "stable;ui")

ADD_EXECUTABLE(test_ekos_capture ${KSTARS_UI_EKOS_SRC} test_ekos_helper.cpp test_ekos_helper.h test_ekos_capture_helper.cpp test_ekos_capture.cpp test_ekos_capture.h)
TARGET_LINK_LIBRARIES(test_ekos_capture ${KSTARS_UI_EKOS_LIBS})
ADD_TEST(NAME TestEkosCapture COMMAND test_ekos_capture)
SET_TESTS_PROPERTIES( TestEkosCapture PROPERTIES LABELS "stable;ui" TIMEOUT 600)
ADD_TEST(
    NAME TestEkosWorkspaceCapture
    COMMAND test_ekos_capture
            testEmbeddedWorkspaceHost
            testWorkspacePrioritySurvivesResize
            testPersistentWorkspaceAcrossTabs
            testDetachedViewerFallbackFromWorkspaceHistory
            testWorkspaceSessionTracksCaptureState
            testWorkspaceShowsGuideTrackingContext
)
SET_TESTS_PROPERTIES(TestEkosWorkspaceCapture PROPERTIES LABELS "stable;ui" TIMEOUT 600)
set_tests_properties(TestEkosCapture PROPERTIES ENVIRONMENT "${KSTARS_UI_TEST_RUNTIME_ENVIRONMENT}")
set_tests_properties(TestEkosWorkspaceCapture PROPERTIES ENVIRONMENT "${KSTARS_UI_TEST_RUNTIME_ENVIRONMENT}")
if(TARGET kstars_indi_test_runtime)
    add_dependencies(test_ekos_capture kstars_indi_test_runtime)
endif()

ADD_EXECUTABLE(test_starstudio_smoke ${KSTARS_UI_EKOS_SRC} test_starstudio_smoke.cpp test_starstudio_smoke.h)
TARGET_LINK_LIBRARIES(test_starstudio_smoke ${KSTARS_UI_EKOS_LIBS})
ADD_TEST(NAME TestStarStudioSmoke COMMAND test_starstudio_smoke)
SET_TESTS_PROPERTIES(TestStarStudioSmoke PROPERTIES LABELS "star-studio;smoke;ui;ux" TIMEOUT 300 RESOURCE_LOCK "kstars-ui")
set_tests_properties(TestStarStudioSmoke PROPERTIES ENVIRONMENT "${KSTARS_UI_TEST_RUNTIME_ENVIRONMENT}")
if(TARGET kstars_indi_test_runtime)
    add_dependencies(test_starstudio_smoke kstars_indi_test_runtime)
endif()

ADD_EXECUTABLE(test_starstudio_targetfinder ${KSTARS_UI_EKOS_SRC} test_ekos_helper.cpp test_ekos_helper.h test_starstudio_targetfinder.cpp test_starstudio_targetfinder.h)
TARGET_LINK_LIBRARIES(test_starstudio_targetfinder ${KSTARS_UI_EKOS_LIBS})
ADD_TEST(
    NAME TestStarStudioTargetFinderJourney
    COMMAND test_starstudio_targetfinder
            testTargetFinderSelectsImagingTarget
)
ADD_TEST(
    NAME TestStarStudioCenterTargetJourney
    COMMAND test_starstudio_targetfinder
            testCenterTargetStartsFromCaptureContext
)
ADD_TEST(
    NAME TestStarStudioShellJourney
    COMMAND test_starstudio_targetfinder
            testShellKeepsImageWorkspacePrimary
)
ADD_TEST(
    NAME TestStarStudioDevelopmentScreenshots
    COMMAND test_starstudio_targetfinder
            testCaptureDevelopmentScreenshots
)
ADD_TEST(
    NAME TestStarStudioEssentialSimulator
    COMMAND test_starstudio_targetfinder
            testEssentialSimulatorControlsRespond
)
ADD_TEST(
    NAME TestStarStudioEssentialSimulatorCombinations
    COMMAND test_starstudio_targetfinder
            testEssentialSimulatorAllCombinations
)
ADD_TEST(
    NAME TestStarStudioFailureStates
    COMMAND test_starstudio_targetfinder
            testCenterTargetRequiresSelectedTarget
)
ADD_TEST(
    NAME TestStarStudioTargetVisibilityFailure
    COMMAND test_starstudio_targetfinder
            testCenterTargetRejectsTargetBelowHorizon
)
SET_TESTS_PROPERTIES(TestStarStudioTargetFinderJourney PROPERTIES LABELS "star-studio;e2e;ui" TIMEOUT 300 RESOURCE_LOCK "kstars-ui")
SET_TESTS_PROPERTIES(TestStarStudioCenterTargetJourney PROPERTIES LABELS "star-studio;e2e;ui" TIMEOUT 300 RESOURCE_LOCK "kstars-ui")
SET_TESTS_PROPERTIES(TestStarStudioShellJourney PROPERTIES LABELS "star-studio;smoke;ui;ux" TIMEOUT 300 RESOURCE_LOCK "kstars-ui")
SET_TESTS_PROPERTIES(TestStarStudioDevelopmentScreenshots PROPERTIES LABELS "star-studio;screenshot;ui;ux" TIMEOUT 300 RESOURCE_LOCK "kstars-ui")
SET_TESTS_PROPERTIES(TestStarStudioEssentialSimulator PROPERTIES LABELS "star-studio;smoke;ui;simulator" TIMEOUT 300 RESOURCE_LOCK "kstars-ui")
SET_TESTS_PROPERTIES(TestStarStudioEssentialSimulatorCombinations PROPERTIES LABELS "star-studio;e2e;ui;simulator" TIMEOUT 300 RESOURCE_LOCK "kstars-ui")
SET_TESTS_PROPERTIES(TestStarStudioFailureStates PROPERTIES LABELS "star-studio;failure;ui;ux" TIMEOUT 300 RESOURCE_LOCK "kstars-ui")
SET_TESTS_PROPERTIES(TestStarStudioTargetVisibilityFailure PROPERTIES LABELS "star-studio;e2e;failure;ui" TIMEOUT 300 RESOURCE_LOCK "kstars-ui")
set_tests_properties(TestStarStudioTargetFinderJourney PROPERTIES ENVIRONMENT "${KSTARS_UI_TEST_RUNTIME_ENVIRONMENT}")
set_tests_properties(TestStarStudioCenterTargetJourney PROPERTIES ENVIRONMENT "${KSTARS_UI_TEST_RUNTIME_ENVIRONMENT}")
set_tests_properties(TestStarStudioShellJourney PROPERTIES ENVIRONMENT "${KSTARS_UI_TEST_RUNTIME_ENVIRONMENT}")
set_tests_properties(TestStarStudioDevelopmentScreenshots PROPERTIES ENVIRONMENT "${KSTARS_UI_TEST_RUNTIME_ENVIRONMENT}")
set_tests_properties(TestStarStudioEssentialSimulator PROPERTIES ENVIRONMENT "${KSTARS_UI_TEST_RUNTIME_ENVIRONMENT}")
set_tests_properties(TestStarStudioEssentialSimulatorCombinations PROPERTIES ENVIRONMENT "${KSTARS_UI_TEST_RUNTIME_ENVIRONMENT}")
set_tests_properties(TestStarStudioFailureStates PROPERTIES ENVIRONMENT "${KSTARS_UI_TEST_RUNTIME_ENVIRONMENT}")
set_tests_properties(TestStarStudioTargetVisibilityFailure PROPERTIES ENVIRONMENT "${KSTARS_UI_TEST_RUNTIME_ENVIRONMENT}")
if(TARGET kstars_indi_test_runtime)
    add_dependencies(test_starstudio_targetfinder kstars_indi_test_runtime)
endif()

ADD_EXECUTABLE(test_ekos_filterwheel ${KSTARS_UI_EKOS_SRC} test_ekos_filterwheel.cpp test_ekos_filterwheel.h test_ekos_helper.cpp test_ekos_helper.h)
TARGET_LINK_LIBRARIES(test_ekos_filterwheel ${KSTARS_UI_EKOS_LIBS})
ADD_TEST(NAME TestEkosFilterWheel COMMAND test_ekos_filterwheel)
set_tests_properties(TestEkosFilterWheel PROPERTIES ENVIRONMENT "${KSTARS_UI_TEST_RUNTIME_ENVIRONMENT}")
if(TARGET kstars_indi_test_runtime)
    add_dependencies(test_ekos_filterwheel kstars_indi_test_runtime)
endif()

ADD_EXECUTABLE(test_ekos_capture_count ${KSTARS_UI_EKOS_SRC} test_ekos_helper.cpp test_ekos_helper.h test_ekos_capture_helper.cpp test_ekos_capture_count.cpp test_ekos_capture_count.h)
TARGET_LINK_LIBRARIES(test_ekos_capture_count ${KSTARS_UI_EKOS_LIBS})
# Exculded as this is flakey: December 8, 2022
#ADD_TEST(NAME TestEkosCaptureCount COMMAND test_ekos_capture_count)
#SET_TESTS_PROPERTIES( TestEkosCaptureCount PROPERTIES LABELS "stable;ui" TIMEOUT 1200 )

ADD_EXECUTABLE(test_ekos_capture_workflow ${KSTARS_UI_EKOS_SRC} test_ekos_helper.cpp test_ekos_helper.h test_ekos_capture_helper.cpp test_ekos_capture_workflow.cpp test_ekos_capture_workflow.h)
TARGET_LINK_LIBRARIES(test_ekos_capture_workflow ${KSTARS_UI_EKOS_LIBS})
ADD_TEST(NAME TestEkosCaptureWorkflow COMMAND test_ekos_capture_workflow)
# The refocus workflow suite still segfaults intermittently under the Qt6/xcb CI stack.
# Keep it available for local and targeted debugging, but do not advertise it as stable.
SET_TESTS_PROPERTIES(TestEkosCaptureWorkflow PROPERTIES LABELS "unstable;ui" TIMEOUT 600 RESOURCE_LOCK "kstars-ui")
set_tests_properties(TestEkosCaptureWorkflow PROPERTIES ENVIRONMENT "${KSTARS_UI_TEST_RUNTIME_ENVIRONMENT}")
if(TARGET kstars_indi_test_runtime)
    add_dependencies(test_ekos_capture_workflow kstars_indi_test_runtime)
endif()

ADD_EXECUTABLE(test_ekos_align ${KSTARS_UI_EKOS_SRC} test_ekos_helper.cpp test_ekos_helper.h test_ekos_capture_helper.cpp test_ekos_scheduler_helper.cpp test_ekos_align.cpp test_ekos_align.h)
TARGET_LINK_LIBRARIES(test_ekos_align ${KSTARS_UI_EKOS_LIBS})
ADD_CUSTOM_COMMAND( TARGET test_ekos_align POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy
            ${CMAKE_CURRENT_SOURCE_DIR}/Kocab.fits
            ${CMAKE_CURRENT_BINARY_DIR}/Kocab.fits)
ADD_TEST(
    NAME TestEkosWorkspaceAlign
    COMMAND test_ekos_align
            testWorkspaceShowsAlignAnnotations
            testWorkspaceKeepsAlignOverlaysManageable
)
SET_TESTS_PROPERTIES(TestEkosWorkspaceAlign PROPERTIES LABELS "stable;ui" TIMEOUT 600)
set_tests_properties(TestEkosWorkspaceAlign PROPERTIES ENVIRONMENT "${KSTARS_UI_TEST_RUNTIME_ENVIRONMENT}")

# excluded to avoid CI timelimit failure
# ADD_TEST(NAME TestEkosAlign COMMAND test_ekos_align)
# SET_TESTS_PROPERTIES( TestEkosAlign PROPERTIES LABELS "unstable;ui" TIMEOUT 600 )

ADD_EXECUTABLE(test_ekos_meridianflip ${KSTARS_UI_EKOS_SRC} test_ekos_helper.cpp test_ekos_helper.h test_ekos_capture_helper.cpp test_ekos_meridianflip_base.cpp test_ekos_meridianflip_base.h test_ekos_meridianflip.cpp test_ekos_meridianflip.h)
TARGET_LINK_LIBRARIES(test_ekos_meridianflip ${KSTARS_UI_EKOS_LIBS})
# excluded to avoid CI timelimit failure
# ADD_TEST(NAME TestEkosMeridianFlip COMMAND test_ekos_meridianflip)
# SET_TESTS_PROPERTIES( TestEkosMeridianFlip PROPERTIES LABELS "astrometry;ui" )
ADD_CUSTOM_COMMAND( TARGET test_ekos_meridianflip POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy
            ${CMAKE_CURRENT_SOURCE_DIR}/phd2_Simulators_mf.PHDGuidingV2
            ${CMAKE_CURRENT_BINARY_DIR}/.PHDGuidingV2_mf)

ADD_EXECUTABLE(test_ekos_meridianflip_specials ${KSTARS_UI_EKOS_SRC} test_ekos_helper.cpp test_ekos_helper.h test_ekos_capture_helper.cpp test_ekos_meridianflip_base.cpp test_ekos_meridianflip_base.h test_ekos_meridianflip_specials.cpp test_ekos_meridianflip_specials.h)
TARGET_LINK_LIBRARIES(test_ekos_meridianflip_specials ${KSTARS_UI_EKOS_LIBS})
ADD_CUSTOM_COMMAND( TARGET test_ekos_meridianflip_specials POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy
            ${CMAKE_CURRENT_SOURCE_DIR}/phd2_Simulators_mf.PHDGuidingV2
            ${CMAKE_CURRENT_BINARY_DIR}/.PHDGuidingV2_mf)
# excluded to avoid CI timelimit failure
# ADD_TEST(NAME TestEkosMeridianFlipSpecials COMMAND test_ekos_meridianflip_specials)
# SET_TESTS_PROPERTIES( TestEkosMeridianFlipSpecials PROPERTIES LABELS "unstable;ui" TIMEOUT 600 )

ADD_EXECUTABLE( test_ekos_meridianflipstate ${KSTARS_UI_EKOS_SRC} test_ekos_helper.cpp test_ekos_helper.h test_ekos_meridianflipstate.cpp test_ekos_meridianflipstate.h)
TARGET_LINK_LIBRARIES( test_ekos_meridianflipstate ${TEST_LIBRARIES})
ADD_TEST( NAME TestEkosMeridianFlipState COMMAND test_ekos_meridianflipstate )
SET_TESTS_PROPERTIES( TestEkosMeridianFlipState PROPERTIES LABELS "stable;ui" TIMEOUT 120 )
set_tests_properties(TestEkosMeridianFlipState PROPERTIES ENVIRONMENT "${KSTARS_UI_TEST_RUNTIME_ENVIRONMENT}")
if(TARGET kstars_indi_test_runtime)
    add_dependencies(test_ekos_meridianflipstate kstars_indi_test_runtime)
endif()

ADD_EXECUTABLE(test_ekos_scheduler ${KSTARS_UI_EKOS_SRC} test_ekos_scheduler.cpp test_ekos_scheduler.h)
TARGET_LINK_LIBRARIES(test_ekos_scheduler ${KSTARS_UI_EKOS_LIBS})
ADD_CUSTOM_COMMAND( TARGET test_ekos_scheduler POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy
            ${CMAKE_CURRENT_SOURCE_DIR}/../ekos/scheduler/1x1s_Lum.esq
            ${CMAKE_CURRENT_BINARY_DIR}/1x1s_Lum.esq)
ADD_CUSTOM_COMMAND( TARGET test_ekos_scheduler POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy
            ${CMAKE_CURRENT_SOURCE_DIR}/../ekos/scheduler/1x1s_RGBLumRGB.esq
            ${CMAKE_CURRENT_BINARY_DIR}/1x1s_RGBLumRGB.esq)
ADD_TEST(NAME TestEkosScheduler COMMAND test_ekos_scheduler)
SET_TESTS_PROPERTIES( TestEkosScheduler PROPERTIES LABELS "stable;ui" TIMEOUT 600 )
set_tests_properties(TestEkosScheduler PROPERTIES ENVIRONMENT "${KSTARS_UI_TEST_RUNTIME_ENVIRONMENT}")
if(TARGET kstars_indi_test_runtime)
    add_dependencies(test_ekos_scheduler kstars_indi_test_runtime)
endif()

ADD_EXECUTABLE(test_ekos_scheduler_ops ${KSTARS_UI_EKOS_SRC} ${KSTARS_UI_MOCK_SRC} mockmodules.h test_ekos_helper.cpp test_ekos_helper.h test_ekos_scheduler_helper.cpp test_ekos_scheduler_ops.cpp test_ekos_scheduler_ops.h)
TARGET_LINK_LIBRARIES(test_ekos_scheduler_ops ${KSTARS_UI_EKOS_LIBS})
ADD_CUSTOM_COMMAND( TARGET test_ekos_scheduler_ops POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy
            ${CMAKE_CURRENT_SOURCE_DIR}/org.kde.mockkstars.MockEkos.xml
            ${CMAKE_CURRENT_SOURCE_DIR}/org.kde.mockkstars.MockEkos.MockAlign.xml
            ${CMAKE_CURRENT_SOURCE_DIR}/org.kde.mockkstars.MockEkos.MockCapture.xml
            ${CMAKE_CURRENT_SOURCE_DIR}/org.kde.mockkstars.MockEkos.MockFocus.xml
            ${CMAKE_CURRENT_SOURCE_DIR}/org.kde.mockkstars.MockEkos.MockGuide.xml
            ${CMAKE_CURRENT_SOURCE_DIR}/org.kde.mockkstars.MockEkos.MockMount.xml
            ${CMAKE_CURRENT_SOURCE_DIR}/Messier-1-40-alt0.esl
            ${CMAKE_CURRENT_SOURCE_DIR}/Messier-1-40-alt30.esl
            ${CMAKE_CURRENT_SOURCE_DIR}/Messier-1-40.esq
            ${CMAKE_CURRENT_BINARY_DIR})

ADD_TEST(NAME TestEkosSchedulerOps COMMAND test_ekos_scheduler_ops)
SET_TESTS_PROPERTIES(
    TestEkosSchedulerOps
    PROPERTIES
        LABELS "stable;ui"
        TIMEOUT 1200
        ENVIRONMENT "QTEST_FUNCTION_TIMEOUT=1200000;${KSTARS_UI_TEST_RUNTIME_ENVIRONMENT}"
)
if(TARGET kstars_indi_test_runtime)
    add_dependencies(test_ekos_scheduler_ops kstars_indi_test_runtime)
endif()

ADD_EXECUTABLE(test_artificial_horizon ${KSTARS_UI_EKOS_SRC} test_artificial_horizon.cpp test_artificial_horizon.h)
TARGET_LINK_LIBRARIES(test_artificial_horizon ${KSTARS_UI_EKOS_LIBS})
ADD_TEST(NAME TestArtificialHorizon COMMAND test_artificial_horizon)
SET_TESTS_PROPERTIES( TestArtificialHorizon PROPERTIES LABELS "stable;ui" TIMEOUT 600 )
set_tests_properties(TestArtificialHorizon PROPERTIES ENVIRONMENT "${KSTARS_UI_TEST_RUNTIME_ENVIRONMENT}")
if(TARGET kstars_indi_test_runtime)
    add_dependencies(test_artificial_horizon kstars_indi_test_runtime)
endif()

# JM 2021-10.16 PHD2 test often fails in CI so it is excluded now until it is fixed.
#ADD_EXECUTABLE(test_ekos_guide ${KSTARS_UI_EKOS_SRC} test_ekos_guide.cpp)
#TARGET_LINK_LIBRARIES(test_ekos_guide ${KSTARS_UI_EKOS_LIBS})
#ADD_CUSTOM_COMMAND( TARGET test_ekos_guide POST_BUILD
    #COMMAND ${CMAKE_COMMAND} -E copy
            #${CMAKE_CURRENT_SOURCE_DIR}/phd2_Simulators.PHDGuidingV2
            #${CMAKE_CURRENT_BINARY_DIR}/.PHDGuidingV2)
#ADD_TEST(NAME TestEkosGuide COMMAND test_ekos_guide)
#SET_TESTS_PROPERTIES( TestEkosGuide PROPERTIES LABELS "unstable;ui" TIMEOUT 600 )

ADD_EXECUTABLE(test_ekos_mount ${KSTARS_UI_EKOS_SRC} test_ekos_mount.cpp test_ekos_mount.h)
TARGET_LINK_LIBRARIES(test_ekos_mount ${KSTARS_UI_EKOS_LIBS})
ADD_TEST(NAME TestEkosMount COMMAND test_ekos_mount)
SET_TESTS_PROPERTIES( TestEkosMount PROPERTIES LABELS "no-xvfb;ui" TIMEOUT 600 )
set_tests_properties(TestEkosMount PROPERTIES ENVIRONMENT "${KSTARS_UI_TEST_RUNTIME_ENVIRONMENT}")
if(TARGET kstars_indi_test_runtime)
    add_dependencies(test_ekos_mount kstars_indi_test_runtime)
endif()

ADD_EXECUTABLE(test_catalog_download ${KSTARS_UI_EKOS_SRC} test_catalog_download.cpp test_catalog_download.h)
TARGET_LINK_LIBRARIES(test_catalog_download ${KSTARS_UI_EKOS_LIBS})
ADD_TEST(NAME TestCatalogDownload COMMAND test_catalog_download)
SET_TESTS_PROPERTIES( TestCatalogDownload PROPERTIES
    LABELS "stable;ui"
    TIMEOUT 600
    ENVIRONMENT "QTEST_FUNCTION_TIMEOUT=600000;${KSTARS_UI_TEST_RUNTIME_ENVIRONMENT}"
)
if(TARGET kstars_indi_test_runtime)
    add_dependencies(test_catalog_download kstars_indi_test_runtime)
endif()

# These UI tests share global resources (KStars instance, INDI simulators, DBus services) and are not safe to run in parallel.
set_tests_properties(
    TestEkosSimulator
    TestEkosFocus
    TestEkosCapture
    TestEkosWorkspaceCapture
    TestEkosWorkspaceAlign
    TestEkosFilterWheel
    TestEkosMeridianFlipState
    TestEkosScheduler
    TestEkosSchedulerOps
    TestArtificialHorizon
    TestEkosMount
    TestCatalogDownload
    PROPERTIES RESOURCE_LOCK kstars-ui
)

ELSE ()

# JM 2010-10-15: Disable this test due to issues in CI
#ADD_EXECUTABLE(test_kstars_ui ${KSTARS_UI_TESTS_SRC})
#TARGET_LINK_LIBRARIES(test_kstars_ui ${TEST_LIBRARIES})
#ADD_TEST(NAME TestKstarsUI COMMAND test_kstars_ui)

ENDIF ()
