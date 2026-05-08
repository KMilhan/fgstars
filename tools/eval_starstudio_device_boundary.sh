#!/usr/bin/env bash

set -euo pipefail

repo_root=${1:-$(pwd)}
scan_root="${repo_root%/}/kstars/starstudio"

printf 'starstudio_device_boundary=begin\n'
printf 'scan_root=%s\n' "${scan_root}"

if [[ ! -d "${scan_root}" ]]; then
    printf 'error=missing_starstudio_source\n' >&2
    exit 1
fi

forbidden_include_pattern='^[[:space:]]*#[[:space:]]*include[[:space:]]*[<"]((kstars/)?(indi|ekos|fitsviewer)/|.*(indistd|indiproperty|indidevice|guimanager|drivermanager|fitsviewer|fitsdata)\.h[>"])'

if rg -n --glob '*.h' --glob '*.cpp' "${forbidden_include_pattern}" "${scan_root}"; then
    printf 'error=starstudio_legacy_device_ui_include\n' >&2
    exit 1
fi

if rg -n --glob '*.h' --glob '*.cpp' '\b(KStars|Ekos|INDI::|ISD::|FITSView|FITSData|GUIManager)\b' "${scan_root}"; then
    printf 'error=starstudio_legacy_device_symbol\n' >&2
    exit 1
fi

printf 'starstudio_device_boundary=pass\n'
