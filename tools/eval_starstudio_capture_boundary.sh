#!/usr/bin/env bash

set -euo pipefail

repo_root=${1:-$(pwd)}
scan_root="${repo_root%/}/kstars/starstudio"

printf 'starstudio_capture_boundary=begin\n'
printf 'scan_root=%s\n' "${scan_root}"

if [[ ! -d "${scan_root}" ]]; then
    printf 'error=missing_starstudio_source\n' >&2
    exit 1
fi

capture_sources=(
    "${scan_root}/capture.h"
    "${scan_root}/capture.cpp"
    "${scan_root}/workspace.h"
    "${scan_root}/workspace.cpp"
)

forbidden_include_pattern='^[[:space:]]*#[[:space:]]*include[[:space:]]*[<"]((kstars/)?(ekos|fitsviewer)/|.*(ekoscapture|capturemodule|fitsviewer|fitsdata)\.h[>"])'

if rg -n "${forbidden_include_pattern}" "${capture_sources[@]}"; then
    printf 'error=starstudio_legacy_capture_ui_include\n' >&2
    exit 1
fi

if rg -n '\b(Ekos|FITSView|FITSData|CaptureProcess|CaptureModule)\b' "${capture_sources[@]}"; then
    printf 'error=starstudio_legacy_capture_symbol\n' >&2
    exit 1
fi

printf 'starstudio_capture_boundary=pass\n'
