#!/usr/bin/env bash
set -euo pipefail

repo_root=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
cd "$repo_root"

build_dir=${BUILD_DIR:-.zig-cache/cmake-debug}
cache="${build_dir}/CMakeCache.txt"
manifest="third_party/starstudio-dependencies.json"
build_graph=
if [[ -f "${build_dir}/build.ninja" ]]; then
    build_graph="${build_dir}/build.ninja"
elif [[ -f "${build_dir}/Makefile" ]]; then
    build_graph="${build_dir}/Makefile"
fi
fail=0

check_file() {
    local path=$1
    local key=$2

    if [[ ! -e "$path" ]]; then
        printf 'missing_%s=%s\n' "$key" "$path" >&2
        fail=1
        return
    fi

    printf '%s=%s\n' "$key" "$path"
}

printf 'vendored_dependency_surface=starstudio\n'
check_file "$manifest" "manifest"
check_file "third_party/eigen/COPYING.README" "eigen_license_summary"
check_file "third_party/eigen/COPYING.MPL2" "eigen_mpl2_license"
check_file "third_party/eigen/Eigen/Core" "eigen_core_header"
check_file "third_party/patches/eigen/README.md" "eigen_local_patches"
check_file "third_party/erfa/LICENSE" "erfa_license"
check_file "third_party/erfa/src/erfa.h" "erfa_header"
check_file "third_party/erfa/src/erfaversion.c" "erfa_version_source"
check_file "third_party/libnova/COPYING" "libnova_license"
check_file "third_party/libnova/src/libnova/libnova.h" "libnova_header"
check_file "third_party/cfitsio/licenses/License.txt" "cfitsio_license"
check_file "third_party/cfitsio/fitsio.h" "cfitsio_header"
check_file "third_party/wcslib/COPYING.LESSER" "wcslib_lgpl_license"
check_file "third_party/wcslib/C/wcs.h" "wcslib_header"
check_file "third_party/libxisf/LICENSE" "libxisf_license"
check_file "third_party/libxisf/libxisf.h" "libxisf_header"
check_file "third_party/libraw/LICENSE.LGPL" "libraw_lgpl_license"
check_file "third_party/libraw/LICENSE.CDDL" "libraw_cddl_license"
check_file "third_party/libraw/libraw/libraw.h" "libraw_header"
check_file "third_party/patches/libraw/README.md" "libraw_local_patches"
check_file "third_party/stellarsolver/LICENSE" "stellarsolver_license"
check_file "third_party/stellarsolver/stellarsolver/stellarsolver.h" "stellarsolver_header"
check_file "third_party/patches/stellarsolver/README.md" "stellarsolver_local_patches"
check_file "third_party/gsl/COPYING" "gsl_license"
check_file "third_party/gsl/gsl_math.h" "gsl_core_header"
check_file "third_party/patches/gsl/README.md" "gsl_local_patches"
check_file "third_party/opencv/LICENSE" "opencv_license"
check_file "third_party/opencv/modules/core/include/opencv2/core.hpp" "opencv_core_header"
check_file "third_party/patches/opencv/README.md" "opencv_local_patches"
check_file "third_party/libev/LICENSE" "libev_license"
check_file "third_party/libev/ev.h" "libev_header"
check_file "third_party/patches/libev/README.md" "libev_local_patches"
check_file "third_party/fftw/COPYING" "fftw3_license"
check_file "third_party/fftw/api/fftw3.h" "fftw3_header"
check_file "third_party/libxisf/zlib/LICENSE" "zlib_license"
check_file "third_party/libxisf/zlib/zlib.h" "zlib_header"
check_file "third_party/adwaita-fonts/LICENSE" "adwaita_fonts_license"
check_file "third_party/adwaita-fonts/sans/AdwaitaSans-Regular.ttf" "adwaita_sans_regular_font"
check_file "third_party/adwaita-fonts/mono/AdwaitaMono-Regular.ttf" "adwaita_mono_regular_font"

