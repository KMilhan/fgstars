#!/usr/bin/env bash
set -euo pipefail

repo_root=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
cd "$repo_root"

bundle_root=${1:-zig-out}
bundle_root_abs=$(realpath -m "$bundle_root")
fail=0

forbidden_core_regex='^(libnova|libcfitsio|libgsl|libgslcblas|libXISF|libev|libcurl|libjpeg|libfftw3|libz[.]so|libtheora|libtheoradec|libtheoraenc|libogg)'
forbidden_desktop_runtime_regex='^(libglib-2[.]0|libgobject-2[.]0|libgthread-2[.]0|libgudev-1[.]0|libpcre2-8|libicu|libb2|libmd4c|libzstd|liburing|libxcb-glx)'

declare -A system_libraries=()
declare -A bundled_libraries=()

printf 'release_runtime_surface=starstudio\n'
printf 'bundle_root=%s\n' "$bundle_root"

if [[ ! -d "$bundle_root/bin" || ! -d "$bundle_root/lib" || ! -d "$bundle_root/plugins" || ! -d "$bundle_root/lib/fonts" ]]; then
    printf 'missing_release_runtime_layout=%s\n' "$bundle_root" >&2
    exit 1
fi

for font in AdwaitaSans-Regular.ttf AdwaitaMono-Regular.ttf LICENSE.adwaita-fonts; do
    if [[ -f "${bundle_root}/lib/fonts/${font}" ]]; then
        printf 'release_font_file=%s\n' "${bundle_root}/lib/fonts/${font}"
    else
        printf 'missing_release_font_file=%s\n' "${bundle_root}/lib/fonts/${font}" >&2
        exit 1
    fi
done

mapfile -t elf_paths < <(
    find "$bundle_root/bin" "$bundle_root/lib" "$bundle_root/plugins" -type f | sort | while IFS= read -r path; do
        if file -b "$path" | rg -q 'ELF .* (executable|shared object|pie executable)'; then
            printf '%s\n' "$path"
        fi
    done
)

if [[ "${#elf_paths[@]}" -eq 0 ]]; then
    printf 'missing_release_elf_files=%s\n' "$bundle_root" >&2
    exit 1
fi

parse_ldd_line() {
    local line=$1
    local -n parsed_name_ref=$2
    local -n parsed_path_ref=$3

    parsed_name_ref=
    parsed_path_ref=

    if [[ "$line" == *"not found"* ]]; then
        parsed_name_ref=${line%% *}
        parsed_path_ref="not found"
        return
    fi

    if [[ "$line" =~ ^[[:space:]]*([^[:space:]]+)[[:space:]]+\=\>[[:space:]]+([^[:space:]]+) ]]; then
        parsed_name_ref=${BASH_REMATCH[1]}
        parsed_path_ref=${BASH_REMATCH[2]}
        return
    fi

    if [[ "$line" =~ ^[[:space:]]*(/[^[:space:]]+) ]]; then
        parsed_path_ref=${BASH_REMATCH[1]}
        parsed_name_ref=$(basename "$parsed_path_ref")
    fi
}

for path in "${elf_paths[@]}"; do
    printf 'release_elf=%s\n' "$path"

    while IFS= read -r line; do
        parsed_name=
        parsed_path=
        parse_ldd_line "$line" parsed_name parsed_path

        if [[ -z "$parsed_name" || -z "$parsed_path" || "$parsed_name" == "linux-vdso.so."* ]]; then
            continue
        fi

        if [[ "$parsed_path" == "not found" ]]; then
            printf 'release_missing_link=%s %s\n' "$path" "$parsed_name" >&2
            fail=1
            continue
        fi

        canonical_path=$(realpath -m "$parsed_path")
        if [[ "$canonical_path" == "$bundle_root_abs/"* ]]; then
            bundled_libraries["$parsed_name $canonical_path"]=1
            continue
        fi

        if [[ "$canonical_path" == /usr/lib/* || "$canonical_path" == /usr/lib64/* ]]; then
            system_libraries["$parsed_name $canonical_path"]=1
            if [[ "$parsed_name" == libKF6* ||
                  "$parsed_name" == libQt6* ||
                  "$parsed_name" =~ $forbidden_core_regex ||
                  "$parsed_name" =~ $forbidden_desktop_runtime_regex ]]; then
                printf 'release_forbidden_system_link=%s %s %s\n' "$path" "$parsed_name" "$canonical_path" >&2
                fail=1
            fi
        fi
    done < <(LD_LIBRARY_PATH="$bundle_root_abs/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}" ldd "$path" || true)
done

printf 'release_bundled_libraries_begin\n'
for key in "${!bundled_libraries[@]}"; do
    printf 'release_bundled_library=%s\n' "$key"
done | sort
printf 'release_bundled_libraries_end\n'

printf 'release_system_libraries_begin\n'
for key in "${!system_libraries[@]}"; do
    printf 'release_system_library=%s\n' "$key"
done | sort
printf 'release_system_libraries_end\n'

printf 'release_elf_count=%s\n' "${#elf_paths[@]}"
printf 'release_system_library_count=%s\n' "${#system_libraries[@]}"

if [[ "$fail" -eq 0 ]]; then
    printf 'release_runtime_surface_status=pass\n'
else
    printf 'release_runtime_surface_status=fail\n'
fi

exit "$fail"
