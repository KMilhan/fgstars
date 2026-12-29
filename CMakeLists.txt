cmake_minimum_required (VERSION 3.16.0 FATAL_ERROR)

PROJECT(kstars
        VERSION 3.8.7
        DESCRIPTION "A capture-first astrophotography workspace"
        HOMEPAGE_URL "https://git.milhan.link/star-studio/star-studio"
        LANGUAGES CXX C)

set (KStars_VERSION_MAJOR ${kstars_VERSION_MAJOR})
set (KStars_VERSION_MINOR ${kstars_VERSION_MINOR})
set (KStars_VERSION_REVISION ${kstars_VERSION_PATCH})
set (KSTARS_BUILD_RELEASE "Beta")
set (CMAKE_CXX_STANDARD 26)
set (CMAKE_CXX_STANDARD_REQUIRED ON)
set (CMAKE_CXX_EXTENSIONS OFF)

if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    add_compile_options(
        $<$<COMPILE_LANGUAGE:CXX>:-include>
        $<$<COMPILE_LANGUAGE:CXX>:${CMAKE_SOURCE_DIR}/utils/qt_cxx26_saturation_compat.h>
    )
endif()

set(QT_MIN_VERSION 6.6.0)
set(KF6_MIN_VERSION 6.6.0)
set(QT_MAJOR_VERSION 6)

# Build KStars Lite with -DBUILD_KSTARS_LITE=ON
option(BUILD_KSTARS_LITE "Build KStars Lite" OFF)

# Build the Python bindings for the SkyMesh indexation
option(BUILD_PYKSTARS "Build SkyMesh Python Bindings" OFF)

# Enable Sentry crash reporting (desktop only)
if(NOT ANDROID AND NOT BUILD_KSTARS_LITE)
    option(ENABLE_SENTRY "Enable Sentry crash reporting" OFF)
else()
    set(ENABLE_SENTRY OFF)
endif()

# KStars Timestap build
string(TIMESTAMP KSTARS_BUILD_TS UTC)

# add EVERYTHING to the compile commands
if(CMAKE_EXPORT_COMPILE_COMMANDS)
  set(CMAKE_CXX_STANDARD_INCLUDE_DIRECTORIES
    ${CMAKE_CXX_IMPLICIT_INCLUDE_DIRECTORIES})
endif()

# Find includes in corresponding build directories
set(CMAKE_INCLUDE_CURRENT_DIR ON)
# Instruct CMake to run moc automatically when needed.
set(CMAKE_AUTOMOC ON)

# Large static archives are linked by many test targets in parallel. Generate
# the archive index as part of archive creation so dependents never observe an
# intermediate, unindexed archive while the build graph fan-outs.
if(UNIX AND NOT MSVC)
    set(CMAKE_C_ARCHIVE_CREATE "<CMAKE_AR> qcs <TARGET> <LINK_FLAGS> <OBJECTS>")
    set(CMAKE_CXX_ARCHIVE_CREATE "<CMAKE_AR> qcs <TARGET> <LINK_FLAGS> <OBJECTS>")
    set(CMAKE_C_ARCHIVE_FINISH "${CMAKE_COMMAND} -E true")
    set(CMAKE_CXX_ARCHIVE_FINISH "${CMAKE_COMMAND} -E true")
endif()

# Ccache support
IF (ANDROID OR UNIX OR APPLE)
    FIND_PROGRAM(CCACHE_FOUND ccache)
    SET(CCACHE_SUPPORT OFF CACHE BOOL "Enable ccache support")
    IF ((CCACHE_FOUND OR ANDROID) AND CCACHE_SUPPORT MATCHES ON)
        SET_PROPERTY(GLOBAL PROPERTY RULE_LAUNCH_COMPILE ccache)
        SET_PROPERTY(GLOBAL PROPERTY RULE_LAUNCH_LINK ccache)
    ENDIF ()
ENDIF ()

if(CMAKE_SYSTEM_NAME STREQUAL Android)
    add_definitions(-DANDROID -D__STDC_LIMIT_MACROS)
    set(ANDROID TRUE)
endif()

if("${CMAKE_TOOLCHAIN_FILE}" MATCHES "android.toolchain.cmake$")
    include(${CMAKE_BINARY_DIR}/kf6/kde/install/share/ECM/cmake/ECMConfig.cmake)
endif()