if [[ -f "$cache" ]]; then
    printf 'cmake_cache=%s\n' "$cache"
    if [[ -n "$build_graph" ]]; then
        printf 'build_graph=%s\n' "$build_graph"
    else
        printf 'build_graph=missing\n' >&2
        fail=1
    fi

    if rg -q '^KSTARS_USE_VENDORED_EIGEN:BOOL=ON$' "$cache"; then
        printf 'vendored_eigen_config=on\n'
    else
        printf 'vendored_eigen_config=missing_or_off\n' >&2
        fail=1
    fi

    if rg -q '^KSTARS_USE_VENDORED_ERFA:BOOL=ON$' "$cache"; then
        printf 'vendored_erfa_config=on\n'
    else
        printf 'vendored_erfa_config=missing_or_off\n' >&2
        fail=1
    fi

    if rg -q '^KSTARS_USE_VENDORED_NOVA:BOOL=ON$' "$cache"; then
        printf 'vendored_nova_config=on\n'
    else
        printf 'vendored_nova_config=missing_or_off\n' >&2
        fail=1
    fi

    if rg -q '^KSTARS_USE_VENDORED_CFITSIO:BOOL=ON$' "$cache"; then
        printf 'vendored_cfitsio_config=on\n'
    else
        printf 'vendored_cfitsio_config=missing_or_off\n' >&2
        fail=1
    fi

    if rg -q '^KSTARS_USE_VENDORED_WCSLIB:BOOL=ON$' "$cache"; then
        printf 'vendored_wcslib_config=on\n'
    else
        printf 'vendored_wcslib_config=missing_or_off\n' >&2
        fail=1
    fi

    if rg -q '^KSTARS_USE_VENDORED_LIBXISF:BOOL=ON$' "$cache"; then
        printf 'vendored_libxisf_config=on\n'
    else
        printf 'vendored_libxisf_config=missing_or_off\n' >&2
        fail=1
    fi

    if rg -q '^KSTARS_USE_VENDORED_LIBRAW:BOOL=ON$' "$cache"; then
        printf 'vendored_libraw_config=on\n'
    else
        printf 'vendored_libraw_config=missing_or_off\n' >&2
        fail=1
    fi

    if rg -q '^KSTARS_USE_VENDORED_STELLARSOLVER:BOOL=ON$' "$cache"; then
        printf 'vendored_stellarsolver_config=on\n'
    else
        printf 'vendored_stellarsolver_config=missing_or_off\n' >&2
        fail=1
    fi

    if rg -q '^KSTARS_USE_VENDORED_GSL:BOOL=ON$' "$cache"; then
        printf 'vendored_gsl_config=on\n'
    else
        printf 'vendored_gsl_config=missing_or_off\n' >&2
        fail=1
    fi

    if rg -q '^KSTARS_USE_VENDORED_OPENCV:BOOL=ON$' "$cache"; then
        printf 'vendored_opencv_config=on\n'
    else
        printf 'vendored_opencv_config=missing_or_off\n' >&2
        fail=1
    fi

    if rg -q '^KSTARS_USE_VENDORED_LIBEV:BOOL=ON$' "$cache"; then
        printf 'vendored_libev_config=on\n'
    else
        printf 'vendored_libev_config=missing_or_off\n' >&2
        fail=1
    fi

    if rg -q '^KSTARS_USE_VENDORED_FFTW3:BOOL=ON$' "$cache"; then
        printf 'vendored_fftw3_config=on\n'
    else
        printf 'vendored_fftw3_config=missing_or_off\n' >&2
        fail=1
    fi

    if rg -q '^KSTARS_USE_VENDORED_ZLIB:BOOL=ON$' "$cache"; then
        printf 'vendored_zlib_config=on\n'
    else
        printf 'vendored_zlib_config=missing_or_off\n' >&2
        fail=1
    fi

    if rg -q '^(ERFA($|_)|PC_ERFA|pkgcfg_lib_PC_ERFA|FIND_PACKAGE_MESSAGE_DETAILS_ERFA).*[/\[]/usr/(include|lib|lib64)' "$cache"; then
        printf 'system_erfa_cache_refs_begin\n' >&2
        rg -n '^(ERFA($|_)|PC_ERFA|pkgcfg_lib_PC_ERFA|FIND_PACKAGE_MESSAGE_DETAILS_ERFA).*[/\[]/usr/(include|lib|lib64)' "$cache" >&2 || true
        printf 'system_erfa_cache_refs_end\n' >&2
        fail=1
    else
        printf 'system_erfa_cache_refs=0\n'
    fi

    if rg -q '^(Eigen3($|_)|EIGEN3($|_)|FIND_PACKAGE_MESSAGE_DETAILS_Eigen3).*[/\[]/usr/(include|lib|lib64|share)' "$cache"; then
        printf 'system_eigen_cache_refs_begin\n' >&2
        rg -n '^(Eigen3($|_)|EIGEN3($|_)|FIND_PACKAGE_MESSAGE_DETAILS_Eigen3).*[/\[]/usr/(include|lib|lib64|share)' "$cache" >&2 || true
        printf 'system_eigen_cache_refs_end\n' >&2
        fail=1
    else
        printf 'system_eigen_cache_refs=0\n'
    fi

    if rg -q '^(NOVA($|_)|Nova($|_)|PC_NOVA|PC_Nova|pkgcfg_lib_PC_NOVA|FIND_PACKAGE_MESSAGE_DETAILS_Nova).*[/\[]/usr/(include|lib|lib64)' "$cache"; then
        printf 'system_nova_cache_refs_begin\n' >&2
        rg -n '^(NOVA($|_)|Nova($|_)|PC_NOVA|PC_Nova|pkgcfg_lib_PC_NOVA|FIND_PACKAGE_MESSAGE_DETAILS_Nova).*[/\[]/usr/(include|lib|lib64)' "$cache" >&2 || true
        printf 'system_nova_cache_refs_end\n' >&2
        fail=1
    else
        printf 'system_nova_cache_refs=0\n'
    fi

    if rg -q '^(CFITSIO($|_)|CFitsio($|_)|PC_CFITSIO|pkgcfg_lib_PC_CFITSIO|FIND_PACKAGE_MESSAGE_DETAILS_CFitsio).*[/\[]/usr/(include|lib|lib64)' "$cache"; then
        printf 'system_cfitsio_cache_refs_begin\n' >&2
        rg -n '^(CFITSIO($|_)|CFitsio($|_)|PC_CFITSIO|pkgcfg_lib_PC_CFITSIO|FIND_PACKAGE_MESSAGE_DETAILS_CFitsio).*[/\[]/usr/(include|lib|lib64)' "$cache" >&2 || true
        printf 'system_cfitsio_cache_refs_end\n' >&2
        fail=1
    else
        printf 'system_cfitsio_cache_refs=0\n'
    fi

    if rg -q '^(WCSLIB($|_)|PC_WCSLIB|pkgcfg_lib_PC_WCSLIB|FIND_PACKAGE_MESSAGE_DETAILS_WCSLIB).*[/\[]/usr/(include|lib|lib64)' "$cache"; then
        printf 'system_wcslib_cache_refs_begin\n' >&2
        rg -n '^(WCSLIB($|_)|PC_WCSLIB|pkgcfg_lib_PC_WCSLIB|FIND_PACKAGE_MESSAGE_DETAILS_WCSLIB).*[/\[]/usr/(include|lib|lib64)' "$cache" >&2 || true
        printf 'system_wcslib_cache_refs_end\n' >&2
        fail=1
    else
        printf 'system_wcslib_cache_refs=0\n'
    fi

    if rg -q '^(LibXISF($|_)|PC_LibXISF|pkgcfg_lib_PC_LibXISF|FIND_PACKAGE_MESSAGE_DETAILS_LibXISF).*[/\[]/usr/(include|lib|lib64)' "$cache"; then
        printf 'system_libxisf_cache_refs_begin\n' >&2
        rg -n '^(LibXISF($|_)|PC_LibXISF|pkgcfg_lib_PC_LibXISF|FIND_PACKAGE_MESSAGE_DETAILS_LibXISF).*[/\[]/usr/(include|lib|lib64)' "$cache" >&2 || true
        printf 'system_libxisf_cache_refs_end\n' >&2
        fail=1
    else
        printf 'system_libxisf_cache_refs=0\n'
    fi

    if rg -q '^(LibRaw($|_)|PC_LIBRAW|PC_LIBRAW_R|pkgcfg_lib_PC_LIBRAW|FIND_PACKAGE_MESSAGE_DETAILS_LibRaw).*[/\[]/usr/(include|lib|lib64)' "$cache"; then
        printf 'system_libraw_cache_refs_begin\n' >&2
        rg -n '^(LibRaw($|_)|PC_LIBRAW|PC_LIBRAW_R|pkgcfg_lib_PC_LIBRAW|FIND_PACKAGE_MESSAGE_DETAILS_LibRaw).*[/\[]/usr/(include|lib|lib64)' "$cache" >&2 || true
        printf 'system_libraw_cache_refs_end\n' >&2
        fail=1
    else
        printf 'system_libraw_cache_refs=0\n'
    fi

    if rg -q '^(StellarSolver($|_)|STELLARSOLVER($|_)|PC_STELLARSOLVER|pkgcfg_lib_PC_STELLARSOLVER|FIND_PACKAGE_MESSAGE_DETAILS_StellarSolver).*[/\[]/usr/(include|lib|lib64)' "$cache"; then
        printf 'system_stellarsolver_cache_refs_begin\n' >&2
        rg -n '^(StellarSolver($|_)|STELLARSOLVER($|_)|PC_STELLARSOLVER|pkgcfg_lib_PC_STELLARSOLVER|FIND_PACKAGE_MESSAGE_DETAILS_StellarSolver).*[/\[]/usr/(include|lib|lib64)' "$cache" >&2 || true
        printf 'system_stellarsolver_cache_refs_end\n' >&2
        fail=1
    else
        printf 'system_stellarsolver_cache_refs=0\n'
    fi

    if rg -q '^(GSL($|_)|pkgcfg_lib_GSL|FIND_PACKAGE_MESSAGE_DETAILS_GSL).*([/\[]/usr/include($|[\]])|/usr/include/gsl|/usr/(lib|lib64)/libgsl(cblas)?\.so)' "$cache"; then
        printf 'system_gsl_cache_refs_begin\n' >&2
        rg -n '^(GSL($|_)|pkgcfg_lib_GSL|FIND_PACKAGE_MESSAGE_DETAILS_GSL).*([/\[]/usr/include($|[\]])|/usr/include/gsl|/usr/(lib|lib64)/libgsl(cblas)?\.so)' "$cache" >&2 || true
        printf 'system_gsl_cache_refs_end\n' >&2
        fail=1
    else
        printf 'system_gsl_cache_refs=0\n'
    fi

    if rg -q '^(OpenCV($|_)|FIND_PACKAGE_MESSAGE_DETAILS_OpenCV).*[/\[]/usr/(include|lib|lib64|lib/cmake)' "$cache"; then
        printf 'system_opencv_cache_refs_begin\n' >&2
        rg -n '^(OpenCV($|_)|FIND_PACKAGE_MESSAGE_DETAILS_OpenCV).*[/\[]/usr/(include|lib|lib64|lib/cmake)' "$cache" >&2 || true
        printf 'system_opencv_cache_refs_end\n' >&2
        fail=1
    else
        printf 'system_opencv_cache_refs=0\n'
    fi

    if rg -q '^(LIBEV($|_)|FIND_PACKAGE_MESSAGE_DETAILS_Libev).*[/\[]/usr/(include|lib|lib64)' "$cache"; then
        printf 'system_libev_cache_refs_begin\n' >&2
        rg -n '^(LIBEV($|_)|FIND_PACKAGE_MESSAGE_DETAILS_Libev).*[/\[]/usr/(include|lib|lib64)' "$cache" >&2 || true
        printf 'system_libev_cache_refs_end\n' >&2
        fail=1
    else
        printf 'system_libev_cache_refs=0\n'
    fi

    if rg -q '^(FFTW3($|_)|FIND_PACKAGE_MESSAGE_DETAILS_FFTW3).*[/\[]/usr/(include|lib|lib64)' "$cache"; then
        printf 'system_fftw3_cache_refs_begin\n' >&2
        rg -n '^(FFTW3($|_)|FIND_PACKAGE_MESSAGE_DETAILS_FFTW3).*[/\[]/usr/(include|lib|lib64)' "$cache" >&2 || true
        printf 'system_fftw3_cache_refs_end\n' >&2
        fail=1
    else
        printf 'system_fftw3_cache_refs=0\n'
    fi
