#!/usr/bin/env bash

set -euo pipefail

repo_root=${1:-$(pwd)}
starstudio_root="${repo_root%/}/kstars/starstudio"
zig_root="${repo_root%/}/starstudio-zig"

printf 'starstudio_process_boundary_contract=begin\n'
printf 'starstudio_root=%s\n' "${starstudio_root}"

contract_sources=(
    "${starstudio_root}/boundary_state.h"
    "${starstudio_root}/boundary_state.cpp"
)

for source in "${contract_sources[@]}"; do
    if [[ ! -f "${source}" ]]; then
        printf 'error=missing_process_boundary_contract_source source=%s\n' "${source}" >&2
        exit 1
    fi
done

forbidden_include_pattern='^[[:space:]]*#[[:space:]]*include[[:space:]]*[<"]((kstars/)?(indi|ekos|fitsviewer)/|.*(qwidget|qobject|kstars|ekos|indistd|indiproperty|indidevice|guimanager|drivermanager|fitsviewer|fitsdata)\.h[>"])'

if rg -n "${forbidden_include_pattern}" "${contract_sources[@]}"; then
    printf 'error=process_boundary_contract_owning_ui_include\n' >&2
    exit 1
fi

if rg -n '\b(QObject|QWidget|KStars|Ekos|INDI::|ISD::|FITSView|FITSData|GUIManager|std::shared_ptr|std::unique_ptr)\b' "${contract_sources[@]}"; then
    printf 'error=process_boundary_contract_owning_symbol\n' >&2
    exit 1
fi

if ! rg -n 'starstudio\.process-boundary-state\.v1' "${contract_sources[@]}" >/dev/null; then
    printf 'error=missing_process_boundary_schema\n' >&2
    exit 1
fi

if [[ -d "${zig_root}" ]]; then
    printf 'zig_root=%s\n' "${zig_root}"
    if rg -n '\b(QString|QObject|QWidget|KStars|Ekos|INDI::|ISD::|FITSView|FITSData|GUIManager)\b' "${zig_root}"; then
        printf 'error=zig_experiment_reaches_cpp_qt_or_legacy_ownership\n' >&2
        exit 1
    fi
fi

printf 'starstudio_process_boundary_contract=pass\n'