find_package(ECM ${KF6_MIN_VERSION} REQUIRED NO_MODULE)
set(CMAKE_MODULE_PATH ${ECM_MODULE_PATH})
set(CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake/modules" ${CMAKE_MODULE_PATH})

# N.B. The includes must be always before find_package(Qt6 ...)
include(ExternalProject)
include(ProcessorCount)
include(ECMInstallIcons)
include(ECMAddAppIcon)
include(ECMGenerateDBusServiceFile)
include(KDEInstallDirs6)
include(MacroBoolTo01)
include(ECMQtDeclareLoggingCategory)
include(KDECompilerSettings NO_POLICY_SCOPE)
include(KDECMakeSettings)
include(FeatureSummary)

# KStars and some required third-party headers still rely on a few legacy Qt
# conveniences. KDECompilerSettings enables opt-out macros for them, but that
# currently prevents this tree from compiling at all. Disable only the specific
# opt-outs that are known to break the build so the rest of the strict Qt checks
# remain enabled.
remove_definitions(
    -DQT_NO_KEYWORDS
    -DQT_NO_FOREACH
    -DQT_NO_CAST_FROM_ASCII
    -DQT_NO_CAST_FROM_BYTEARRAY
    -DQT_NO_NARROWING_CONVERSIONS_IN_CONNECT
)

if(BUILD_KSTARS_LITE)
    find_package(Qt6 ${QT_MIN_VERSION} REQUIRED COMPONENTS
        Gui
        Qml
        Quick
        QuickControls2
        Xml
        Svg
        Sql
        Network
        Positioning
        PositioningQuick
        Concurrent
        WebSockets
        Core5Compat
    )
else()
    find_package(Qt6 ${QT_MIN_VERSION} REQUIRED COMPONENTS
        Gui
        Qml
        Quick
        Xml
        Sql
        Svg
        SvgWidgets
        Network
        PrintSupport
        Concurrent
        WebSockets
        DBus
        Widgets
    )
endif()

# Load the frameworks we need
if(BUILD_KSTARS_LITE)
    # Find optional NotifyConfig for desktop notifications.
    find_package(KF6 ${KF6_MIN_VERSION} COMPONENTS NotifyConfig)
    MACRO_BOOL_TO_01(KF6NotifyConfig_FOUND HAVE_NOTIFYCONFIG)

    find_package(KF6 ${KF6_MIN_VERSION} REQUIRED COMPONENTS
        Config
        ConfigGui
        WidgetsAddons
        NewStuff
        I18n
        KIO
        XmlGui
        Plotting
        Notifications
    )
else()
    # Find optional NotifyConfig for desktop notifications.
    find_package(KF6 ${KF6_MIN_VERSION} COMPONENTS NotifyConfig)
    MACRO_BOOL_TO_01(KF6NotifyConfig_FOUND HAVE_NOTIFYCONFIG)

    find_package(KF6 ${KF6_MIN_VERSION} REQUIRED COMPONENTS
        Config
        ConfigWidgets
        Crash
        WidgetsAddons
        NewStuff
        I18n
        KIO
        XmlGui
        Plotting
        Notifications
    )

    # KDBusService (single-instance support) is only used on Linux and macOS. On Windows,
    # KStars::KStars() registers the org.kde.kstars service name itself.
    if(NOT WIN32)
        find_package(KF6 ${KF6_MIN_VERSION} REQUIRED COMPONENTS DBusAddons)
        set(HAVE_DBUSADDONS 1)
    endif()
endif()
set(KFX_VERSION ${KF6_VERSION})

## Eigen3 Library
option(KSTARS_USE_VENDORED_EIGEN
       "Use Eigen headers from third_party/eigen instead of resolving a system package" ON)
if(KSTARS_USE_VENDORED_EIGEN AND EXISTS "${CMAKE_SOURCE_DIR}/third_party/eigen/Eigen/Core")
    add_custom_target(kstars_vendored_eigen
        DEPENDS "${CMAKE_SOURCE_DIR}/third_party/eigen/Eigen/Core")
    add_library(kstars_vendored_eigen_interface INTERFACE)
    add_dependencies(kstars_vendored_eigen_interface kstars_vendored_eigen)
    target_include_directories(kstars_vendored_eigen_interface SYSTEM INTERFACE
        "${CMAKE_SOURCE_DIR}/third_party/eigen")
    add_library(Eigen3::Eigen ALIAS kstars_vendored_eigen_interface)
    set(Eigen3_FOUND TRUE)
else()
    find_package(Eigen3 REQUIRED CONFIG)
endif()

## CFITSIO Library
if(ANDROID)
    if("${CMAKE_TOOLCHAIN_FILE}" MATCHES "android.toolchain.cmake$")
        set(extra_cmake "-DM_LIB=-lm")
    endif()

    find_program(DOS2UNIX dos2unix)
    if (NOT DOS2UNIX)
        message(FATAL_ERROR "Could not find dos2unix")
    endif()

    externalproject_add(cfitsio SOURCE_DIR "${CMAKE_BINARY_DIR}/packaging/android/3rdparty/cfitsio"
        URL https://heasarc.gsfc.nasa.gov/FTP/software/fitsio/c/cfitsio3370.tar.gz
        PATCH_COMMAND bash -c "cd ${CMAKE_BINARY_DIR}/packaging/android/3rdparty/cfitsio && ${DOS2UNIX} ${CMAKE_BINARY_DIR}/packaging/android/3rdparty/cfitsio/CMakeLists.txt && patch -p1 < ${CMAKE_SOURCE_DIR}/packaging/android/3rdparty/cfitsio.patch"
        CMAKE_ARGS -DCMAKE_TOOLCHAIN_FILE=${CMAKE_TOOLCHAIN_FILE} -DBUILD_SHARED_LIBS=OFF -DCMAKE_BUILD_TYPE=${CMAKE_BUILD_TYPE} ${extra_cmake}
        BUILD_COMMAND make cfitsio
        BUILD_IN_SOURCE 1
        INSTALL_COMMAND "")

    set(CFITSIO_FOUND TRUE)
    set(CFITSIO_INCLUDE_DIR PUBLIC ${CMAKE_BINARY_DIR}/packaging/android/3rdparty/cfitsio)
    set(CFITSIO_LIBRARIES ${CMAKE_BINARY_DIR}/packaging/android/3rdparty/cfitsio/libcfitsio.a)
else()
    option(KSTARS_USE_VENDORED_CFITSIO
           "Build CFITSIO from third_party/cfitsio instead of resolving a system package" ON)
    if(KSTARS_USE_VENDORED_CFITSIO AND EXISTS "${CMAKE_SOURCE_DIR}/third_party/cfitsio/fitsio.h")
        get_cmake_property(KSTARS_CACHE_VARIABLES CACHE_VARIABLES)
        foreach(KSTARS_CACHE_VARIABLE ${KSTARS_CACHE_VARIABLES})
            if(KSTARS_CACHE_VARIABLE MATCHES "^(CFITSIO($|_)|CFitsio($|_)|PC_CFITSIO|pkgcfg_lib_PC_CFITSIO|FIND_PACKAGE_MESSAGE_DETAILS_CFitsio)")
                unset(${KSTARS_CACHE_VARIABLE} CACHE)
            endif()
        endforeach()
        set(KSTARS_PREVIOUS_BUILD_SHARED_LIBS ${BUILD_SHARED_LIBS})
        set(KSTARS_PREVIOUS_CFITSIO_USE_CURL ${USE_CURL})
        set(KSTARS_PREVIOUS_CFITSIO_TESTS ${TESTS})
        set(KSTARS_PREVIOUS_CFITSIO_UTILS ${UTILS})
        set(KSTARS_PREVIOUS_CFITSIO_ITERPROGS ${ITERPROGS})
        set(BUILD_SHARED_LIBS OFF)
        set(USE_CURL OFF)
        set(TESTS OFF)
        set(UTILS OFF)
        set(ITERPROGS OFF)
        add_subdirectory(third_party/cfitsio EXCLUDE_FROM_ALL)
        get_target_property(KSTARS_VENDORED_CFITSIO_SOURCES cfitsio SOURCES)
        list(REMOVE_ITEM KSTARS_VENDORED_CFITSIO_SOURCES
            f77_wrap1.c
            f77_wrap2.c
            f77_wrap3.c
            f77_wrap4.c)
        set_property(TARGET cfitsio PROPERTY SOURCES ${KSTARS_VENDORED_CFITSIO_SOURCES})
        set_property(TARGET cfitsio PROPERTY AUTOMOC OFF)
        set_property(TARGET cfitsio PROPERTY POSITION_INDEPENDENT_CODE ON)
        target_compile_definitions(cfitsio PRIVATE
            BYTEORDER=1234
            HAVE_BZIP2=0
            NOALLIGN=0
            _FILE_OFFSET_BITS=64)
        if(CMAKE_C_COMPILER_ID MATCHES "Clang|GNU")
            target_compile_options(cfitsio PRIVATE
                -Werror
                -Wno-discarded-qualifiers
                -Wno-format-truncation
                -Wno-implicit-fallthrough
                -Wno-sign-compare
                -Wno-stringop-truncation
                -Wno-unused-but-set-parameter
                -Wno-unused-but-set-variable
                -Wno-unused-function
                -Wno-unused-parameter
                -Wno-unused-value)
        endif()
        add_custom_target(kstars_vendored_cfitsio DEPENDS cfitsio)
        set(BUILD_SHARED_LIBS ${KSTARS_PREVIOUS_BUILD_SHARED_LIBS})
        set(USE_CURL ${KSTARS_PREVIOUS_CFITSIO_USE_CURL})
        set(TESTS ${KSTARS_PREVIOUS_CFITSIO_TESTS})
        set(UTILS ${KSTARS_PREVIOUS_CFITSIO_UTILS})
        set(ITERPROGS ${KSTARS_PREVIOUS_CFITSIO_ITERPROGS})
        set(CFITSIO_FOUND TRUE)
        set(CFITSIO_INCLUDE_DIR
            "${CMAKE_SOURCE_DIR}/third_party/cfitsio"
            "${CMAKE_BINARY_DIR}/third_party/cfitsio")
        set(CFITSIO_LIBRARIES cfitsio)
    else()
        if(BUILD_KSTARS_LITE)
            find_package(CFitsio REQUIRED)
        else()
            find_package(CFitsio)
        endif()
    endif()
endif()
MACRO_BOOL_TO_01(CFITSIO_FOUND HAVE_CFITSIO)
set_package_properties(CFitsio PROPERTIES DESCRIPTION "FITS IO Library" URL "https://heasarc.gsfc.nasa.gov/fitsio/fitsio.html" TYPE OPTIONAL PURPOSE "Support for the FITS (Flexible Image Transport System) data format in KStars.")

## cfitsio cURL dependency
if(CFITSIO_FOUND AND NOT TARGET cfitsio)
    find_package(CURL)
    if(CURL_FOUND)
        list(APPEND CFITSIO_LIBRARIES CURL::libcurl)
    endif()
endif()

## INDI Library
if (ANDROID)
    set(QT_ANDROID $ENV{QT_ANDROID})
    if("${CMAKE_TOOLCHAIN_FILE}" MATCHES "android.toolchain.cmake$")
        set(extra_cmake -DCMAKE_AR=${ANDROID_NDK}/toolchains/llvm/prebuilt/linux-x86_64/bin/llvm-ar)
    endif()
    externalproject_add(indi SOURCE_DIR "${CMAKE_BINARY_DIR}/packaging/android/indi"
        URL https://github.com/indilib/indi/archive/master.zip
        CONFIGURE_COMMAND cmake . -DCMAKE_TOOLCHAIN_FILE=${CMAKE_TOOLCHAIN_FILE} -DCMAKE_BUILD_TYPE=${CMAKE_BUILD_TYPE} \\
             -DINDI_BUILD_POSIX_CLIENT=OFF -DINDI_BUILD_SERVER=OFF -DINDI_BUILD_DRIVERS=OFF -DINDI_BUILD_UNITTESTS=OFF \\
             -DINDI_BUILD_DRIVERS=OFF -DINDI_BUILD_QT5_CLIENT=ON -DINDI_CALCULATE_MINMAX=ON \\
             -DCFITSIO_DIR=${CMAKE_BINARY_DIR}/packaging/android/3rdparty/cfitsio -DQT_ANDROID=${QT_ANDROID} -DCMAKE_PREFIX_PATH=${QT_ANDROID} ${extra_cmake}
        BUILD_COMMAND make
        BUILD_IN_SOURCE 1
        INSTALL_COMMAND "")

    set(INDI_FOUND TRUE)
    set(INDI_INCLUDE_DIR ${CMAKE_BINARY_DIR}/packaging/android/indi/libs/indibase ${CMAKE_BINARY_DIR}/packaging/android/indi ${CMAKE_BINARY_DIR}/packaging/android/indi/libs)
    set(INDI_CLIENT_ANDROID_LIBRARIES ${CMAKE_BINARY_DIR}/packaging/android/indi/libindiclientqt.a)
else ()
    find_package(INDI 2.0.0)
endif ()
MACRO_BOOL_TO_01(INDI_FOUND HAVE_INDI)
set_package_properties(INDI PROPERTIES DESCRIPTION "Astronomical instrumentation control" URL "https://www.indilib.org" TYPE OPTIONAL PURPOSE "Support for controlling astronomical devices on Linux with KStars.")

option(KSTARS_BUILD_VENDORED_INDI_TEST_RUNTIME "Build a vendored INDI server and simulator runtime for UI tests" ON)
option(KSTARS_BUILD_VENDORED_INDI_3RDPARTY_RUNTIME
       "Build an optional indi-3rdparty source tree against the vendored INDI runtime" OFF)
set(KSTARS_INDI_3RDPARTY_SOURCE_DIR "" CACHE PATH
    "Path to an indi-3rdparty checkout used only during builds")
set(KSTARS_INDI_3RDPARTY_SUBDIR "" CACHE STRING
    "Optional subdirectory inside KSTARS_INDI_3RDPARTY_SOURCE_DIR to build")
option(KSTARS_INDI_3RDPARTY_BUILD_LIBS
       "Build indi-3rdparty vendor libraries instead of drivers when using the optional runtime" OFF)
option(KSTARS_USE_VENDORED_LIBEV
       "Build libev from third_party/libev for the vendored INDI runtime" ON)
if(BUILD_TESTING AND UNIX AND NOT APPLE AND KSTARS_BUILD_VENDORED_INDI_TEST_RUNTIME
   AND EXISTS "${CMAKE_SOURCE_DIR}/submodules/indi/CMakeLists.txt")
    option(KSTARS_USE_VENDORED_ZLIB
           "Build zlib from third_party/libxisf/zlib instead of resolving a system package" ON)
    if(KSTARS_USE_VENDORED_ZLIB AND EXISTS "${CMAKE_SOURCE_DIR}/third_party/libxisf/zlib/zlib.h")
        set(KSTARS_VENDORED_ZLIB_SOURCE_DIR "${CMAKE_SOURCE_DIR}/third_party/libxisf/zlib")
        set(KSTARS_VENDORED_ZLIB_INCLUDE_DIR "${KSTARS_VENDORED_ZLIB_SOURCE_DIR}")
        set(KSTARS_VENDORED_ZLIB_LIBRARY "${CMAKE_BINARY_DIR}/lib/libkstars_vendored_zlib.a")
        file(MAKE_DIRECTORY "${CMAKE_BINARY_DIR}/lib")
        add_library(kstars_vendored_zlib STATIC
            third_party/libxisf/zlib/adler32.c
            third_party/libxisf/zlib/compress.c
            third_party/libxisf/zlib/crc32.c
            third_party/libxisf/zlib/deflate.c
            third_party/libxisf/zlib/gzclose.c
            third_party/libxisf/zlib/gzlib.c
            third_party/libxisf/zlib/gzread.c
            third_party/libxisf/zlib/gzwrite.c
            third_party/libxisf/zlib/infback.c
            third_party/libxisf/zlib/inffast.c
            third_party/libxisf/zlib/inflate.c
            third_party/libxisf/zlib/inftrees.c
            third_party/libxisf/zlib/trees.c
            third_party/libxisf/zlib/uncompr.c
            third_party/libxisf/zlib/zutil.c)
        target_include_directories(kstars_vendored_zlib PUBLIC "${KSTARS_VENDORED_ZLIB_INCLUDE_DIR}")
        set_target_properties(kstars_vendored_zlib PROPERTIES
            ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib"
            POSITION_INDEPENDENT_CODE ON)
        if(CMAKE_C_COMPILER_ID MATCHES "Clang|GNU")
            target_compile_options(kstars_vendored_zlib PRIVATE -Werror)
        endif()
        if(CMAKE_C_COMPILER_ID STREQUAL "GNU")
            target_compile_options(kstars_vendored_zlib PRIVATE -Wno-suggest-attribute=format)
        endif()
    else()
        set(KSTARS_VENDORED_ZLIB_INCLUDE_DIR "")
        set(KSTARS_VENDORED_ZLIB_LIBRARY "")
    endif()

    if(KSTARS_USE_VENDORED_LIBEV AND EXISTS "${CMAKE_SOURCE_DIR}/third_party/libev/configure")
        ProcessorCount(KSTARS_VENDORED_LIBEV_JOBS)
        if(NOT KSTARS_VENDORED_LIBEV_JOBS OR KSTARS_VENDORED_LIBEV_JOBS EQUAL 0)
            set(KSTARS_VENDORED_LIBEV_JOBS 1)
        endif()

        set(KSTARS_VENDORED_LIBEV_SOURCE_DIR "${CMAKE_SOURCE_DIR}/third_party/libev")
        set(KSTARS_VENDORED_LIBEV_BINARY_DIR "${CMAKE_BINARY_DIR}/third_party/libev-build")
        set(KSTARS_VENDORED_LIBEV_PREFIX "${CMAKE_BINARY_DIR}/third_party/libev-prefix")
        set(KSTARS_VENDORED_LIBEV_INCLUDE_DIR "${KSTARS_VENDORED_LIBEV_PREFIX}/include")
        set(KSTARS_VENDORED_LIBEV_LIBRARY "${KSTARS_VENDORED_LIBEV_PREFIX}/lib/libev.a")
        find_program(KSTARS_VENDORED_LIBEV_MAKE_PROGRAM NAMES make gmake REQUIRED)

        ExternalProject_Add(kstars_vendored_libev_project
            SOURCE_DIR "${KSTARS_VENDORED_LIBEV_SOURCE_DIR}"
            BINARY_DIR "${KSTARS_VENDORED_LIBEV_BINARY_DIR}"
            INSTALL_DIR "${KSTARS_VENDORED_LIBEV_PREFIX}"
            CONFIGURE_COMMAND
                "${KSTARS_VENDORED_LIBEV_SOURCE_DIR}/configure"
                    "--prefix=${KSTARS_VENDORED_LIBEV_PREFIX}"
                    "--disable-shared"
                    "--enable-static"
                    "CFLAGS=-fPIC"
            BUILD_COMMAND
                ${KSTARS_VENDORED_LIBEV_MAKE_PROGRAM}
                    -j${KSTARS_VENDORED_LIBEV_JOBS}
                    "CFLAGS=-fPIC -Werror"
            INSTALL_COMMAND
                ${KSTARS_VENDORED_LIBEV_MAKE_PROGRAM} install
            BUILD_BYPRODUCTS "${KSTARS_VENDORED_LIBEV_LIBRARY}")
        add_custom_target(kstars_vendored_libev DEPENDS kstars_vendored_libev_project)
    else()
        set(KSTARS_VENDORED_LIBEV_INCLUDE_DIR "")
        set(KSTARS_VENDORED_LIBEV_LIBRARY "")
    endif()

    option(KSTARS_USE_VENDORED_FFTW3
           "Build FFTW3 from third_party/fftw instead of resolving a system package" ON)
    if(KSTARS_USE_VENDORED_FFTW3 AND EXISTS "${CMAKE_SOURCE_DIR}/third_party/fftw/configure")
        ProcessorCount(KSTARS_VENDORED_FFTW3_JOBS)
        if(NOT KSTARS_VENDORED_FFTW3_JOBS OR KSTARS_VENDORED_FFTW3_JOBS EQUAL 0)
            set(KSTARS_VENDORED_FFTW3_JOBS 1)
        endif()

        find_program(KSTARS_VENDORED_FFTW3_MAKE_PROGRAM NAMES make gmake REQUIRED)
        set(KSTARS_VENDORED_FFTW3_SOURCE_DIR "${CMAKE_SOURCE_DIR}/third_party/fftw")
        set(KSTARS_VENDORED_FFTW3_BINARY_DIR "${CMAKE_BINARY_DIR}/third_party/fftw-build")
        set(KSTARS_VENDORED_FFTW3_PREFIX "${CMAKE_BINARY_DIR}/third_party/fftw-prefix")
        set(KSTARS_VENDORED_FFTW3_INCLUDE_DIR "${KSTARS_VENDORED_FFTW3_PREFIX}/include")
        set(KSTARS_VENDORED_FFTW3_LIBRARY "${KSTARS_VENDORED_FFTW3_PREFIX}/lib/libfftw3.a")
        file(MAKE_DIRECTORY
            "${KSTARS_VENDORED_FFTW3_INCLUDE_DIR}"
            "${KSTARS_VENDORED_FFTW3_PREFIX}/lib")
        ExternalProject_Add(kstars_vendored_fftw3_project
            SOURCE_DIR "${KSTARS_VENDORED_FFTW3_SOURCE_DIR}"
            BINARY_DIR "${KSTARS_VENDORED_FFTW3_BINARY_DIR}"
            INSTALL_DIR "${KSTARS_VENDORED_FFTW3_PREFIX}"
            UPDATE_COMMAND ""
            PATCH_COMMAND ""
            CONFIGURE_COMMAND
                ${CMAKE_COMMAND} -E env
                "CC=${CMAKE_C_COMPILER}"
                "CFLAGS=-fPIC"
                "${KSTARS_VENDORED_FFTW3_SOURCE_DIR}/configure"
                    "--prefix=${KSTARS_VENDORED_FFTW3_PREFIX}"
                    "--disable-shared"
                    "--enable-static"
                    "--disable-dependency-tracking"
                    "--disable-fortran"
                    "--disable-mpi"
                    "--disable-openmp"
                    "--disable-threads"
            BUILD_COMMAND
                ${CMAKE_COMMAND} -E env
                "CC=${CMAKE_C_COMPILER}"
                "CFLAGS=-fPIC -Werror"
                ${KSTARS_VENDORED_FFTW3_MAKE_PROGRAM}
                    -j${KSTARS_VENDORED_FFTW3_JOBS}
            INSTALL_COMMAND
                ${CMAKE_COMMAND} -E env
                "CC=${CMAKE_C_COMPILER}"
                ${KSTARS_VENDORED_FFTW3_MAKE_PROGRAM} install
            BUILD_BYPRODUCTS "${KSTARS_VENDORED_FFTW3_LIBRARY}")
        add_custom_target(kstars_vendored_fftw3 DEPENDS kstars_vendored_fftw3_project)
    else()
        set(KSTARS_VENDORED_FFTW3_INCLUDE_DIR "")
        set(KSTARS_VENDORED_FFTW3_LIBRARY "")
    endif()

    set(KSTARS_VENDORED_INDI_BINARY_DIR "${CMAKE_BINARY_DIR}/submodules/indi-runtime")
    set(KSTARS_VENDORED_INDI_PREFIX "${KSTARS_VENDORED_INDI_BINARY_DIR}/install")
    set(KSTARS_VENDORED_INDI_SERVER "${KSTARS_VENDORED_INDI_PREFIX}/bin/indiserver")

    externalproject_add(kstars_indi_test_runtime
        SOURCE_DIR "${CMAKE_SOURCE_DIR}/submodules/indi"
        BINARY_DIR "${KSTARS_VENDORED_INDI_BINARY_DIR}"
        LIST_SEPARATOR |
        CMAKE_ARGS
            -DCMAKE_BUILD_TYPE=${CMAKE_BUILD_TYPE}
            "-DCMAKE_INSTALL_RPATH=$ORIGIN/../lib"
            -DCMAKE_BUILD_WITH_INSTALL_RPATH=ON
            -DCMAKE_DISABLE_FIND_PACKAGE_OggTheora=TRUE
            -DCFITSIO_INCLUDE_DIR=${CMAKE_SOURCE_DIR}/third_party/cfitsio
            -DCFITSIO_LIBRARIES=${CMAKE_BINARY_DIR}/lib/libcfitsio.a
            -DNOVA_INCLUDE_DIR=${CMAKE_SOURCE_DIR}/third_party/libnova/src
            -DNOVA_LIBRARIES=${CMAKE_BINARY_DIR}/lib/libkstars_vendored_nova.a
            -DZLIB_INCLUDE_DIR=${KSTARS_VENDORED_ZLIB_INCLUDE_DIR}
            -DZLIB_LIBRARY=${KSTARS_VENDORED_ZLIB_LIBRARY}
            -DZLIB_LIBRARY_RELEASE=${KSTARS_VENDORED_ZLIB_LIBRARY}
            -DGSL_FOUND=TRUE
            -DGSL_ROOT_DIR=${CMAKE_BINARY_DIR}/third_party/gsl-install
            -DGSL_INCLUDE_DIR=${CMAKE_BINARY_DIR}/third_party/gsl-install/include
            -DGSL_INCLUDE_DIRS=${CMAKE_BINARY_DIR}/third_party/gsl-install/include
            -DGSL_LIBRARY=${CMAKE_BINARY_DIR}/third_party/gsl-install/lib/libgsl.a
            -DGSL_LIBRARY_DEBUG=${CMAKE_BINARY_DIR}/third_party/gsl-install/lib/libgsl.a
            -DGSL_CBLAS_LIBRARY=${CMAKE_BINARY_DIR}/third_party/gsl-install/lib/libgslcblas.a
            -DGSL_CBLAS_LIBRARY_DEBUG=${CMAKE_BINARY_DIR}/third_party/gsl-install/lib/libgslcblas.a
            "-DGSL_LIBRARIES=${CMAKE_BINARY_DIR}/third_party/gsl-install/lib/libgsl.a|${CMAKE_BINARY_DIR}/third_party/gsl-install/lib/libgslcblas.a|m"
            -DLibXISF_INCLUDE_DIR=${CMAKE_SOURCE_DIR}/third_party/libxisf
            -DLibXISF_LIBRARY=${CMAKE_BINARY_DIR}/lib/libXISF.a
            -DJPEG_INCLUDE_DIR=${CMAKE_SOURCE_DIR}/.zig-cache/qt-prefix/include/QtJpeg
            -DJPEG_LIBRARY=${CMAKE_SOURCE_DIR}/.zig-cache/qt-prefix/lib/libQt6BundledLibjpeg.a
            -DFFTW3_INCLUDE_DIR=${KSTARS_VENDORED_FFTW3_INCLUDE_DIR}
            -DFFTW3_LIBRARIES=${KSTARS_VENDORED_FFTW3_LIBRARY}
            -DLIBEV_INCLUDE_DIR=${KSTARS_VENDORED_LIBEV_INCLUDE_DIR}
            -DLIBEV_LIBRARY=${KSTARS_VENDORED_LIBEV_LIBRARY}
            -DINDI_BUILD_SERVER=ON
            -DINDI_BUILD_CLIENT=ON
            -DINDI_BUILD_QT_CLIENT=OFF
            -DINDI_BUILD_DRIVERS=ON
            -DINDI_BUILD_COMMON=ON
            -DINDI_BUILD_UNITTESTS=OFF
            -DINDI_BUILD_INTEGTESTS=OFF
            -DINDI_BUILD_EXAMPLES=OFF
            -DINDI_BUILD_SHARED=ON
            -DINDI_BUILD_STATIC=OFF
            -DINDI_INSTALL_UDEV_RULES=OFF
        BUILD_COMMAND ${CMAKE_COMMAND} --build . --target
            indiserver
            indilx200
            indi_simulator_telescope
            indi_simulator_ccd
            indi_simulator_focus
            indi_simulator_wheel
            indi_simulator_guide
            indi_simulator_weather
            indi_simulator_rotator
            indi_simulator_dome
            indi_simulator_lightpanel
            indi_simulator_gps
        BUILD_ALWAYS TRUE
        BUILD_BYPRODUCTS
            "${KSTARS_VENDORED_INDI_PREFIX}/bin/indiserver"
            "${KSTARS_VENDORED_INDI_PREFIX}/bin/indi_simulator_telescope"
            "${KSTARS_VENDORED_INDI_PREFIX}/bin/indi_simulator_ccd"
            "${KSTARS_VENDORED_INDI_PREFIX}/bin/indi_simulator_focus"
            "${KSTARS_VENDORED_INDI_PREFIX}/bin/indi_simulator_wheel"
            "${KSTARS_VENDORED_INDI_PREFIX}/bin/indi_simulator_guide"
            "${KSTARS_VENDORED_INDI_PREFIX}/bin/indi_simulator_weather"
            "${KSTARS_VENDORED_INDI_PREFIX}/bin/indi_simulator_rotator"
            "${KSTARS_VENDORED_INDI_PREFIX}/bin/indi_simulator_dome"
            "${KSTARS_VENDORED_INDI_PREFIX}/bin/indi_simulator_lightpanel"
            "${KSTARS_VENDORED_INDI_PREFIX}/bin/indi_simulator_gps"
            "${KSTARS_VENDORED_INDI_PREFIX}/share/indi/drivers.xml"
            "${KSTARS_VENDORED_INDI_PREFIX}/lib/libindidriver.so"
            "${KSTARS_VENDORED_INDI_PREFIX}/lib/libindiAlignmentDriver.so"
            "${KSTARS_VENDORED_INDI_PREFIX}/lib/libindilx200.so"
        INSTALL_COMMAND
            ${CMAKE_SOURCE_DIR}/scripts/install_vendored_indi_runtime.sh
                ${CMAKE_SOURCE_DIR}/submodules/indi
                ${KSTARS_VENDORED_INDI_BINARY_DIR}
                ${KSTARS_VENDORED_INDI_PREFIX}
    )

    if(KSTARS_BUILD_VENDORED_INDI_3RDPARTY_RUNTIME)
        if(NOT KSTARS_INDI_3RDPARTY_SOURCE_DIR)
            message(FATAL_ERROR
                    "KSTARS_BUILD_VENDORED_INDI_3RDPARTY_RUNTIME requires KSTARS_INDI_3RDPARTY_SOURCE_DIR. "
                    "Bootstrap a checkout with scripts/bootstrap_indi_3rdparty.sh and point CMake at it.")
        endif()

        get_filename_component(KSTARS_INDI_3RDPARTY_EFFECTIVE_SOURCE_DIR
                               "${KSTARS_INDI_3RDPARTY_SOURCE_DIR}" ABSOLUTE BASE_DIR "${CMAKE_SOURCE_DIR}")
        if(KSTARS_INDI_3RDPARTY_SUBDIR)
            set(KSTARS_INDI_3RDPARTY_EFFECTIVE_SOURCE_DIR
                "${KSTARS_INDI_3RDPARTY_EFFECTIVE_SOURCE_DIR}/${KSTARS_INDI_3RDPARTY_SUBDIR}")
        endif()

        if(NOT EXISTS "${KSTARS_INDI_3RDPARTY_EFFECTIVE_SOURCE_DIR}/CMakeLists.txt")
            message(FATAL_ERROR
                    "KSTARS_INDI_3RDPARTY_SOURCE_DIR does not contain a buildable CMake project: "
                    "${KSTARS_INDI_3RDPARTY_EFFECTIVE_SOURCE_DIR}")
        endif()

        if(KSTARS_INDI_3RDPARTY_BUILD_LIBS)
            set(KSTARS_INDI_3RDPARTY_BUILD_LIBS_FLAG 1)
        else()
            set(KSTARS_INDI_3RDPARTY_BUILD_LIBS_FLAG 0)
        endif()

        set(KSTARS_VENDORED_INDI_3RDPARTY_BINARY_DIR "${CMAKE_BINARY_DIR}/submodules/indi-3rdparty-runtime")
        externalproject_add(kstars_indi_3rdparty_runtime
            DEPENDS kstars_indi_test_runtime
            SOURCE_DIR "${KSTARS_INDI_3RDPARTY_EFFECTIVE_SOURCE_DIR}"
            BINARY_DIR "${KSTARS_VENDORED_INDI_3RDPARTY_BINARY_DIR}"
            CMAKE_ARGS
                -DCMAKE_BUILD_TYPE=${CMAKE_BUILD_TYPE}
                -DCMAKE_INSTALL_PREFIX=${KSTARS_VENDORED_INDI_PREFIX}
                -DINDI_ROOT=${KSTARS_VENDORED_INDI_PREFIX}
                -DINDI_DIR=${KSTARS_VENDORED_INDI_PREFIX}
                -DCMAKE_PREFIX_PATH=${KSTARS_VENDORED_INDI_PREFIX}
                -DBUILD_LIBS=${KSTARS_INDI_3RDPARTY_BUILD_LIBS_FLAG}
                -DINDI_INSTALL_UDEV_RULES=OFF
            BUILD_COMMAND ${CMAKE_COMMAND} --build .
            INSTALL_COMMAND ${CMAKE_COMMAND} --build . --target install
        )
    endif()
endif()

option(KSTARS_USE_VENDORED_NOVA
       "Build libnova from third_party/libnova instead of resolving a system package" ON)
if(KSTARS_USE_VENDORED_NOVA AND EXISTS "${CMAKE_SOURCE_DIR}/third_party/libnova/src/libnova/libnova.h")
    get_cmake_property(KSTARS_CACHE_VARIABLES CACHE_VARIABLES)
    foreach(KSTARS_CACHE_VARIABLE ${KSTARS_CACHE_VARIABLES})
        if(KSTARS_CACHE_VARIABLE MATCHES "^(NOVA($|_)|Nova($|_)|PC_NOVA|PC_Nova|pkgcfg_lib_PC_NOVA|FIND_PACKAGE_MESSAGE_DETAILS_Nova)")
            unset(${KSTARS_CACHE_VARIABLE} CACHE)
        endif()
    endforeach()
    set(KSTARS_VENDORED_NOVA_SOURCES
        third_party/libnova/src/aberration.c
        third_party/libnova/src/airmass.c
        third_party/libnova/src/angular_separation.c
        third_party/libnova/src/apparent_position.c
        third_party/libnova/src/asteroid.c
        third_party/libnova/src/comet.c
        third_party/libnova/src/constellation.c
        third_party/libnova/src/dynamical_time.c
        third_party/libnova/src/earth.c
        third_party/libnova/src/elliptic_motion.c
        third_party/libnova/src/heliocentric_time.c
        third_party/libnova/src/hyperbolic_motion.c
        third_party/libnova/src/julian_day.c
        third_party/libnova/src/jupiter.c
        third_party/libnova/src/lunar.c
        third_party/libnova/src/mars.c
        third_party/libnova/src/mercury.c
        third_party/libnova/src/neptune.c
        third_party/libnova/src/nutation.c
        third_party/libnova/src/parabolic_motion.c
        third_party/libnova/src/parallax.c
        third_party/libnova/src/pluto.c
        third_party/libnova/src/precession.c
        third_party/libnova/src/proper_motion.c
        third_party/libnova/src/refraction.c
        third_party/libnova/src/rise_set.c
        third_party/libnova/src/saturn.c
        third_party/libnova/src/sidereal_time.c
        third_party/libnova/src/solar.c
        third_party/libnova/src/transform.c
        third_party/libnova/src/uranus.c
        third_party/libnova/src/utility.c
        third_party/libnova/src/venus.c
        third_party/libnova/src/vsop87.c)
    file(MAKE_DIRECTORY "${CMAKE_BINARY_DIR}/third_party/libnova/src")
    file(WRITE "${CMAKE_BINARY_DIR}/third_party/libnova/src/config.h"
        "#pragma once\n"
        "#define PACKAGE \"libnova\"\n"
        "#define PACKAGE_VERSION \"0.16.0\"\n"
        "#define VERSION \"0.16.0\"\n"
        "#define HAVE_ROUND 1\n")
    add_library(kstars_vendored_nova STATIC ${KSTARS_VENDORED_NOVA_SOURCES})
    set_property(TARGET kstars_vendored_nova PROPERTY POSITION_INDEPENDENT_CODE ON)
    target_include_directories(kstars_vendored_nova PUBLIC
        "${CMAKE_BINARY_DIR}/third_party/libnova/src"
        "${CMAKE_SOURCE_DIR}/third_party/libnova/src")
    target_compile_definitions(kstars_vendored_nova PUBLIC LIBNOVA_STATIC)
    if(UNIX)
        target_link_libraries(kstars_vendored_nova PUBLIC m)
    endif()
    add_library(Nova::Nova ALIAS kstars_vendored_nova)
    set(NOVA_FOUND TRUE)
    set(NOVA_INCLUDE_DIR "${CMAKE_SOURCE_DIR}/third_party/libnova/src")
    set(NOVA_LIBRARIES Nova::Nova)
else()
    find_package(Nova)
endif()
MACRO_BOOL_TO_01(NOVA_FOUND HAVE_LIBNOVA)
if (NOVA_FOUND)
    include_directories(${NOVA_INCLUDE_DIR})
endif()

if(BUILD_TESTING)
    # Find liberfa, which we check our computation against
    option(KSTARS_USE_VENDORED_ERFA
           "Build ERFA from third_party/erfa instead of resolving a system package" ON)
    if(KSTARS_USE_VENDORED_ERFA AND EXISTS "${CMAKE_SOURCE_DIR}/third_party/erfa/src/erfa.h")
        get_cmake_property(KSTARS_CACHE_VARIABLES CACHE_VARIABLES)
        foreach(KSTARS_CACHE_VARIABLE ${KSTARS_CACHE_VARIABLES})
            if(KSTARS_CACHE_VARIABLE MATCHES "^(ERFA($|_)|PC_ERFA|pkgcfg_lib_PC_ERFA|FIND_PACKAGE_MESSAGE_DETAILS_ERFA)")
                unset(${KSTARS_CACHE_VARIABLE} CACHE)
            endif()
        endforeach()
        file(GLOB KSTARS_VENDORED_ERFA_SOURCES CONFIGURE_DEPENDS
             "${CMAKE_SOURCE_DIR}/third_party/erfa/src/*.c")
        list(REMOVE_ITEM KSTARS_VENDORED_ERFA_SOURCES
             "${CMAKE_SOURCE_DIR}/third_party/erfa/src/t_erfa_c.c"
             "${CMAKE_SOURCE_DIR}/third_party/erfa/src/t_erfa_c_extra.c")
        add_library(kstars_vendored_erfa STATIC ${KSTARS_VENDORED_ERFA_SOURCES})
        target_include_directories(kstars_vendored_erfa PUBLIC
            "${CMAKE_SOURCE_DIR}/third_party/erfa/src")
        target_compile_definitions(kstars_vendored_erfa PUBLIC
            PACKAGE_VERSION="2.0.1"
            PACKAGE_VERSION_MAJOR=2
            PACKAGE_VERSION_MINOR=0
            PACKAGE_VERSION_MICRO=1
            SOFA_VERSION="20231011")
        if(UNIX)
            target_link_libraries(kstars_vendored_erfa PUBLIC m)
        endif()
        add_library(ERFA::ERFA ALIAS kstars_vendored_erfa)
        set(ERFA_FOUND TRUE)
        set(ERFA_VERSION "2.0.1")
        set(ERFA_INCLUDE_DIRS "${CMAKE_SOURCE_DIR}/third_party/erfa/src")
        set(ERFA_LIBRARIES ERFA::ERFA)
    else()
        find_package(ERFA)
    endif()
    MACRO_BOOL_TO_01(ERFA_FOUND HAVE_LIBERFA)
    set_package_properties(ERFA PROPERTIES TYPE OPTIONAL PURPOSE "BSD-compatible version of SOFA, used to test core computations of KStars (only needed by tests)")
endif ()

## Libraw
if(BUILD_KSTARS_LITE AND ANDROID)
    # OpenMP needed for LibRaw
    set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -fopenmp -DLIBRAW_USE_OPENMP")
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -fopenmp -DLIBRAW_USE_OPENMP")
    set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} -lgomp")

    externalproject_add(raw SOURCE_DIR "${CMAKE_BINARY_DIR}/packaging/android/3rdparty/libraw"
        URL https://www.libraw.org/data/LibRaw-0.17.2.tar.gz
        PATCH_COMMAND bash -c "cd ${CMAKE_BINARY_DIR}/packaging/android/3rdparty/libraw && wget -qO- https://github.com/LibRaw/LibRaw-cmake/archive/master.zip | jar xvf /dev/stdin && rm -rf cmake && mv -f LibRaw-cmake-master/CMakeLists.txt LibRaw-cmake-master/cmake . && patch -p1 < ${CMAKE_SOURCE_DIR}/packaging/android/3rdparty/libraw.patch"
        CMAKE_ARGS -DCMAKE_TOOLCHAIN_FILE=${CMAKE_TOOLCHAIN_FILE} -DBUILD_SHARED_LIBS=OFF -DCMAKE_BUILD_TYPE=${CMAKE_BUILD_TYPE} -DENABLE_OPENMP=OFF -DENABLE_LCMS=OFF
        BUILD_COMMAND make raw
        BUILD_IN_SOURCE 1
        INSTALL_COMMAND "")
    include_directories(${CMAKE_BINARY_DIR}/packaging/android/3rdparty/libraw)
    set(LIBRAW_LIBRARIES ${CMAKE_BINARY_DIR}/packaging/android/3rdparty/libraw/libraw.a)
    set(LibRaw_FOUND true)