else
    printf 'missing_cmake_cache=%s\n' "$cache" >&2
    fail=1
fi

config_header="${build_dir}/config-kstars.h"
if [[ -f "$config_header" ]] && rg -q '^#define HAVE_LIBRAW 1$' "$config_header"; then
    printf 'libraw_feature_contract=enabled\n'
else
    printf 'libraw_feature_contract=missing\n' >&2
    fail=1
fi

if [[ -n "$build_graph" && -f "$build_graph" ]] && rg -q 'kstars_vendored_eigen|third_party/eigen/Eigen/Core' "$build_graph"; then
    printf 'vendored_eigen_build_target=present\n'
else
    printf 'vendored_eigen_build_target=missing\n' >&2
    fail=1
fi

if [[ -n "$build_graph" && -f "$build_graph" ]] && rg -q 'libkstars_vendored_erfa\.a|kstars_vendored_erfa' "$build_graph"; then
    printf 'vendored_erfa_build_target=present\n'
else
    printf 'vendored_erfa_build_target=missing\n' >&2
    fail=1
fi

if [[ -n "$build_graph" && -f "$build_graph" ]] && rg -q 'libkstars_vendored_nova\.a|kstars_vendored_nova' "$build_graph"; then
    printf 'vendored_nova_build_target=present\n'
