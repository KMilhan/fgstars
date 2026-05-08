#!/usr/bin/env bash

set -euo pipefail

repo_root=${1:-$(pwd)}
zig_root="${repo_root%/}/starstudio-zig"

printf 'starstudio_zig_boundary=begin\n'
printf 'zig_root=%s\n' "${zig_root}"

if [[ ! -d "${zig_root}" ]]; then
    printf 'error=missing_starstudio_zig_root\n' >&2
    exit 1
fi

mapfile -t zig_sources < <(find "${zig_root}" -type f -name '*.zig' | sort)

if [[ "${#zig_sources[@]}" -eq 0 ]]; then
    printf 'error=missing_starstudio_zig_sources\n' >&2
    exit 1
fi

forbidden_ownership_pattern='\b(QString|QObject|QWidget|QWindow|QApplication|KStars|Ekos|FITSView|FITSData|GUIManager|DriverManager|INDI::|ISD::|INDI_PROPERTY|INDI_DEVICE)\b'
forbidden_import_pattern='@cImport|#include|kstars/|ekos/|fitsviewer/|indi/'

if rg -n "${forbidden_ownership_pattern}" "${zig_sources[@]}"; then
    printf 'error=zig_experiment_owns_qt_kstars_ekos_fits_or_indi_symbol\n' >&2
    exit 1
fi

if rg -n "${forbidden_import_pattern}" "${zig_sources[@]}"; then
    printf 'error=zig_experiment_imports_legacy_or_cpp_boundary\n' >&2
    exit 1
fi

if ! rg -n 'starstudio\.process-boundary-state\.v1' "${zig_sources[@]}" >/dev/null; then
    printf 'error=zig_experiment_missing_process_boundary_schema\n' >&2
    exit 1
fi

if ! rg -n '\bBoundaryState\b' "${zig_sources[@]}" >/dev/null; then
    printf 'error=zig_experiment_missing_boundary_state_value\n' >&2
    exit 1
fi

printf 'starstudio_zig_boundary=pass\n'
