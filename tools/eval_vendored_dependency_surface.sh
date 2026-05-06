#!/usr/bin/env bash
set -euo pipefail

repo_root=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
cd "$repo_root"

build_dir=${BUILD_DIR:-.zig-cache/cmake-debug}
cache="${build_dir}/CMakeCache.txt"
manifest="third_party/starstudio-dependencies.json"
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
check_file "third_party/erfa/LICENSE" "erfa_license"
check_file "third_party/erfa/src/erfa.h" "erfa_header"
check_file "third_party/erfa/src/erfaversion.c" "erfa_version_source"

if [[ -f "$cache" ]]; then
    printf 'cmake_cache=%s\n' "$cache"
    if rg -q '^KSTARS_USE_VENDORED_ERFA:BOOL=ON$' "$cache"; then
        printf 'vendored_erfa_config=on\n'
    else
        printf 'vendored_erfa_config=missing_or_off\n' >&2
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
else
    printf 'missing_cmake_cache=%s\n' "$cache" >&2
    fail=1
fi

if [[ -f "${build_dir}/build.ninja" ]] && rg -q 'libkstars_vendored_erfa\.a|kstars_vendored_erfa' "${build_dir}/build.ninja"; then
    printf 'vendored_erfa_build_target=present\n'
else
    printf 'vendored_erfa_build_target=missing\n' >&2
    fail=1
fi

if [[ -f "${build_dir}/build.ninja" ]] && rg -q '/usr/(lib|lib64)/liberfa\.so|/usr/include([^[:alnum:]_./-]|$)' "${build_dir}/build.ninja"; then
    printf 'system_erfa_ninja_refs_begin\n' >&2
    rg -n '/usr/(lib|lib64)/liberfa\.so|/usr/include([^[:alnum:]_./-]|$)' "${build_dir}/build.ninja" >&2 || true
    printf 'system_erfa_ninja_refs_end\n' >&2
    fail=1
else
    printf 'system_erfa_ninja_refs=0\n'
fi

if [[ "$fail" -eq 0 ]]; then
    printf 'status=pass\n'
else
    printf 'status=fail\n'
fi

exit "$fail"