else
    printf 'vendored_nova_build_target=missing\n' >&2
    fail=1
fi

if [[ -n "$build_graph" && -f "$build_graph" ]] && rg -q 'libcfitsio\.a|kstars_vendored_cfitsio|third_party/cfitsio' "$build_graph"; then
    printf 'vendored_cfitsio_build_target=present\n'
else
    printf 'vendored_cfitsio_build_target=missing\n' >&2
    fail=1
fi

if [[ -n "$build_graph" && -f "$build_graph" ]] && rg -q 'CFITSIO_HAVE_CURL' "$build_graph"; then
    printf 'vendored_cfitsio_curl_support=on\n' >&2
    fail=1
else
    printf 'vendored_cfitsio_curl_support=off\n'
fi

if [[ -n "$build_graph" && -f "$build_graph" ]] && rg -q 'libwcs\.a|kstars_vendored_wcslib|third_party/wcslib' "$build_graph"; then
    printf 'vendored_wcslib_build_target=present\n'
else
    printf 'vendored_wcslib_build_target=missing\n' >&2
    fail=1
fi

if [[ -n "$build_graph" && -f "$build_graph" ]] && rg -q 'libXISF\.a|kstars_vendored_libxisf|third_party/libxisf' "$build_graph"; then
    printf 'vendored_libxisf_build_target=present\n'
