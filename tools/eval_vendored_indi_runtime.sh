#!/usr/bin/env bash
set -euo pipefail

repo_root=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
cd "$repo_root"

build_dir=${BUILD_DIR:-.zig-cache/cmake-debug}
prefix="${build_dir}/submodules/indi-runtime/install"
source_dir="submodules/indi"

required_bins=(
    indiserver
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

required_libs=(
    libindidriver.so
    libindiclient.so
    libindiAlignmentDriver.so
    libindilx200.so
)

forbidden_runtime_lib_regex='^(libnova|libcfitsio|libgsl|libgslcblas|libXISF|libev|libcurl|libjpeg|libfftw3|libz[.]so|libtheora|libtheoradec|libtheoraenc|libogg)'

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

audit_runtime_links() {
    local path=$1
    local key=$2
    local bad_links

    bad_links=$(ldd "$path" | awk -v pattern="$forbidden_runtime_lib_regex" '
        /not found/ { print }
        $1 ~ pattern && $3 ~ "^/usr/(lib|lib64)/" { print }
    ' || true)

    if [[ -n "$bad_links" ]]; then
        printf 'forbidden_%s_system_link_begin\n' "$key" >&2
        printf '%s\n' "$bad_links" >&2
        printf 'forbidden_%s_system_link_end\n' "$key" >&2
        fail=1
    else
        printf '%s_core_dependency_surface=repo_owned_or_static\n' "$key"
    fi
}

printf 'vendored_indi_runtime=starstudio\n'
check_file "$source_dir/CMakeLists.txt" "source_cmake"
check_file "$source_dir/drivers.xml" "source_drivers_xml"
check_file "$prefix/share/indi/drivers.xml" "runtime_drivers_xml"

for binary in "${required_bins[@]}"; do
    path="$prefix/bin/$binary"
    check_file "$path" "runtime_bin_${binary}"
    if [[ -e "$path" && ! -x "$path" ]]; then
        printf 'not_executable=%s\n' "$path" >&2
        fail=1
    elif [[ -x "$path" ]]; then
        audit_runtime_links "$path" "runtime_bin_${binary}"
    fi
done

for library in "${required_libs[@]}"; do
    path="$prefix/lib/$library"
    check_file "$path" "runtime_lib_${library}"
    if [[ -e "$path" ]]; then
        audit_runtime_links "$path" "runtime_lib_${library}"
    fi
done

if rg -q '<driver name="CCD Simulator">indi_simulator_ccd</driver>' "$prefix/share/indi/drivers.xml" \
   && rg -q '<driver name="Telescope Simulator">indi_simulator_telescope</driver>' "$prefix/share/indi/drivers.xml" \
   && rg -q '<driver name="GPS Simulator">indi_simulator_gps</driver>' "$prefix/share/indi/drivers.xml"; then
    printf 'runtime_drivers_xml_simulators=present\n'
else
    printf 'runtime_drivers_xml_simulators=missing\n' >&2
    fail=1
fi

if [[ "$fail" -eq 0 ]]; then
    printf 'status=pass\n'
else
    printf 'status=fail\n'
fi

exit "$fail"
