#!/usr/bin/env bash
set -euo pipefail

REPO_ROOT=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
cd "$REPO_ROOT"

fail_on_violation=0

if [[ "${1:-}" == "--fail-on-violation" ]]; then
    fail_on_violation=1
elif [[ $# -gt 0 ]]; then
    printf 'usage: %s [--fail-on-violation]\n' "$0" >&2
    exit 2
fi

tmp=$(mktemp)
trap 'rm -f "$tmp"' EXIT

legacy_link=0
if rg -q 'target_link_libraries\((starstudio|starstudio_[A-Za-z0-9_]+)[^\n]*KStarsLib' \
    kstars/CMakeLists.txt kstars/starstudio/CMakeLists.txt; then
    legacy_link=1
fi

target_surface=starstudio-qt-shell
if [[ "$legacy_link" -eq 1 ]]; then
    target_surface=current-starstudio-plus-kstarslib
    {
        rg -n 'target_link_libraries\((starstudio|starstudio_[A-Za-z0-9_]+|KStarsLib).*KF6::|KF6::' \
            CMakeLists.txt kstars/CMakeLists.txt kstars/starstudio/CMakeLists.txt build.zig || true
        rg -n '#[[:space:]]*include[[:space:]]*[<"][K][A-Za-z0-9_/.-]+[>"]|KLocalizedString|KConfigDialog|KMessageBox|KNotification|KNewStuff|KNS(Core|Widgets|3)?::|kstars\.knsrc|KIO/|KIO::|KDEInstallDirs|ECM|kconfig_add_kcfg_files' \
            kstars CMakeLists.txt build.zig \
            -g '*.h' -g '*.hpp' -g '*.cpp' -g '*.cc' -g '*.cxx' -g 'CMakeLists.txt' -g '*.cmake' || true
    } | sort -u > "$tmp"
else
    {
        rg -n 'target_link_libraries\((starstudio|starstudio_[A-Za-z0-9_]+)[^\n]*KF6::' \
            kstars/CMakeLists.txt kstars/starstudio/CMakeLists.txt build.zig || true
        rg -n 'KF6::|#[[:space:]]*include[[:space:]]*[<"][K][A-Za-z0-9_/.-]+[>"]|KLocalizedString|KConfigDialog|KMessageBox|KNotification|KNewStuff|KNS(Core|Widgets|3)?::|kstars\.knsrc|KIO/|KIO::|KDEInstallDirs|ECM|kconfig_add_kcfg_files|\b(x?i18n)[[:space:]]*\(' \
            kstars/starstudio build.zig \
            -g '*.h' -g '*.hpp' -g '*.cpp' -g '*.cc' -g '*.cxx' -g 'CMakeLists.txt' -g '*.cmake' || true
    } | sort -u > "$tmp"
fi

violation_count=$(wc -l < "$tmp")

printf 'kde_free_check=starstudio\n'
printf 'mode=%s\n' "$([[ "$fail_on_violation" -eq 1 ]] && printf fail || printf report)"
printf 'target_surface=%s\n' "$target_surface"
printf 'starstudio_links_kstarslib=%s\n' "$legacy_link"
printf 'forbidden_refs_count=%s\n' "$violation_count"
printf 'forbidden_refs_begin\n'
cat "$tmp"
printf 'forbidden_refs_end\n'

if [[ "$violation_count" -eq 0 && "$legacy_link" -eq 0 ]]; then
    printf 'status=pass\n'
    exit 0
fi

printf 'status=violations_reported\n'

if [[ "$fail_on_violation" -eq 1 ]]; then
    exit 1
fi