else
    printf 'vendored_libxisf_build_target=missing\n' >&2
    fail=1
fi

if [[ -n "$build_graph" && -f "$build_graph" ]] && rg -q 'libkstars_vendored_libraw\.a|kstars_vendored_libraw|third_party/libraw' "$build_graph"; then
    printf 'vendored_libraw_build_target=present\n'
else
    printf 'vendored_libraw_build_target=missing\n' >&2
    fail=1
fi

if [[ -n "$build_graph" && -f "$build_graph" ]] && rg -q 'libstellarsolver6\.a|kstars_vendored_stellarsolver|third_party/stellarsolver' "$build_graph"; then
    printf 'vendored_stellarsolver_build_target=present\n'
else
    printf 'vendored_stellarsolver_build_target=missing\n' >&2
    fail=1
fi

if [[ -n "$build_graph" && -f "$build_graph" ]] && rg -q 'libgsl(cblas)?\.a|kstars_vendored_gsl|third_party/gsl' "$build_graph"; then
    printf 'vendored_gsl_build_target=present\n'
else
    printf 'vendored_gsl_build_target=missing\n' >&2
    fail=1
fi

if [[ -n "$build_graph" && -f "$build_graph" ]] && rg -q 'libopencv_(core|imgproc|imgcodecs|calib3d|photo)\.a|kstars_vendored_opencv|third_party/opencv' "$build_graph"; then
    printf 'vendored_opencv_build_target=present\n'
