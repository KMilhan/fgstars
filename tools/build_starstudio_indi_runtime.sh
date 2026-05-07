#!/usr/bin/env bash
set -euo pipefail

repo_root=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
cd "$repo_root"

build_dir=${1:-.zig-cache/cmake-debug}
build_type=${BUILD_TYPE:-Debug}
jobs=${JOBS:-$(nproc)}
deps_build_dir=".zig-cache/starstudio-indi-deps-makefiles"
indi_build_dir="${build_dir%/}/submodules/indi-runtime"
indi_prefix="${indi_build_dir}/install"

dependency_targets=(
    cfitsio
    kstars_vendored_nova
    kstars_vendored_zlib
    kstars_vendored_gsl
    kstars_vendored_libev
    kstars_vendored_fftw3
    XISF
)

indi_targets=(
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
)

printf 'starstudio_indi_runtime_build=begin\n'
printf 'build_dir=%s\n' "$build_dir"
printf 'deps_build_dir=%s\n' "$deps_build_dir"
printf 'indi_build_dir=%s\n' "$indi_build_dir"
printf 'indi_prefix=%s\n' "$indi_prefix"

cmake -S . -B "$deps_build_dir" -G "Unix Makefiles" \
    -DCMAKE_BUILD_TYPE="$build_type" \
    -DFIX_WARNINGS=ON \
    -DBUILD_TESTING=ON

cmake --build "$deps_build_dir" --target "${dependency_targets[@]}" -- -j"$jobs"

rm -rf "$indi_build_dir"
cmake -S submodules/indi -B "$indi_build_dir" \
    -DCMAKE_BUILD_TYPE="$build_type" \
    "-DCMAKE_INSTALL_RPATH=\$ORIGIN/../lib" \
    -DCMAKE_BUILD_WITH_INSTALL_RPATH=ON \
    -DCMAKE_DISABLE_FIND_PACKAGE_OggTheora=TRUE \
    "-DCFITSIO_INCLUDE_DIR=${repo_root}/third_party/cfitsio" \
    "-DCFITSIO_LIBRARIES=${repo_root}/${deps_build_dir}/lib/libcfitsio.a" \
    "-DNOVA_INCLUDE_DIR=${repo_root}/third_party/libnova/src" \
    "-DNOVA_LIBRARIES=${repo_root}/${deps_build_dir}/lib/libkstars_vendored_nova.a" \
    "-DZLIB_INCLUDE_DIR=${repo_root}/third_party/libxisf/zlib" \
    "-DZLIB_LIBRARY=${repo_root}/${deps_build_dir}/lib/libkstars_vendored_zlib.a" \
    "-DZLIB_LIBRARY_RELEASE=${repo_root}/${deps_build_dir}/lib/libkstars_vendored_zlib.a" \
    -DGSL_FOUND=TRUE \
    "-DGSL_ROOT_DIR=${repo_root}/${deps_build_dir}/third_party/gsl-install" \
    "-DGSL_INCLUDE_DIR=${repo_root}/${deps_build_dir}/third_party/gsl-install/include" \
    "-DGSL_INCLUDE_DIRS=${repo_root}/${deps_build_dir}/third_party/gsl-install/include" \
    "-DGSL_LIBRARY=${repo_root}/${deps_build_dir}/third_party/gsl-install/lib/libgsl.a" \
    "-DGSL_LIBRARY_DEBUG=${repo_root}/${deps_build_dir}/third_party/gsl-install/lib/libgsl.a" \
    "-DGSL_CBLAS_LIBRARY=${repo_root}/${deps_build_dir}/third_party/gsl-install/lib/libgslcblas.a" \
    "-DGSL_CBLAS_LIBRARY_DEBUG=${repo_root}/${deps_build_dir}/third_party/gsl-install/lib/libgslcblas.a" \
    "-DGSL_LIBRARIES=${repo_root}/${deps_build_dir}/third_party/gsl-install/lib/libgsl.a;${repo_root}/${deps_build_dir}/third_party/gsl-install/lib/libgslcblas.a;m" \
    "-DLibXISF_INCLUDE_DIR=${repo_root}/third_party/libxisf" \
    "-DLibXISF_LIBRARY=${repo_root}/${deps_build_dir}/lib/libXISF.a" \
    "-DJPEG_INCLUDE_DIR=${repo_root}/.zig-cache/qt-prefix/include/QtJpeg" \
    "-DJPEG_LIBRARY=${repo_root}/.zig-cache/qt-prefix/lib/libQt6BundledLibjpeg.a" \
    "-DFFTW3_INCLUDE_DIR=${repo_root}/${deps_build_dir}/third_party/fftw-prefix/include" \
    "-DFFTW3_LIBRARIES=${repo_root}/${deps_build_dir}/third_party/fftw-prefix/lib/libfftw3.a" \
    "-DLIBEV_INCLUDE_DIR=${repo_root}/${deps_build_dir}/third_party/libev-prefix/include" \
    "-DLIBEV_LIBRARY=${repo_root}/${deps_build_dir}/third_party/libev-prefix/lib/libev.a" \
    -DINDI_BUILD_SERVER=ON \
    -DINDI_BUILD_CLIENT=ON \
    -DINDI_BUILD_QT_CLIENT=OFF \
    -DINDI_BUILD_DRIVERS=ON \
    -DINDI_BUILD_COMMON=ON \
    -DINDI_BUILD_UNITTESTS=OFF \
    -DINDI_BUILD_INTEGTESTS=OFF \
    -DINDI_BUILD_EXAMPLES=OFF \
    -DINDI_BUILD_SHARED=ON \
    -DINDI_BUILD_STATIC=OFF \
    -DINDI_INSTALL_UDEV_RULES=OFF

cmake --build "$indi_build_dir" --target "${indi_targets[@]}" --parallel "$jobs"

scripts/install_vendored_indi_runtime.sh \
    submodules/indi \
    "$indi_build_dir" \
    "$indi_prefix"

BUILD_DIR="$build_dir" tools/eval_vendored_indi_runtime.sh
printf 'starstudio_indi_runtime_build=pass\n'