else()
    option(KSTARS_USE_VENDORED_LIBRAW
           "Build LibRaw from third_party/libraw instead of resolving a system package" ON)
    if(KSTARS_USE_VENDORED_LIBRAW AND EXISTS "${CMAKE_SOURCE_DIR}/third_party/libraw/libraw/libraw.h")
        get_cmake_property(KSTARS_CACHE_VARIABLES CACHE_VARIABLES)
        foreach(KSTARS_CACHE_VARIABLE ${KSTARS_CACHE_VARIABLES})
            if(KSTARS_CACHE_VARIABLE MATCHES "^(LibRaw($|_)|PC_LIBRAW|PC_LIBRAW_R|pkgcfg_lib_PC_LIBRAW|FIND_PACKAGE_MESSAGE_DETAILS_LibRaw)")
                unset(${KSTARS_CACHE_VARIABLE} CACHE)
            endif()
        endforeach()
        set(KSTARS_VENDORED_LIBRAW_SOURCES
            third_party/libraw/src/libraw_datastream.cpp
            third_party/libraw/src/libraw_c_api.cpp
            third_party/libraw/src/tables/cameralist.cpp
            third_party/libraw/src/decoders/fuji_compressed.cpp
            third_party/libraw/src/decoders/crx.cpp
            third_party/libraw/src/decoders/pana8.cpp
            third_party/libraw/src/decoders/fp_dng.cpp
            third_party/libraw/src/decoders/decoders_libraw.cpp
            third_party/libraw/src/decoders/olympus14.cpp
            third_party/libraw/src/decoders/sonycc.cpp
            third_party/libraw/src/decompressors/losslessjpeg.cpp
            third_party/libraw/src/decoders/unpack.cpp
            third_party/libraw/src/decoders/unpack_thumb.cpp
            third_party/libraw/src/integration/rawspeed_glue.cpp
            third_party/libraw/src/integration/dngsdk_glue.cpp
            third_party/libraw/src/tables/colorconst.cpp
            third_party/libraw/src/utils/utils_libraw.cpp
            third_party/libraw/src/utils/init_close_utils.cpp
            third_party/libraw/src/utils/decoder_info.cpp
            third_party/libraw/src/utils/open.cpp
            third_party/libraw/src/utils/phaseone_processing.cpp
            third_party/libraw/src/utils/thumb_utils.cpp
            third_party/libraw/src/write/tiff_writer.cpp
            third_party/libraw/src/preprocessing/subtract_black.cpp
            third_party/libraw/src/postprocessing/postprocessing_utils.cpp
            third_party/libraw/src/postprocessing/dcraw_process.cpp
            third_party/libraw/src/preprocessing/raw2image.cpp
            third_party/libraw/src/postprocessing/mem_image.cpp
            third_party/libraw/src/x3f/x3f_utils_patched.cpp
            third_party/libraw/src/x3f/x3f_parse_process.cpp
            third_party/libraw/src/utils/read_utils.cpp
            third_party/libraw/src/utils/curves.cpp
            third_party/libraw/src/utils/utils_dcraw.cpp
            third_party/libraw/src/tables/colordata.cpp
            third_party/libraw/src/decoders/canon_600.cpp
            third_party/libraw/src/decoders/decoders_dcraw.cpp
            third_party/libraw/src/decoders/decoders_libraw_dcrdefs.cpp
            third_party/libraw/src/decoders/generic.cpp
            third_party/libraw/src/decoders/kodak_decoders.cpp
            third_party/libraw/src/decoders/dng.cpp
            third_party/libraw/src/decoders/smal.cpp
            third_party/libraw/src/decoders/load_mfbacks.cpp
            third_party/libraw/src/metadata/sony.cpp
            third_party/libraw/src/metadata/nikon.cpp
            third_party/libraw/src/metadata/samsung.cpp
            third_party/libraw/src/metadata/cr3_parser.cpp
            third_party/libraw/src/metadata/canon.cpp
            third_party/libraw/src/metadata/epson.cpp
            third_party/libraw/src/metadata/olympus.cpp
            third_party/libraw/src/metadata/leica.cpp
            third_party/libraw/src/metadata/fuji.cpp
            third_party/libraw/src/metadata/adobepano.cpp
            third_party/libraw/src/metadata/pentax.cpp
            third_party/libraw/src/metadata/p1.cpp
            third_party/libraw/src/metadata/makernotes.cpp
            third_party/libraw/src/metadata/exif_gps.cpp
            third_party/libraw/src/metadata/kodak.cpp
            third_party/libraw/src/metadata/tiff.cpp
            third_party/libraw/src/metadata/ciff.cpp
            third_party/libraw/src/metadata/mediumformat.cpp
            third_party/libraw/src/metadata/minolta.cpp
            third_party/libraw/src/metadata/identify_tools.cpp
            third_party/libraw/src/metadata/hasselblad_model.cpp
            third_party/libraw/src/metadata/normalize_model.cpp
            third_party/libraw/src/metadata/identify.cpp
            third_party/libraw/src/metadata/misc_parsers.cpp
            third_party/libraw/src/tables/wblists.cpp
            third_party/libraw/src/postprocessing/postprocessing_aux.cpp
            third_party/libraw/src/postprocessing/postprocessing_utils_dcrdefs.cpp
            third_party/libraw/src/postprocessing/aspect_ratio.cpp
            third_party/libraw/src/demosaic/misc_demosaic.cpp
            third_party/libraw/src/demosaic/xtrans_demosaic.cpp
            third_party/libraw/src/demosaic/ahd_demosaic.cpp
            third_party/libraw/src/demosaic/dht_demosaic.cpp
            third_party/libraw/src/demosaic/aahd_demosaic.cpp
            third_party/libraw/src/demosaic/dcb_demosaic.cpp
            third_party/libraw/src/write/file_write.cpp
            third_party/libraw/src/preprocessing/ext_preprocess.cpp
            third_party/libraw/src/write/apply_profile.cpp)
        add_library(kstars_vendored_libraw STATIC ${KSTARS_VENDORED_LIBRAW_SOURCES})
        target_include_directories(kstars_vendored_libraw SYSTEM PUBLIC
            "${CMAKE_SOURCE_DIR}/third_party/libraw")
        target_compile_definitions(kstars_vendored_libraw PUBLIC LIBRAW_NOTHREADS)
        set_property(TARGET kstars_vendored_libraw PROPERTY AUTOMOC OFF)
        if(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
            target_compile_options(kstars_vendored_libraw PRIVATE
                -Werror
                -Wno-implicit-fallthrough
                -Wno-logical-op
                -Wno-missing-field-initializers
                -Wno-non-virtual-dtor
                -Wno-sequence-point
                -Wno-sign-compare
                -Wno-suggest-override
                -Wno-type-limits
                -Wno-unused-parameter)
        endif()
        set(LibRaw_FOUND TRUE)
        set(LibRaw_VERSION_STRING "0.22.1")
        set(LibRaw_INCLUDE_DIR "${CMAKE_SOURCE_DIR}/third_party/libraw")
        set(LibRaw_LIBRARIES kstars_vendored_libraw)
    else()
        find_package(LibRaw)
    endif()
endif()
MACRO_BOOL_TO_01(LibRaw_FOUND HAVE_LIBRAW)
set_package_properties(LibRaw PROPERTIES DESCRIPTION "Library for reading RAW files" URL "https://www.libraw.org/" TYPE OPTIONAL PURPOSE "Support for reading and displaying RAW files in KStars.")

## WCS Library
option(KSTARS_USE_VENDORED_WCSLIB
       "Build WCSLIB from third_party/wcslib instead of resolving a system package" ON)
if(KSTARS_USE_VENDORED_WCSLIB AND EXISTS "${CMAKE_SOURCE_DIR}/third_party/wcslib/C/wcs.h")
    get_cmake_property(KSTARS_CACHE_VARIABLES CACHE_VARIABLES)
    foreach(KSTARS_CACHE_VARIABLE ${KSTARS_CACHE_VARIABLES})
        if(KSTARS_CACHE_VARIABLE MATCHES "^(WCSLIB($|_)|PC_WCSLIB|pkgcfg_lib_PC_WCSLIB|FIND_PACKAGE_MESSAGE_DETAILS_WCSLIB)")
            unset(${KSTARS_CACHE_VARIABLE} CACHE)
        endif()
    endforeach()
    ProcessorCount(KSTARS_VENDORED_WCSLIB_JOBS)
    if(NOT KSTARS_VENDORED_WCSLIB_JOBS)
        set(KSTARS_VENDORED_WCSLIB_JOBS 1)
    endif()
    set(KSTARS_VENDORED_WCSLIB_SOURCE_DIR "${CMAKE_SOURCE_DIR}/third_party/wcslib")
    set(KSTARS_VENDORED_WCSLIB_WORK_DIR "${CMAKE_BINARY_DIR}/third_party/wcslib-build-source")
    set(KSTARS_VENDORED_WCSLIB_PREFIX "${CMAKE_BINARY_DIR}/third_party/wcslib-prefix")
    find_program(KSTARS_VENDORED_WCSLIB_MAKE_PROGRAM NAMES make gmake REQUIRED)
    set(KSTARS_VENDORED_WCSLIB_CONFIGURE_CFLAGS "-O2 -g -Wall -Wextra")
    set(KSTARS_VENDORED_WCSLIB_BUILD_CFLAGS "${KSTARS_VENDORED_WCSLIB_CONFIGURE_CFLAGS} -Werror")
    if(CMAKE_C_COMPILER_ID STREQUAL "GNU")
        string(APPEND KSTARS_VENDORED_WCSLIB_BUILD_CFLAGS " -Wno-clobbered -Wno-unused-but-set-variable")
    elseif(CMAKE_C_COMPILER_ID MATCHES "Clang")
        string(APPEND KSTARS_VENDORED_WCSLIB_BUILD_CFLAGS " -Wno-unused-but-set-variable")
    endif()
    file(MAKE_DIRECTORY
        "${KSTARS_VENDORED_WCSLIB_PREFIX}/include/wcslib-8.5"
        "${KSTARS_VENDORED_WCSLIB_PREFIX}/lib")
    ExternalProject_Add(kstars_vendored_wcslib_project
        SOURCE_DIR "${KSTARS_VENDORED_WCSLIB_SOURCE_DIR}"
        BINARY_DIR "${CMAKE_BINARY_DIR}/third_party/wcslib-project"
        DOWNLOAD_COMMAND ""
        UPDATE_COMMAND ""
        PATCH_COMMAND ""
        CONFIGURE_COMMAND
            ${CMAKE_COMMAND} -E rm -rf "${KSTARS_VENDORED_WCSLIB_WORK_DIR}"
            COMMAND ${CMAKE_COMMAND} -E copy_directory
                    "${KSTARS_VENDORED_WCSLIB_SOURCE_DIR}"
                    "${KSTARS_VENDORED_WCSLIB_WORK_DIR}"
            COMMAND ${CMAKE_COMMAND} -E chdir "${KSTARS_VENDORED_WCSLIB_WORK_DIR}"
                    ${CMAKE_COMMAND} -E env
                    "CC=${CMAKE_C_COMPILER}"
                    "CFLAGS=${KSTARS_VENDORED_WCSLIB_CONFIGURE_CFLAGS}"
                    "${KSTARS_VENDORED_WCSLIB_WORK_DIR}/configure"
                    "--prefix=${KSTARS_VENDORED_WCSLIB_PREFIX}"
                    --disable-shared
                    --disable-fortran
                    --disable-utils
                    --disable-flex
                    --without-pgplot
                    --without-cfitsio
        BUILD_COMMAND
            ${CMAKE_COMMAND} -E chdir "${KSTARS_VENDORED_WCSLIB_WORK_DIR}"
            ${CMAKE_COMMAND} -E env
            "CC=${CMAKE_C_COMPILER}"
            ${KSTARS_VENDORED_WCSLIB_MAKE_PROGRAM} -C C -j${KSTARS_VENDORED_WCSLIB_JOBS} lib
            "CFLAGS=${KSTARS_VENDORED_WCSLIB_BUILD_CFLAGS}"
        INSTALL_COMMAND
            ${CMAKE_COMMAND} -E chdir "${KSTARS_VENDORED_WCSLIB_WORK_DIR}"
            ${KSTARS_VENDORED_WCSLIB_MAKE_PROGRAM} -C C install
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                    "${KSTARS_VENDORED_WCSLIB_WORK_DIR}/wcsconfig.h"
                    "${KSTARS_VENDORED_WCSLIB_WORK_DIR}/wcsconfig_f77.h"
                    "${KSTARS_VENDORED_WCSLIB_PREFIX}/include/wcslib-8.5"
        BUILD_BYPRODUCTS "${KSTARS_VENDORED_WCSLIB_PREFIX}/lib/libwcs.a")
    add_custom_target(kstars_vendored_wcslib DEPENDS kstars_vendored_wcslib_project)
    add_library(kstars_vendored_wcslib_imported STATIC IMPORTED GLOBAL)
    add_dependencies(kstars_vendored_wcslib_imported kstars_vendored_wcslib_project)
    set_target_properties(kstars_vendored_wcslib_imported PROPERTIES
        IMPORTED_LOCATION "${KSTARS_VENDORED_WCSLIB_PREFIX}/lib/libwcs.a"
        INTERFACE_INCLUDE_DIRECTORIES "${KSTARS_VENDORED_WCSLIB_PREFIX}/include/wcslib-8.5")
    if(UNIX)
        set_property(TARGET kstars_vendored_wcslib_imported PROPERTY
            INTERFACE_LINK_LIBRARIES m)
    endif()
    add_library(WCSLIB::WCSLIB ALIAS kstars_vendored_wcslib_imported)
    set(WCSLIB_FOUND TRUE)
    set(WCSLIB_INCLUDE_DIR "${KSTARS_VENDORED_WCSLIB_PREFIX}/include/wcslib-8.5")
    set(WCSLIB_LIBRARIES WCSLIB::WCSLIB)
else()
    find_package(WCSLIB)
endif()
set_package_properties(WCSLIB PROPERTIES DESCRIPTION "World Coordinate System library" URL "https://www.atnf.csiro.au/people/mcalabre/WCS" TYPE REQUIRED PURPOSE "WCS enables KStars to read and process world coordinate systems in FITS header.")

option(KSTARS_USE_VENDORED_GSL
       "Build GSL from third_party/gsl instead of resolving a system package" ON)
if(KSTARS_USE_VENDORED_GSL AND EXISTS "${CMAKE_SOURCE_DIR}/third_party/gsl/configure")
    get_cmake_property(KSTARS_CACHE_VARIABLES CACHE_VARIABLES)
    foreach(KSTARS_CACHE_VARIABLE ${KSTARS_CACHE_VARIABLES})
        if(KSTARS_CACHE_VARIABLE MATCHES "^(GSL($|_)|pkgcfg_lib_GSL|FIND_PACKAGE_MESSAGE_DETAILS_GSL)")
            unset(${KSTARS_CACHE_VARIABLE} CACHE)
        endif()
    endforeach()
    ProcessorCount(KSTARS_VENDORED_GSL_JOBS)
    if(NOT KSTARS_VENDORED_GSL_JOBS OR KSTARS_VENDORED_GSL_JOBS EQUAL 0)
        set(KSTARS_VENDORED_GSL_JOBS 1)
    endif()
    find_program(KSTARS_VENDORED_GSL_MAKE_PROGRAM NAMES make gmake REQUIRED)
    set(KSTARS_VENDORED_GSL_SOURCE_DIR "${CMAKE_SOURCE_DIR}/third_party/gsl")
    set(KSTARS_VENDORED_GSL_BINARY_DIR "${CMAKE_BINARY_DIR}/third_party/gsl-build")
    set(KSTARS_VENDORED_GSL_PREFIX "${CMAKE_BINARY_DIR}/third_party/gsl-install")
    set(KSTARS_VENDORED_GSL_INCLUDE_DIR "${KSTARS_VENDORED_GSL_PREFIX}/include")
    set(KSTARS_VENDORED_GSL_LIBRARY "${KSTARS_VENDORED_GSL_PREFIX}/lib/libgsl.a")
    set(KSTARS_VENDORED_GSL_CBLAS_LIBRARY "${KSTARS_VENDORED_GSL_PREFIX}/lib/libgslcblas.a")
    file(MAKE_DIRECTORY
        "${KSTARS_VENDORED_GSL_INCLUDE_DIR}"
        "${KSTARS_VENDORED_GSL_PREFIX}/lib")
    set(KSTARS_VENDORED_GSL_CONFIGURE_CFLAGS "-fPIC")
    set(KSTARS_VENDORED_GSL_BUILD_CFLAGS "-fPIC -Werror")
    ExternalProject_Add(kstars_vendored_gsl_project
        SOURCE_DIR "${KSTARS_VENDORED_GSL_SOURCE_DIR}"
        BINARY_DIR "${KSTARS_VENDORED_GSL_BINARY_DIR}"
        INSTALL_DIR "${KSTARS_VENDORED_GSL_PREFIX}"
        UPDATE_COMMAND ""
        PATCH_COMMAND ""
        CONFIGURE_COMMAND
            ${CMAKE_COMMAND} -E env
            "CC=${CMAKE_C_COMPILER}"
            "CFLAGS=${KSTARS_VENDORED_GSL_CONFIGURE_CFLAGS}"
            "${KSTARS_VENDORED_GSL_SOURCE_DIR}/configure"
            "--prefix=${KSTARS_VENDORED_GSL_PREFIX}"
            --disable-shared
            --enable-static
            --disable-dependency-tracking
        BUILD_COMMAND
            ${CMAKE_COMMAND} -E env
            "CC=${CMAKE_C_COMPILER}"
            "CFLAGS=${KSTARS_VENDORED_GSL_BUILD_CFLAGS}"
            ${KSTARS_VENDORED_GSL_MAKE_PROGRAM} -j${KSTARS_VENDORED_GSL_JOBS}
        INSTALL_COMMAND
            ${CMAKE_COMMAND} -E env
            "CC=${CMAKE_C_COMPILER}"
            ${KSTARS_VENDORED_GSL_MAKE_PROGRAM} install
        BUILD_BYPRODUCTS
            "${KSTARS_VENDORED_GSL_LIBRARY}"
            "${KSTARS_VENDORED_GSL_CBLAS_LIBRARY}")
    add_custom_target(kstars_vendored_gsl DEPENDS kstars_vendored_gsl_project)
    add_library(kstars_vendored_gslcblas_imported STATIC IMPORTED GLOBAL)
    add_dependencies(kstars_vendored_gslcblas_imported kstars_vendored_gsl_project)
    set_target_properties(kstars_vendored_gslcblas_imported PROPERTIES
        IMPORTED_LOCATION "${KSTARS_VENDORED_GSL_CBLAS_LIBRARY}"
        INTERFACE_INCLUDE_DIRECTORIES "${KSTARS_VENDORED_GSL_INCLUDE_DIR}")
    add_library(kstars_vendored_gsl_imported STATIC IMPORTED GLOBAL)
    add_dependencies(kstars_vendored_gsl_imported kstars_vendored_gsl_project)
    set_target_properties(kstars_vendored_gsl_imported PROPERTIES
        IMPORTED_LOCATION "${KSTARS_VENDORED_GSL_LIBRARY}"
        INTERFACE_INCLUDE_DIRECTORIES "${KSTARS_VENDORED_GSL_INCLUDE_DIR}"
        INTERFACE_LINK_LIBRARIES kstars_vendored_gslcblas_imported)
    if(UNIX)
        set_property(TARGET kstars_vendored_gsl_imported APPEND PROPERTY
            INTERFACE_LINK_LIBRARIES m)
    endif()
    add_library(GSL::gsl ALIAS kstars_vendored_gsl_imported)
    add_library(GSL::gslcblas ALIAS kstars_vendored_gslcblas_imported)
    set(GSL_FOUND TRUE)
    set(GSL_VERSION "2.8")
    set(GSL_INCLUDE_DIR "${KSTARS_VENDORED_GSL_INCLUDE_DIR}")
    set(GSL_INCLUDE_DIRS "${KSTARS_VENDORED_GSL_INCLUDE_DIR}")
    set(GSL_LIBRARY "${KSTARS_VENDORED_GSL_LIBRARY}")
    set(GSL_CBLAS_LIBRARY "${KSTARS_VENDORED_GSL_CBLAS_LIBRARY}")
    set(GSL_LIBRARIES GSL::gsl)
else()
    find_package(GSL REQUIRED)
endif()
set_package_properties(GSL PROPERTIES DESCRIPTION "GNU Scientific Library" URL "https://www.gnu.org/software/gsl/" TYPE REQUIRED PURPOSE "GSL provides numerical routines used by focus fitting, robust statistics, and local solver math.")

if (NOT ANDROID)
    option(KSTARS_USE_VENDORED_STELLARSOLVER
           "Build StellarSolver from third_party/stellarsolver instead of resolving a system package" ON)
    if(KSTARS_USE_VENDORED_STELLARSOLVER AND EXISTS "${CMAKE_SOURCE_DIR}/third_party/stellarsolver/CMakeLists.txt")
        get_cmake_property(KSTARS_CACHE_VARIABLES CACHE_VARIABLES)
        foreach(KSTARS_CACHE_VARIABLE ${KSTARS_CACHE_VARIABLES})
            if(KSTARS_CACHE_VARIABLE MATCHES "^(StellarSolver($|_)|STELLARSOLVER($|_)|PC_STELLARSOLVER|pkgcfg_lib_PC_STELLARSOLVER|FIND_PACKAGE_MESSAGE_DETAILS_StellarSolver)")
                unset(${KSTARS_CACHE_VARIABLE} CACHE)
            endif()
        endforeach()
        set(CFITSIO_VERSION_MAJOR 4)
        string(CONCAT KSTARS_STELLARSOLVER_QT_SELECT_OPTION "USE_QT" "5")
        set(KSTARS_PREVIOUS_BUILD_SHARED_LIBS ${BUILD_SHARED_LIBS})
        set(KSTARS_PREVIOUS_STELLARSOLVER_QT_SELECT ${${KSTARS_STELLARSOLVER_QT_SELECT_OPTION}})
        set(KSTARS_PREVIOUS_STELLARSOLVER_TESTER ${BUILD_TESTER})
        set(KSTARS_PREVIOUS_STELLARSOLVER_BATCH_SOLVER ${BUILD_BATCH_SOLVER})
        set(KSTARS_PREVIOUS_STELLARSOLVER_DEMOS ${BUILD_DEMOS})
        set(KSTARS_PREVIOUS_STELLARSOLVER_TESTS ${BUILD_TESTS})
        set(KSTARS_PREVIOUS_STELLARSOLVER_CLI ${BUILD_CLI})
        set(BUILD_SHARED_LIBS OFF)
        set(${KSTARS_STELLARSOLVER_QT_SELECT_OPTION} OFF CACHE BOOL "Build vendored StellarSolver with Qt 6" FORCE)
        set(BUILD_TESTER OFF CACHE BOOL "Build the StellarSolver tester" FORCE)
        set(BUILD_BATCH_SOLVER OFF CACHE BOOL "Build the StellarSolver batch solver" FORCE)
        set(BUILD_DEMOS OFF CACHE BOOL "Build StellarSolver demos" FORCE)
        set(BUILD_TESTS OFF CACHE BOOL "Build StellarSolver tests" FORCE)
        set(BUILD_CLI OFF CACHE BOOL "Build StellarSolver command line interface" FORCE)
        add_subdirectory(third_party/stellarsolver EXCLUDE_FROM_ALL)
        set_property(TARGET stellarsolver PROPERTY AUTOMOC ON)
        include(TestBigEndian)
        test_big_endian(KSTARS_STELLARSOLVER_IS_BIG_ENDIAN)
        target_compile_definitions(stellarsolver PRIVATE
            IS_BIG_ENDIAN=$<IF:$<BOOL:${KSTARS_STELLARSOLVER_IS_BIG_ENDIAN}>,1,0>)
        if(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
            target_compile_options(stellarsolver PRIVATE
                -Werror
                -Wno-array-bounds
                -Wno-sign-compare
                -Wno-suggest-attribute=format
                -Wno-type-limits
                -Wno-unused-but-set-variable
                -Wno-unused-function
                -Wno-unused-parameter
                $<$<COMPILE_LANGUAGE:C>:-Wno-discarded-qualifiers>
                $<$<COMPILE_LANGUAGE:C>:-Wno-address>
                $<$<COMPILE_LANGUAGE:C>:-Wno-empty-body>
                $<$<COMPILE_LANGUAGE:C>:-Wno-format-overflow>
                $<$<COMPILE_LANGUAGE:C>:-Wno-implicit-fallthrough>
                $<$<COMPILE_LANGUAGE:C>:-Wno-pointer-arith>
                $<$<COMPILE_LANGUAGE:C>:-Wno-undef>
                $<$<COMPILE_LANGUAGE:C>:-Wno-unused-variable>
                $<$<COMPILE_LANGUAGE:CXX>:-fexceptions>
                $<$<COMPILE_LANGUAGE:CXX>:-Wno-zero-as-null-pointer-constant>)
        endif()
        add_library(StellarSolver::stellarsolver ALIAS stellarsolver)
        add_custom_target(kstars_vendored_stellarsolver DEPENDS stellarsolver)
        set(BUILD_SHARED_LIBS ${KSTARS_PREVIOUS_BUILD_SHARED_LIBS})
        set(${KSTARS_STELLARSOLVER_QT_SELECT_OPTION} ${KSTARS_PREVIOUS_STELLARSOLVER_QT_SELECT} CACHE BOOL "Build vendored StellarSolver with Qt 6" FORCE)
        set(BUILD_TESTER ${KSTARS_PREVIOUS_STELLARSOLVER_TESTER} CACHE BOOL "Build the StellarSolver tester" FORCE)
        set(BUILD_BATCH_SOLVER ${KSTARS_PREVIOUS_STELLARSOLVER_BATCH_SOLVER} CACHE BOOL "Build the StellarSolver batch solver" FORCE)
        set(BUILD_DEMOS ${KSTARS_PREVIOUS_STELLARSOLVER_DEMOS} CACHE BOOL "Build StellarSolver demos" FORCE)
        set(BUILD_TESTS ${KSTARS_PREVIOUS_STELLARSOLVER_TESTS} CACHE BOOL "Build StellarSolver tests" FORCE)
        set(BUILD_CLI ${KSTARS_PREVIOUS_STELLARSOLVER_CLI} CACHE BOOL "Build StellarSolver command line interface" FORCE)
        set(StellarSolver_FOUND TRUE)
        set(StellarSolver_VERSION "2.7")
        set(StellarSolver_VERSION_STRING "2.7")
    else()
        find_package(StellarSolver REQUIRED 2.6)
    endif()
endif(NOT ANDROID)
MACRO_BOOL_TO_01(StellarSolver_FOUND HAVE_STELLARSOLVER)
set_package_properties(StellarSolver PROPERTIES DESCRIPTION "Internal astrometric solver" URL "https://github.com/rlancaste/stellarsolver" TYPE REQUIRED PURPOSE "StellarSolver enables KStars star extraction and local plate-solving workflows.")

## XPlanet
find_package(Xplanet)
set_package_properties(Xplanet PROPERTIES DESCRIPTION "Renders an image of all the major planets and most satellites" URL "http://xplanet.sourceforge.net" TYPE RUNTIME PURPOSE "Gives KStars support for xplanet.")

# Qt Graphs (successor to the deprecated Qt Data Visualization module)
find_package(Qt6Graphs)
find_package(Qt6GraphsWidgets)
set_package_properties(Qt6Graphs PROPERTIES
    DESCRIPTION "Qt Graphs 3D module (successor to the deprecated Qt Data Visualization)"
    URL "https://doc.qt.io/qt-6/qtgraphs-index.html"
    TYPE OPTIONAL
    PURPOSE "Enables the Ekos Aberration Inspector and the FITS Viewer 3D star profile viewer.")
if (Qt6Graphs_FOUND AND Qt6GraphsWidgets_FOUND)
    set(HAVE_QTGRAPHS 1)
else()
    set(HAVE_QTGRAPHS 0)
    message(STATUS "Qt6Graphs/Qt6GraphsWidgets not found - Aberration Inspector and 3D star profile viewer will be disabled.")
endif()

# LibXISF
option(KSTARS_USE_VENDORED_LIBXISF
       "Build LibXISF from third_party/libxisf instead of resolving a system package" ON)
if(KSTARS_USE_VENDORED_LIBXISF AND EXISTS "${CMAKE_SOURCE_DIR}/third_party/libxisf/libxisf.h")
    get_cmake_property(KSTARS_CACHE_VARIABLES CACHE_VARIABLES)
    foreach(KSTARS_CACHE_VARIABLE ${KSTARS_CACHE_VARIABLES})
        if(KSTARS_CACHE_VARIABLE MATCHES "^(LibXISF($|_)|PC_LibXISF|pkgcfg_lib_PC_LibXISF|FIND_PACKAGE_MESSAGE_DETAILS_LibXISF)")
            unset(${KSTARS_CACHE_VARIABLE} CACHE)
        endif()
    endforeach()
    set(KSTARS_PREVIOUS_BUILD_SHARED_LIBS ${BUILD_SHARED_LIBS})
    set(KSTARS_PREVIOUS_USE_BUNDLED_LIBS ${USE_BUNDLED_LIBS})
    set(KSTARS_PREVIOUS_USE_BUNDLED_LZ4 ${USE_BUNDLED_LZ4})
    set(KSTARS_PREVIOUS_USE_BUNDLED_PUGIXML ${USE_BUNDLED_PUGIXML})
    set(KSTARS_PREVIOUS_USE_BUNDLED_ZLIB ${USE_BUNDLED_ZLIB})
    set(KSTARS_PREVIOUS_LIBXISF_USE_ZSTD ${LIBXISF_USE_ZSTD})
    set(KSTARS_PREVIOUS_LIBXISF_BUILD_TESTING ${LIBXISF_BUILD_TESTING})
    set(BUILD_SHARED_LIBS OFF)
    set(USE_BUNDLED_LIBS ON)
    set(USE_BUNDLED_LZ4 ON)
    set(USE_BUNDLED_PUGIXML ON)
    set(USE_BUNDLED_ZLIB ON)
    set(LIBXISF_USE_ZSTD OFF)
    set(LIBXISF_BUILD_TESTING OFF)
    add_subdirectory(third_party/libxisf EXCLUDE_FROM_ALL)
    set_property(TARGET XISF PROPERTY AUTOMOC OFF)
    set_property(TARGET XISF PROPERTY POSITION_INDEPENDENT_CODE ON)
    if(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
        target_compile_options(XISF PRIVATE -fexceptions -Werror)
    endif()
    if(CMAKE_C_COMPILER_ID STREQUAL "GNU")
        target_compile_options(XISF PRIVATE -Wno-suggest-attribute=format)
    endif()
    if(NOT TARGET LibXISF::LibXISF)
        add_library(LibXISF::LibXISF ALIAS XISF)
    endif()
    add_custom_target(kstars_vendored_libxisf DEPENDS XISF)
    set(BUILD_SHARED_LIBS ${KSTARS_PREVIOUS_BUILD_SHARED_LIBS})
    set(USE_BUNDLED_LIBS ${KSTARS_PREVIOUS_USE_BUNDLED_LIBS})
    set(USE_BUNDLED_LZ4 ${KSTARS_PREVIOUS_USE_BUNDLED_LZ4})
    set(USE_BUNDLED_PUGIXML ${KSTARS_PREVIOUS_USE_BUNDLED_PUGIXML})
    set(USE_BUNDLED_ZLIB ${KSTARS_PREVIOUS_USE_BUNDLED_ZLIB})
    set(LIBXISF_USE_ZSTD ${KSTARS_PREVIOUS_LIBXISF_USE_ZSTD})
    set(LIBXISF_BUILD_TESTING ${KSTARS_PREVIOUS_LIBXISF_BUILD_TESTING})
    set(LibXISF_FOUND TRUE)
    set(LibXISF_INCLUDE_DIR "${CMAKE_SOURCE_DIR}/third_party/libxisf")
    set(LibXISF_LIBRARY XISF)
else()
    find_package(LibXISF)
endif()
set_package_properties(LibXISF PROPERTIES DESCRIPTION "Library for loading and saving XISF images" URL "https://nouspiro.space" TYPE OPTIONAL)
MACRO_BOOL_TO_01(LibXISF_FOUND HAVE_XISF)

if(TARGET kstars_indi_test_runtime)
    foreach(KSTARS_VENDORED_INDI_DEPENDENCY
        cfitsio
        kstars_vendored_nova
        kstars_vendored_zlib
        kstars_vendored_gsl
        kstars_vendored_libev
        kstars_vendored_fftw3
        XISF)
        if(TARGET ${KSTARS_VENDORED_INDI_DEPENDENCY})
            add_dependencies(kstars_indi_test_runtime ${KSTARS_VENDORED_INDI_DEPENDENCY})
        endif()
    endforeach()
endif()

## Astrometry.net
#find_package(AstrometryNet)
#set_package_properties(AstrometryNet PROPERTIES DESCRIPTION "Astrometrics Library" URL "http://www.astrometry.net" TYPE RUNTIME PURPOSE "Support for plate solving in KStars.")

## Key Chain
find_package(Qt6Keychain)
MACRO_BOOL_TO_01(Qt6Keychain_FOUND HAVE_KEYCHAIN)

## OpenCV
# Ensure we have at least version 4.6.0
option(KSTARS_USE_VENDORED_OPENCV
       "Build OpenCV from third_party/opencv instead of resolving a system package" ON)
if(KSTARS_USE_VENDORED_OPENCV AND EXISTS "${CMAKE_SOURCE_DIR}/third_party/opencv/CMakeLists.txt")
    get_cmake_property(KSTARS_CACHE_VARIABLES CACHE_VARIABLES)
    foreach(KSTARS_CACHE_VARIABLE ${KSTARS_CACHE_VARIABLES})
        if(KSTARS_CACHE_VARIABLE MATCHES "^(OpenCV($|_)|FIND_PACKAGE_MESSAGE_DETAILS_OpenCV|opencv_.*_LIB_DEPENDS|LAPACK|MKL|OPENGL|OpenGL|ZLIB)")
            unset(${KSTARS_CACHE_VARIABLE} CACHE)
        endif()
    endforeach()
    set(KSTARS_PREVIOUS_CMAKE_AUTOMOC ${CMAKE_AUTOMOC})
    set(KSTARS_PREVIOUS_CMAKE_WARN_DEPRECATED ${CMAKE_WARN_DEPRECATED})
    set(KSTARS_PREVIOUS_CMAKE_SUPPRESS_DEVELOPER_WARNINGS ${CMAKE_SUPPRESS_DEVELOPER_WARNINGS})
    set(KSTARS_PREVIOUS_BUILD_SHARED_LIBS ${BUILD_SHARED_LIBS})
    set(KSTARS_PREVIOUS_OPENCV_OPENGL_LIBRARIES ${OPENGL_LIBRARIES})
    set(KSTARS_PREVIOUS_OPENCV_GLX_LIBRARIES ${GLX_LIBRARIES})
    set(KSTARS_PREVIOUS_OPENCV_LAPACK_LIBRARIES ${LAPACK_LIBRARIES})
    set(KSTARS_PREVIOUS_OPENCV_BUILD_LIST ${BUILD_LIST})
    set(KSTARS_PREVIOUS_OPENCV_NONFREE ${OPENCV_ENABLE_NONFREE})
    set(KSTARS_PREVIOUS_OPENCV_WARNINGS_ARE_ERRORS ${OPENCV_WARNINGS_ARE_ERRORS})
    set(KSTARS_PREVIOUS_OPENCV_BUILD_APPS ${BUILD_opencv_apps})
    set(KSTARS_PREVIOUS_OPENCV_BUILD_TESTS ${BUILD_TESTS})
    set(KSTARS_PREVIOUS_OPENCV_BUILD_PERF_TESTS ${BUILD_PERF_TESTS})
    set(KSTARS_PREVIOUS_OPENCV_BUILD_EXAMPLES ${BUILD_EXAMPLES})
    set(KSTARS_PREVIOUS_OPENCV_BUILD_JAVA ${BUILD_JAVA})
    set(KSTARS_PREVIOUS_OPENCV_BUILD_PYTHON ${BUILD_PYTHON})
    set(KSTARS_PREVIOUS_OPENCV_WITH_FFMPEG ${WITH_FFMPEG})
    set(KSTARS_PREVIOUS_OPENCV_WITH_GSTREAMER ${WITH_GSTREAMER})
    set(KSTARS_PREVIOUS_OPENCV_WITH_GTK ${WITH_GTK})
    set(KSTARS_PREVIOUS_OPENCV_WITH_IPP ${WITH_IPP})
    set(KSTARS_PREVIOUS_OPENCV_WITH_ITT ${WITH_ITT})
    set(KSTARS_PREVIOUS_OPENCV_WITH_JASPER ${WITH_JASPER})
    set(KSTARS_PREVIOUS_OPENCV_WITH_OPENCL ${WITH_OPENCL})
    set(KSTARS_PREVIOUS_OPENCV_WITH_OPENEXR ${WITH_OPENEXR})
    set(KSTARS_PREVIOUS_OPENCV_WITH_OPENJPEG ${WITH_OPENJPEG})
    set(KSTARS_PREVIOUS_OPENCV_WITH_PROTOBUF ${WITH_PROTOBUF})
    set(KSTARS_PREVIOUS_OPENCV_WITH_QT ${WITH_QT})
    set(KSTARS_PREVIOUS_OPENCV_WITH_TIFF ${WITH_TIFF})
    set(KSTARS_PREVIOUS_OPENCV_WITH_WEBP ${WITH_WEBP})
    set(BUILD_SHARED_LIBS OFF)
    set(CMAKE_AUTOMOC OFF)
    set(CMAKE_WARN_DEPRECATED OFF)
    set(CMAKE_SUPPRESS_DEVELOPER_WARNINGS ON)
    set(OPENGL_LIBRARIES "")
    set(GLX_LIBRARIES "")
    set(LAPACK_LIBRARIES "")
    set(BUILD_LIST "core,imgproc,imgcodecs,calib3d,photo,video" CACHE STRING "Build only the OpenCV modules Star Studio needs" FORCE)
    set(OPENCV_ENABLE_NONFREE OFF CACHE BOOL "Disable non-free OpenCV algorithms" FORCE)
    set(OPENCV_WARNINGS_ARE_ERRORS ON CACHE BOOL "Treat vendored OpenCV warnings as errors" FORCE)
    set(OPENCV_LAPACK_DISABLE_MKL ON CACHE BOOL "Disable vendored OpenCV MKL detection" FORCE)
    set(OPENCV_LAPACK_FIND_PACKAGE_ONLY ON CACHE BOOL "Disable vendored OpenCV custom LAPACK probes" FORCE)
    set(OPENCV_PYTHON_SKIP_DETECTION ON CACHE BOOL "Disable vendored OpenCV Python detection" FORCE)
    set(BUILD_opencv_apps OFF CACHE BOOL "Disable vendored OpenCV apps" FORCE)
    set(BUILD_TESTS OFF CACHE BOOL "Disable vendored OpenCV tests" FORCE)
    set(BUILD_PERF_TESTS OFF CACHE BOOL "Disable vendored OpenCV performance tests" FORCE)
    set(BUILD_EXAMPLES OFF CACHE BOOL "Disable vendored OpenCV examples" FORCE)
    set(BUILD_JAVA OFF CACHE BOOL "Disable vendored OpenCV Java bindings" FORCE)
    set(BUILD_PYTHON OFF CACHE BOOL "Disable vendored OpenCV Python bindings" FORCE)
    set(BUILD_ZLIB OFF CACHE BOOL "Use the existing project ZLIB dependency for vendored OpenCV" FORCE)
    set(WITH_FFMPEG OFF CACHE BOOL "Disable vendored OpenCV FFmpeg support" FORCE)
    set(WITH_GSTREAMER OFF CACHE BOOL "Disable vendored OpenCV GStreamer support" FORCE)
    set(WITH_GTK OFF CACHE BOOL "Disable vendored OpenCV GTK support" FORCE)
    set(WITH_IPP OFF CACHE BOOL "Disable vendored OpenCV IPP support" FORCE)
    set(WITH_ITT OFF CACHE BOOL "Disable vendored OpenCV ITT support" FORCE)
    set(WITH_JASPER OFF CACHE BOOL "Disable vendored OpenCV Jasper support" FORCE)
    set(WITH_OPENCL OFF CACHE BOOL "Disable vendored OpenCV OpenCL support" FORCE)
    set(WITH_OPENEXR OFF CACHE BOOL "Disable vendored OpenCV OpenEXR support" FORCE)
    set(WITH_OPENJPEG OFF CACHE BOOL "Disable vendored OpenCV OpenJPEG support" FORCE)
    set(WITH_PROTOBUF OFF CACHE BOOL "Disable vendored OpenCV Protobuf support" FORCE)
    set(WITH_QT OFF CACHE BOOL "Disable vendored OpenCV Qt integration" FORCE)
    set(WITH_TIFF OFF CACHE BOOL "Disable vendored OpenCV TIFF support" FORCE)
    set(WITH_WEBP OFF CACHE BOOL "Disable vendored OpenCV WebP support" FORCE)
    foreach(KSTARS_OPENCV_DISABLED_OPTION IN ITEMS
            WITH_ADE WITH_AVIF WITH_EIGEN WITH_JPEG WITH_JPEGXL WITH_LAPACK
            WITH_OPENGL WITH_OPENMP WITH_PNG WITH_TBB WITH_V4L WITH_VA
            WITH_VA_INTEL WITH_VTK)
        set(${KSTARS_OPENCV_DISABLED_OPTION} OFF CACHE BOOL "Disable vendored OpenCV optional integration" FORCE)
    endforeach()
    add_subdirectory(third_party/opencv EXCLUDE_FROM_ALL)
    set(OpenCV_FOUND TRUE)
    set(OpenCV_VERSION "4.13.0")
    set(OpenCV_INCLUDE_DIRS
        "${OpenCV_BINARY_DIR}"
        "${CMAKE_SOURCE_DIR}/third_party/opencv/include"
        "${CMAKE_SOURCE_DIR}/third_party/opencv/modules/core/include"
        "${CMAKE_SOURCE_DIR}/third_party/opencv/modules/imgproc/include"
        "${CMAKE_SOURCE_DIR}/third_party/opencv/modules/imgcodecs/include"
        "${CMAKE_SOURCE_DIR}/third_party/opencv/modules/calib3d/include"
        "${CMAKE_SOURCE_DIR}/third_party/opencv/modules/photo/include"
        "${CMAKE_SOURCE_DIR}/third_party/opencv/modules/video/include"
        "${CMAKE_SOURCE_DIR}/third_party/opencv/modules/flann/include"
        "${CMAKE_SOURCE_DIR}/third_party/opencv/modules/features2d/include")
    set(OpenCV_LIBS
        opencv_core
        opencv_imgproc
        opencv_imgcodecs
        opencv_flann
        opencv_features2d
        opencv_calib3d
        opencv_photo
        opencv_video)
    set(OpenCV_LIBRARIES ${OpenCV_LIBS})
    foreach(KSTARS_OPENCV_TARGET ${OpenCV_LIBS})
        if(TARGET ${KSTARS_OPENCV_TARGET})
            set_property(TARGET ${KSTARS_OPENCV_TARGET} PROPERTY AUTOMOC OFF)
            if(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
                target_compile_options(${KSTARS_OPENCV_TARGET} PRIVATE
                    $<$<COMPILE_LANGUAGE:CXX>:-fexceptions>
                    $<$<COMPILE_LANGUAGE:CXX>:-Wno-overloaded-virtual>
                    $<$<COMPILE_LANGUAGE:CXX>:-Wno-error=overloaded-virtual>
                    $<$<COMPILE_LANGUAGE:CXX>:-Wno-unused-but-set-variable>
                    $<$<COMPILE_LANGUAGE:CXX>:-Wno-error=unused-but-set-variable>
                    $<$<COMPILE_LANGUAGE:CXX>:-Wno-error=zero-as-null-pointer-constant>
                    $<$<COMPILE_LANGUAGE:CXX>:-Wno-zero-as-null-pointer-constant>)
            endif()
        endif()
    endforeach()
    add_custom_target(kstars_vendored_opencv DEPENDS ${OpenCV_LIBS})
    set(CMAKE_AUTOMOC ${KSTARS_PREVIOUS_CMAKE_AUTOMOC})
    set(CMAKE_WARN_DEPRECATED ${KSTARS_PREVIOUS_CMAKE_WARN_DEPRECATED})
    set(CMAKE_SUPPRESS_DEVELOPER_WARNINGS ${KSTARS_PREVIOUS_CMAKE_SUPPRESS_DEVELOPER_WARNINGS})
    set(BUILD_SHARED_LIBS ${KSTARS_PREVIOUS_BUILD_SHARED_LIBS})
    set(OPENGL_LIBRARIES ${KSTARS_PREVIOUS_OPENCV_OPENGL_LIBRARIES})
    set(GLX_LIBRARIES ${KSTARS_PREVIOUS_OPENCV_GLX_LIBRARIES})
    set(LAPACK_LIBRARIES ${KSTARS_PREVIOUS_OPENCV_LAPACK_LIBRARIES})
    set(BUILD_LIST ${KSTARS_PREVIOUS_OPENCV_BUILD_LIST} CACHE STRING "Build only listed OpenCV modules" FORCE)
    set(OPENCV_ENABLE_NONFREE ${KSTARS_PREVIOUS_OPENCV_NONFREE} CACHE BOOL "Enable non-free OpenCV algorithms" FORCE)
    set(OPENCV_WARNINGS_ARE_ERRORS ${KSTARS_PREVIOUS_OPENCV_WARNINGS_ARE_ERRORS} CACHE BOOL "Treat OpenCV warnings as errors" FORCE)
    set(BUILD_opencv_apps ${KSTARS_PREVIOUS_OPENCV_BUILD_APPS} CACHE BOOL "Build OpenCV apps" FORCE)
    set(BUILD_TESTS ${KSTARS_PREVIOUS_OPENCV_BUILD_TESTS} CACHE BOOL "Build OpenCV tests" FORCE)
    set(BUILD_PERF_TESTS ${KSTARS_PREVIOUS_OPENCV_BUILD_PERF_TESTS} CACHE BOOL "Build OpenCV performance tests" FORCE)
    set(BUILD_EXAMPLES ${KSTARS_PREVIOUS_OPENCV_BUILD_EXAMPLES} CACHE BOOL "Build OpenCV examples" FORCE)
    set(BUILD_JAVA ${KSTARS_PREVIOUS_OPENCV_BUILD_JAVA} CACHE BOOL "Build OpenCV Java bindings" FORCE)
    set(BUILD_PYTHON ${KSTARS_PREVIOUS_OPENCV_BUILD_PYTHON} CACHE BOOL "Build OpenCV Python bindings" FORCE)
    set(WITH_FFMPEG ${KSTARS_PREVIOUS_OPENCV_WITH_FFMPEG} CACHE BOOL "Build OpenCV FFmpeg support" FORCE)
    set(WITH_GSTREAMER ${KSTARS_PREVIOUS_OPENCV_WITH_GSTREAMER} CACHE BOOL "Build OpenCV GStreamer support" FORCE)
    set(WITH_GTK ${KSTARS_PREVIOUS_OPENCV_WITH_GTK} CACHE BOOL "Build OpenCV GTK support" FORCE)
    set(WITH_IPP ${KSTARS_PREVIOUS_OPENCV_WITH_IPP} CACHE BOOL "Build OpenCV IPP support" FORCE)
    set(WITH_ITT ${KSTARS_PREVIOUS_OPENCV_WITH_ITT} CACHE BOOL "Build OpenCV ITT support" FORCE)
    set(WITH_JASPER ${KSTARS_PREVIOUS_OPENCV_WITH_JASPER} CACHE BOOL "Build OpenCV Jasper support" FORCE)
    set(WITH_OPENCL ${KSTARS_PREVIOUS_OPENCV_WITH_OPENCL} CACHE BOOL "Build OpenCV OpenCL support" FORCE)
    set(WITH_OPENEXR ${KSTARS_PREVIOUS_OPENCV_WITH_OPENEXR} CACHE BOOL "Build OpenCV OpenEXR support" FORCE)
    set(WITH_OPENJPEG ${KSTARS_PREVIOUS_OPENCV_WITH_OPENJPEG} CACHE BOOL "Build OpenCV OpenJPEG support" FORCE)
    set(WITH_PROTOBUF ${KSTARS_PREVIOUS_OPENCV_WITH_PROTOBUF} CACHE BOOL "Build OpenCV Protobuf support" FORCE)
    set(WITH_QT ${KSTARS_PREVIOUS_OPENCV_WITH_QT} CACHE BOOL "Build OpenCV Qt integration" FORCE)
    set(WITH_TIFF ${KSTARS_PREVIOUS_OPENCV_WITH_TIFF} CACHE BOOL "Build OpenCV TIFF support" FORCE)
    set(WITH_WEBP ${KSTARS_PREVIOUS_OPENCV_WITH_WEBP} CACHE BOOL "Build OpenCV WebP support" FORCE)
else()
    find_package(OpenCV 5 QUIET COMPONENTS core imgcodecs calib photo)
    if(NOT OpenCV_FOUND)
        find_package(OpenCV 4.6.0...<5.0 QUIET COMPONENTS core imgcodecs calib3d photo)
    endif()
    if(NOT OpenCV_FOUND)
        message(FATAL_ERROR "OpenCV >= 4.6.0 (4.x or 5.x) is required but was not found.")
    endif()
endif()
set_package_properties(OpenCV PROPERTIES DESCRIPTION "OpenCV library" URL "https://opencv.org" TYPE REQUIRED PURPOSE "Standard library of image processing functions.")
include_directories(SYSTEM ${OpenCV_INCLUDE_DIRS})

## OpenGL
find_package(OpenGL)
set_package_properties(OpenGL PROPERTIES DESCRIPTION "Open Graphics Library" URL "https://www.opengl.org/" TYPE OPTIONAL PURPOSE "Support for hardware rendering in KStars.")

## Sentry
if(ENABLE_SENTRY)
    find_package(Sentry)    
    MACRO_BOOL_TO_01(Sentry_FOUND HAVE_SENTRY)
    set_package_properties(Sentry PROPERTIES DESCRIPTION "Sentry crash reporting SDK" URL "https://sentry.io" TYPE OPTIONAL PURPOSE "Provides crash reporting and error tracking for KStars.")
endif()

add_definitions(-DQT_USE_FAST_CONCATENATION -DQT_USE_FAST_OPERATOR_PLUS)
add_definitions(-DQT_NO_URL_CAST_FROM_STRING)
if (CMAKE_BUILD_TYPE STREQUAL "Debug" AND NOT WIN32)
  add_definitions(-DQT_STRICT_ITERATORS)
endif()
add_definitions(-DQT_NO_CAST_TO_ASCII)
if (BUILD_TESTING)
  add_definitions(-DKSTARS_BUILD_TESTING=1)
endif()

# Needed for htmesh, and libraw
kde_enable_exceptions()

if (UNIX)
  # Optimize binary size by dropping unneeded symbols at linking stage
  if (${CMAKE_SYSTEM_NAME} MATCHES "Linux")
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -fdata-sections -ffunction-sections")
    set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} -Wl,--gc-sections")
  endif()
endif(UNIX)

# Optimize binary size by dropping unneeded symbols at linking stage
if (ANDROID)
    SET(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -fdata-sections -ffunction-sections -fvisibility=hidden -fvisibility-inlines-hidden")
    SET(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} -Wl,--gc-sections")
endif ()

# Add security (hardening flags)
IF (UNIX OR APPLE OR ANDROID)
    SET(SEC_COMP_FLAGS "${SEC_COMP_FLAGS} -fstack-protector-all -Wcast-align -fPIE")
    # This is ill-defined, but I searched for a solution for quite a long time to no avail
    # - FORTIFY_SOURCE generates a warning when there is no code optimization, and warnings will become errors at some point
    # - Checking the build type in CMakeLists.txt is a bad practice, it is better to use generator expressions when importing targets
    # - CMake modules do not expand cmake generator expressions when testing for a system/compiler feature
    # - Testing CMAKE_BUILD_TYPE does not work well with multi-configuration generators, but those do not fill CMAKE_BUILD_TYPE
    # - The "right" way to write this is "$<$<NOT:$<CONFIG:Debug>>:-D_FORTIFY_SOURCE=2>", but it fails the build configuration
    IF (NOT CMAKE_BUILD_TYPE STREQUAL "Debug")
        SET(SEC_COMP_FLAGS "${SEC_COMP_FLAGS} -D_FORTIFY_SOURCE=2")
    ENDIF (NOT CMAKE_BUILD_TYPE STREQUAL "Debug")
    IF (NOT ANDROID AND NOT CMAKE_CXX_COMPILER_ID STREQUAL "Clang" AND NOT APPLE)
        SET(SEC_COMP_FLAGS "${SEC_COMP_FLAGS} -Wa,--noexecstack")
    ENDIF ()
    SET(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} ${SEC_COMP_FLAGS}")
    SET(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} ${SEC_COMP_FLAGS}")
    SET(SEC_LINK_FLAGS "")

    include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/modules/CheckNodump.cmake")
    check_nodump(NODUMP_FLAGS)

    IF (NOT APPLE)
        SET(SEC_LINK_FLAGS "${SEC_LINK_FLAGS} ${NODUMP_FLAGS} -Wl,-z,noexecstack -Wl,-z,relro -Wl,-z,now")
    ENDIF ()
    IF (NOT ANDROID AND NOT APPLE)
        SET(SEC_LINK_FLAGS "${SEC_LINK_FLAGS} -pie")
    ENDIF ()
    SET(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} ${SEC_LINK_FLAGS}")
    SET(CMAKE_SHARED_LINKER_FLAGS "${CMAKE_SHARED_LINKER_FLAGS} ${SEC_LINK_FLAGS}")
ENDIF ()

SET(FIX_WARNINGS OFF CACHE BOOL "Enable strict compilation mode to turn compiler warnings to errors")
# Warning, debug and linker flags
IF (UNIX OR APPLE)
    SET(COMP_FLAGS "")
    SET(LINKER_FLAGS "")
    # Verbose warnings and turns all to errors
    SET(COMP_FLAGS "${COMP_FLAGS} -Wall -Wextra")
    IF (FIX_WARNINGS)
        SET(COMP_FLAGS "${COMP_FLAGS} -Werror")
    ENDIF ()
    # Omit problematic warnings
    SET(COMP_FLAGS "${COMP_FLAGS} -Wno-deprecated")
    SET(COMP_FLAGS "${COMP_FLAGS} -Wno-error=pedantic")
    SET(COMP_FLAGS "${COMP_FLAGS} -Wno-error=zero-as-null-pointer-constant")
    SET(COMP_FLAGS "${COMP_FLAGS} -Wno-zero-as-null-pointer-constant")
    SET(COMP_FLAGS "${COMP_FLAGS} -Wno-error=deprecated-declarations")
    SET(COMP_FLAGS "${COMP_FLAGS} -Wno-error=format")
    SET(COMP_FLAGS "${COMP_FLAGS} -Wno-deprecated-declarations")
    IF (CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
        SET(COMP_FLAGS "${COMP_FLAGS} -Wno-unused-but-set-variable")
        SET(COMP_FLAGS "${COMP_FLAGS} -Wno-stringop-truncation")
    ENDIF ()
    IF (CMAKE_CXX_COMPILER_ID STREQUAL "GNU" AND CMAKE_CXX_COMPILER_VERSION VERSION_GREATER 6.9.9)
        SET(COMP_FLAGS "${COMP_FLAGS} -Wno-format-truncation")
    ENDIF ()
    IF (CMAKE_CXX_COMPILER_ID STREQUAL "AppleClang")
        SET(COMP_FLAGS "${COMP_FLAGS} -Wno-nonnull -Wno-deprecated-declarations")
    ENDIF ()
    IF (BUILD_KSTARS_LITE AND "${CMAKE_CXX_COMPILER_ID}" STREQUAL "Clang")
        SET(COMP_FLAGS "${COMP_FLAGS} -Wno-overloaded-virtual")
    ENDIF ()

    SET(COMP_FLAGS "${COMP_FLAGS} -g")

    # Note: The following flags are problematic on older systems with gcc 4.8
    IF (CMAKE_CXX_COMPILER_ID STREQUAL "Clang" OR (CMAKE_CXX_COMPILER_ID STREQUAL "GNU" AND CMAKE_CXX_COMPILER_VERSION VERSION_GREATER 4.9.9))
        IF (CMAKE_CXX_COMPILER_ID STREQUAL "Clang" OR CMAKE_CXX_COMPILER_ID STREQUAL "AppleClang")
            SET(COMP_FLAGS "${COMP_FLAGS} -Wno-unused-command-line-argument")
        ENDIF ()
        FIND_PROGRAM(LDGOLD_FOUND ld.gold)
        SET(LDGOLD_SUPPORT OFF CACHE BOOL "Enable ld.gold support")
        # Optional ld.gold is 2x faster than normal ld
        IF (LDGOLD_FOUND AND LDGOLD_SUPPORT MATCHES ON AND NOT APPLE AND NOT CMAKE_SYSTEM_PROCESSOR MATCHES arm)
            SET(LINKER_FLAGS "${LINKER_FLAGS} -fuse-ld=gold")
            # We have Gsl library what is a special case for linking:
            # The gsl library must be linked with cblas. There are two alternatives for this: libcblas or libgslcblas.
            # For example, CMake gets the GSL_LIBRARIES linking flags from the pkgconfig (gsl.pc) file on Ubuntu.
            # This file defines -lgsl -lglscblas for linking flags and if KStars is compiled with Clang, the linker
            # finds out magically that KStars must be linked against glscblas library, but gslcblas is omitted in linking
            # stage if KStars is built with gcc. The linker must be instructed explicitly to link against all libraries
            # passed on command line by -Wl,--no-as-needed.
            SET(LINKER_FLAGS "${LINKER_FLAGS} -Wl,--no-as-needed")
            # Use Identical Code Folding
            SET(COMP_FLAGS "${COMP_FLAGS} -ffunction-sections")
            SET(LINKER_FLAGS "${LINKER_FLAGS} -Wl,--icf=safe")
            # Compress the debug sections
            # Note: Before valgrind 3.12.0, patch should be applied for valgrind (https://bugs.kde.org/show_bug.cgi?id=303877)
            IF (NOT APPLE AND NOT ANDROID AND NOT CMAKE_SYSTEM_PROCESSOR MATCHES arm AND NOT CMAKE_CXX_CLANG_TIDY)
                SET(COMP_FLAGS "${COMP_FLAGS} -Wa,--compress-debug-sections")
                SET(LINKER_FLAGS "${LINKER_FLAGS} -Wl,--compress-debug-sections=zlib")
            ENDIF ()
        ENDIF ()
    ENDIF ()

    # Apply the flags. Strip any previously cached C++-only warning options from
    # C flags so re-configuring an existing build directory stays clean.
    string(REPLACE "-Wno-deprecated-literal-operator" "" CMAKE_C_FLAGS "${CMAKE_C_FLAGS}")
    SET(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} ${COMP_FLAGS}")
    SET(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} ${COMP_FLAGS} -Wno-deprecated-literal-operator")
    SET(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} ${LINKER_FLAGS}")
    SET(CMAKE_SHARED_LINKER_FLAGS "${CMAKE_SHARED_LINKER_FLAGS} ${LINKER_FLAGS}")
ENDIF ()

# Sanitizer support
SET(SANITIZERS OFF CACHE BOOL "Sanitizer support for gcc and Clang")
IF (SANITIZERS AND
    ((UNIX AND (CMAKE_CXX_COMPILER_ID STREQUAL "Clang") OR CMAKE_COMPILER_IS_GNUCXX) OR
     (APPLE AND (CMAKE_CXX_COMPILER_ID STREQUAL "AppleClang" OR CMAKE_COMPILER_IS_GNUCXX))))
    SET(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -fsanitize=address,undefined -fno-omit-frame-pointer")
    SET(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -fsanitize=address,undefined -fno-omit-frame-pointer")
    SET(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} -fsanitize=address,undefined -fno-omit-frame-pointer")
    SET(CMAKE_SHARED_LINKER_FLAGS "${CMAKE_SHARED_LINKER_FLAGS} -fsanitize=address,undefined -fno-omit-frame-pointer")
ENDIF ()

# Unity build support
SET(UNITY_BUILD OFF CACHE BOOL "Enable Unity Build")
INCLUDE(UnityBuild)

configure_file(
    ${CMAKE_CURRENT_SOURCE_DIR}/config-kstars.h.cmake
    ${CMAKE_CURRENT_BINARY_DIR}/config-kstars.h
)

configure_file(${CMAKE_CURRENT_SOURCE_DIR}/kstars/version.h.cmake
               ${CMAKE_CURRENT_BINARY_DIR}/kstars/version.h )

# let our config.h be found first in any case
include_directories (BEFORE ${CMAKE_CURRENT_BINARY_DIR})

# add some utility headers
include_directories(utils)

add_subdirectory(kstars)
add_subdirectory(datahandlers)

IF (NOT ANDROID)
    IF (BUILD_TESTING)
    enable_testing(true)
    add_subdirectory(Tests)
    ENDIF()
    ki18n_install(po)
ENDIF ()

if(NOT APPLE) #This is not used on MacOS
    install(FILES org.kde.kstars.appdata.xml DESTINATION ${KDE_INSTALL_METAINFODIR})
endif(NOT APPLE)

feature_summary(WHAT ALL FATAL_ON_MISSING_REQUIRED_PACKAGES)

# Code formatting helper (see README.md "Code Style")
find_program(ASTYLE_EXECUTABLE astyle)
if(ASTYLE_EXECUTABLE)
    add_custom_target(astyle
        COMMAND bash ${CMAKE_SOURCE_DIR}/tools/run_astyle.sh
        WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
        COMMENT "Formatting sources with astyle"
        VERBATIM
    )
else()
    add_custom_target(astyle
        COMMAND ${CMAKE_COMMAND} -E echo "astyle not found; install Artistic Style to use this target."
        VERBATIM
    )
endif()

# Only build kauth for Linux
# JM 2018-09-26: KAuth is disabled due to reliability issues.
#if (${CMAKE_SYSTEM_NAME} MATCHES "Linux")
#    # This helper file is generated to download astrometry.net index files.
#    add_executable(kauth_kstars_helper kstars/auxiliary/downloadhelper.cpp  ${helper_mocs})
#    target_link_libraries(kauth_kstars_helper Qt::Core)
#    target_link_libraries(kauth_kstars_helper Qt::Widgets)
#    target_link_libraries(kauth_kstars_helper KF6::Auth)
#    install(TARGETS kauth_kstars_helper DESTINATION ${KAUTH_HELPER_INSTALL_DIR})
#    kauth_install_helper_files(kauth_kstars_helper org.kde.kauth.kstars root)
#    kauth_install_actions(org.kde.kauth.kstars org.kde.kauth.kstars.actions)
#ENDIF ()

# Final package generation
if ("${CMAKE_TOOLCHAIN_FILE}" MATCHES "android.toolchain.cmake$")
    set(EXPORT_DIR "${CMAKE_BINARY_DIR}/packaging/android/kstars_build_apk/")
    set(ANDROID_APK_DIR "${CMAKE_SOURCE_DIR}/packaging/android/apk/")
    set(EXECUTABLE_DESTINATION_PATH "${EXPORT_DIR}/libs/armeabi-v7a/libkstars.so")
    set(ANDROID_NDK $ENV{CMAKE_ANDROID_NDK})
    set(ANDROID_SDK_ROOT $ENV{ANDROID_SDK_ROOT})
    set(ANDROID_API_LEVEL $ENV{ANDROID_API_LEVEL})
    set(ANDROID_TOOLCHAIN arm-linux-androideabi)
    set(ANDROID_GCC_VERSION 4.9)
    set(ANDROID_ABI armeabi-v7a)
    set(_HOST "${CMAKE_HOST_SYSTEM_NAME}-${CMAKE_HOST_SYSTEM_PROCESSOR}")
    string(TOLOWER "${_HOST}" _HOST)
    set(ANDROID_SDK_BUILD_TOOLS_REVISION 21.1.1)
    set(ANDROID_KEYSTORE $ENV{ANDROID_KEYSTORE})
    set(ANDROID_KEYSTORE_ALIAS $ENV{ANDROID_KEYSTORE_ALIAS})
    configure_file("${CMAKE_SOURCE_DIR}/packaging/android/deployment-file.json.in" "${CMAKE_BINARY_DIR}/packaging/android/kstars-deployment.json.in")


    add_custom_target(create-apk-debug-kstars
        COMMAND cmake -E echo "Generating $<TARGET_NAME:kstars> with $<TARGET_FILE_DIR:Qt6::qmake>/androiddeployqt"
        COMMAND cmake -E remove_directory "${EXPORT_DIR}"
        COMMAND cmake -E copy_directory "${CMAKE_SOURCE_DIR}/packaging/android/apk" "${EXPORT_DIR}"
        COMMAND cmake -E copy "$<TARGET_FILE:kstars>" "${EXECUTABLE_DESTINATION_PATH}"
        COMMAND cmake -DINPUT_FILE="${CMAKE_BINARY_DIR}/packaging/android/kstars-deployment.json.in" -DOUTPUT_FILE="${CMAKE_BINARY_DIR}/packaging/android/kstars-deployment.json" "-DTARGET_DIR=${CMAKE_BINARY_DIR}/kstars" "-DTARGET_NAME=kstars" "-DEXPORT_DIR=${CMAKE_INSTALL_PREFIX}" -P ${CMAKE_SOURCE_DIR}/packaging/android/specifydependencies.cmake
        COMMAND $<TARGET_FILE_DIR:Qt6::qmake>/androiddeployqt --input "${CMAKE_BINARY_DIR}/packaging/android/kstars-deployment.json" --output "${EXPORT_DIR}" --android-platform android-${ANDROID_API_LEVEL} --debug --deployment bundled "\\$(ARGS)"
        )
    add_custom_target(create-apk-release-kstars
        COMMAND cmake -E echo "Generating $<TARGET_NAME:kstars> with $<TARGET_FILE_DIR:Qt6::qmake>/androiddeployqt"
        COMMAND cmake -E remove_directory "${EXPORT_DIR}"
        COMMAND cmake -E copy_directory "${CMAKE_SOURCE_DIR}/packaging/android/apk" "${EXPORT_DIR}"
        COMMAND cmake -E copy "$<TARGET_FILE:kstars>" "${EXECUTABLE_DESTINATION_PATH}"
        COMMAND cmake -DINPUT_FILE="${CMAKE_BINARY_DIR}/packaging/android/kstars-deployment.json.in" -DOUTPUT_FILE="${CMAKE_BINARY_DIR}/packaging/android/kstars-deployment.json" "-DTARGET_DIR=${CMAKE_BINARY_DIR}/kstars" "-DTARGET_NAME=kstars" "-DEXPORT_DIR=${CMAKE_INSTALL_PREFIX}" -P ${CMAKE_SOURCE_DIR}/packaging/android/specifydependencies.cmake
        COMMAND $<TARGET_FILE_DIR:Qt6::qmake>/androiddeployqt --input "${CMAKE_BINARY_DIR}/packaging/android/kstars-deployment.json" --output "${EXPORT_DIR}" --android-platform android-${ANDROID_API_LEVEL} --release --deployment bundled "\\$(ARGS)"
        )
    add_custom_target(install-apk-debug-kstars
        COMMAND adb install -r ${CMAKE_BINARY_DIR}/packaging/android/kstars_build_apk//bin/QtApp-debug.apk
        )

    if (ANDROID_KEYSTORE AND ANDROID_KEYSTORE_ALIAS)
        add_custom_target(sign-apk-kstars
            COMMAND jarsigner -verbose -sigalg SHA1withRSA -digestalg SHA1 -keystore ${ANDROID_KEYSTORE} ${CMAKE_BINARY_DIR}/packaging/android/kstars_build_apk/bin/QtApp-release-unsigned.apk ${ANDROID_KEYSTORE_ALIAS}
            COMMAND rm -rf ${CMAKE_BINARY_DIR}/packaging/android/kstars_build_apk/bin/kstars-signed.apk
            COMMAND zipalign -v 4 ${CMAKE_BINARY_DIR}/packaging/android/kstars_build_apk/bin/QtApp-release-unsigned.apk ${CMAKE_BINARY_DIR}/packaging/android/kstars_build_apk/bin/kstars-signed.apk
            )
    endif ()
endif ()