else
    printf 'vendored_opencv_build_target=missing\n' >&2
    fail=1
fi

if [[ -n "$build_graph" && -f "$build_graph" ]] && rg -q 'libev\.a|kstars_vendored_libev|third_party/libev' "$build_graph"; then
    printf 'vendored_libev_build_target=present\n'
else
    printf 'vendored_libev_build_target=missing\n' >&2
    fail=1
fi

if [[ -n "$build_graph" && -f "$build_graph" ]] && rg -q 'libfftw3\.a|kstars_vendored_fftw3|third_party/fftw' "$build_graph"; then
    printf 'vendored_fftw3_build_target=present\n'
else
    printf 'vendored_fftw3_build_target=missing\n' >&2
    fail=1
fi

if [[ -n "$build_graph" && -f "$build_graph" ]] && rg -q 'libkstars_vendored_zlib\.a|kstars_vendored_zlib|third_party/libxisf/zlib' "$build_graph"; then
    printf 'vendored_zlib_build_target=present\n'
else
    printf 'vendored_zlib_build_target=missing\n' >&2
    fail=1
fi

if [[ -n "$build_graph" && -f "$build_graph" ]] && rg -q '/usr/(lib|lib64)/liberfa\.so|/usr/include([^[:alnum:]_./-]|$)' "$build_graph"; then
    printf 'system_erfa_ninja_refs_begin\n' >&2
    rg -n '/usr/(lib|lib64)/liberfa\.so|/usr/include([^[:alnum:]_./-]|$)' "$build_graph" >&2 || true
    printf 'system_erfa_ninja_refs_end\n' >&2
    fail=1
else
    printf 'system_erfa_ninja_refs=0\n'
fi

if [[ -n "$build_graph" && -f "$build_graph" ]] && rg -q '/usr/include/eigen3|/usr/share/eigen3|/usr/(lib|lib64)/cmake/eigen3' "$build_graph"; then
    printf 'system_eigen_ninja_refs_begin\n' >&2
    rg -n '/usr/include/eigen3|/usr/share/eigen3|/usr/(lib|lib64)/cmake/eigen3' "$build_graph" >&2 || true
    printf 'system_eigen_ninja_refs_end\n' >&2
    fail=1
else
    printf 'system_eigen_ninja_refs=0\n'
fi

if [[ -n "$build_graph" && -f "$build_graph" ]] && rg -q '/usr/(lib|lib64)/libnova\.so|/usr/include/libnova' "$build_graph"; then
    printf 'system_nova_ninja_refs_begin\n' >&2
    rg -n '/usr/(lib|lib64)/libnova\.so|/usr/include/libnova' "$build_graph" >&2 || true
    printf 'system_nova_ninja_refs_end\n' >&2
    fail=1
else
    printf 'system_nova_ninja_refs=0\n'
fi

if [[ -n "$build_graph" && -f "$build_graph" ]] && rg -q '/usr/(lib|lib64)/libcfitsio\.so|/usr/include/fitsio\.h|/usr/include/cfitsio' "$build_graph"; then
    printf 'system_cfitsio_ninja_refs_begin\n' >&2
    rg -n '/usr/(lib|lib64)/libcfitsio\.so|/usr/include/fitsio\.h|/usr/include/cfitsio' "$build_graph" >&2 || true
    printf 'system_cfitsio_ninja_refs_end\n' >&2
    fail=1
else
    printf 'system_cfitsio_ninja_refs=0\n'
fi

if [[ -n "$build_graph" && -f "$build_graph" ]] && rg -q '/usr/(lib|lib64)/libwcs\.so|/usr/include/wcslib' "$build_graph"; then
    printf 'system_wcslib_ninja_refs_begin\n' >&2
    rg -n '/usr/(lib|lib64)/libwcs\.so|/usr/include/wcslib' "$build_graph" >&2 || true
    printf 'system_wcslib_ninja_refs_end\n' >&2
    fail=1
else
    printf 'system_wcslib_ninja_refs=0\n'
fi

