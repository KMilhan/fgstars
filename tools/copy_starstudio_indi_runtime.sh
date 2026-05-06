#!/usr/bin/env bash
set -euo pipefail

source_prefix=${1:-.zig-cache/cmake-debug/submodules/indi-runtime/install}
destination=${2:-zig-out}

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

forbidden_runtime_lib_regex='^(libnova|libcfitsio|libgsl|libgslcblas|libXISF|libev|libcurl|libtheora|libtheoradec|libtheoraenc|libogg)'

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
        exit 1
    fi

    printf '%s_core_dependency_surface=repo_owned_or_static\n' "$key"
}

printf 'indi_runtime_bundle=starstudio\n'
printf 'source_prefix=%s\n' "$source_prefix"
printf 'destination=%s\n' "$destination"

if [[ ! -d "$source_prefix" ]]; then
    printf 'missing_indi_runtime_source=%s\n' "$source_prefix" >&2
    exit 1
fi

mkdir -p "$destination/bin" "$destination/lib" "$destination/share"
cp -a "$source_prefix/bin/." "$destination/bin/"
cp -a "$source_prefix/lib/." "$destination/lib/"
mkdir -p "$destination/share/indi"
cp -a "$source_prefix/share/indi/." "$destination/share/indi/"

for binary in "${required_bins[@]}"; do
    path="$destination/bin/$binary"
    if [[ -x "$path" ]]; then
        printf 'bundled_indi_bin=%s\n' "$path"
    else
        printf 'missing_bundled_indi_bin=%s\n' "$path" >&2
        exit 1
    fi

    runpath=$(readelf -d "$path" | awk '/RPATH|RUNPATH/ {print $0}' || true)
    printf 'bundled_indi_runpath=%s %s\n' "$binary" "$runpath"
    if [[ "$runpath" == *".zig-cache"* || "$runpath" == *"/usr/lib"* ]]; then
        printf 'nonportable_bundled_indi_runpath=%s %s\n' "$binary" "$runpath" >&2
        exit 1
    fi

    audit_runtime_links "$path" "bundled_indi_bin_${binary}"
done

for library in "${required_libs[@]}"; do
    path="$destination/lib/$library"
    if [[ -e "$path" ]]; then
        printf 'bundled_indi_lib=%s\n' "$path"
        audit_runtime_links "$path" "bundled_indi_lib_${library}"
    else
        printf 'missing_bundled_indi_lib=%s\n' "$path" >&2
        exit 1
    fi
done

drivers_xml="$destination/share/indi/drivers.xml"
if [[ -f "$drivers_xml" ]] \
   && rg -q '<driver name="CCD Simulator">indi_simulator_ccd</driver>' "$drivers_xml" \
   && rg -q '<driver name="Telescope Simulator">indi_simulator_telescope</driver>' "$drivers_xml" \
   && rg -q '<driver name="GPS Simulator">indi_simulator_gps</driver>' "$drivers_xml"; then
    printf 'bundled_indi_drivers_xml=%s\n' "$drivers_xml"
else
    printf 'missing_bundled_indi_simulator_metadata=%s\n' "$drivers_xml" >&2
    exit 1
fi

printf 'indi_runtime_bundle_status=pass\n'