if [[ -n "$build_graph" && -f "$build_graph" ]] && rg -q '/usr/(lib|lib64)/libXISF\.so|/usr/include/libxisf\.h' "$build_graph"; then
    printf 'system_libxisf_ninja_refs_begin\n' >&2
    rg -n '/usr/(lib|lib64)/libXISF\.so|/usr/include/libxisf\.h' "$build_graph" >&2 || true
    printf 'system_libxisf_ninja_refs_end\n' >&2
    fail=1
else
    printf 'system_libxisf_ninja_refs=0\n'
fi

if [[ -n "$build_graph" && -f "$build_graph" ]] && rg -q '/usr/(lib|lib64)/libraw(_r)?\.so|/usr/include/libraw' "$build_graph"; then
    printf 'system_libraw_ninja_refs_begin\n' >&2
    rg -n '/usr/(lib|lib64)/libraw(_r)?\.so|/usr/include/libraw' "$build_graph" >&2 || true
    printf 'system_libraw_ninja_refs_end\n' >&2
    fail=1
else
    printf 'system_libraw_ninja_refs=0\n'
fi

if [[ -n "$build_graph" && -f "$build_graph" ]] && rg -q '/usr/(lib|lib64)/libstellarsolver[^/[:space:]]*\.so|/usr/include/libstellarsolver' "$build_graph"; then
    printf 'system_stellarsolver_ninja_refs_begin\n' >&2
    rg -n '/usr/(lib|lib64)/libstellarsolver[^/[:space:]]*\.so|/usr/include/libstellarsolver' "$build_graph" >&2 || true
    printf 'system_stellarsolver_ninja_refs_end\n' >&2
    fail=1
else
    printf 'system_stellarsolver_ninja_refs=0\n'
fi

if [[ -n "$build_graph" && -f "$build_graph" ]] && rg -q '/usr/include/gsl|/usr/(lib|lib64)/libgsl(cblas)?\.so' "$build_graph"; then
    printf 'system_gsl_ninja_refs_begin\n' >&2
    rg -n '/usr/include/gsl|/usr/(lib|lib64)/libgsl(cblas)?\.so' "$build_graph" >&2 || true
    printf 'system_gsl_ninja_refs_end\n' >&2
    fail=1
else
    printf 'system_gsl_ninja_refs=0\n'
fi

if [[ -n "$build_graph" && -f "$build_graph" ]] && rg -q '/usr/include/opencv4|/usr/(lib|lib64)/libopencv_[^/[:space:]]*\.so|-lopencv_' "$build_graph"; then
    printf 'system_opencv_ninja_refs_begin\n' >&2
    rg -n '/usr/include/opencv4|/usr/(lib|lib64)/libopencv_[^/[:space:]]*\.so|-lopencv_' "$build_graph" >&2 || true
    printf 'system_opencv_ninja_refs_end\n' >&2
    fail=1
else
    printf 'system_opencv_ninja_refs=0\n'
fi

if [[ -n "$build_graph" && -f "$build_graph" ]] && rg -q '/usr/include/ev\.h|/usr/(lib|lib64)/libev\.so|-lev([^[:alnum:]_]|$)' "$build_graph"; then
    printf 'system_libev_ninja_refs_begin\n' >&2
    rg -n '/usr/include/ev\.h|/usr/(lib|lib64)/libev\.so|-lev([^[:alnum:]_]|$)' "$build_graph" >&2 || true
    printf 'system_libev_ninja_refs_end\n' >&2
    fail=1
else
    printf 'system_libev_ninja_refs=0\n'
fi

if [[ -n "$build_graph" && -f "$build_graph" ]] && rg -q '/usr/include/fftw3\.h|/usr/(lib|lib64)/libfftw3\.so|-lfftw3([^[:alnum:]_]|$)' "$build_graph"; then
    printf 'system_fftw3_ninja_refs_begin\n' >&2
    rg -n '/usr/include/fftw3\.h|/usr/(lib|lib64)/libfftw3\.so|-lfftw3([^[:alnum:]_]|$)' "$build_graph" >&2 || true
    printf 'system_fftw3_ninja_refs_end\n' >&2
    fail=1
else
    printf 'system_fftw3_ninja_refs=0\n'
fi

if [[ "$fail" -eq 0 ]]; then
    printf 'status=pass\n'
else
    printf 'status=fail\n'
fi

exit "$fail"
