#!/usr/bin/env bash

set -euo pipefail

binary=${1:-zig-out/bin/starstudio-zig}
timeout_seconds=${2:-3}

printf 'starstudio_zig_shell_launch=begin\n'
printf 'binary=%s\n' "${binary}"

if [[ ! -x "${binary}" ]]; then
    printf 'error=missing_starstudio_zig_binary\n' >&2
    exit 1
fi

if [[ -z "${DISPLAY:-}" && -z "${WAYLAND_DISPLAY:-}" ]]; then
    printf 'error=missing_graphical_session\n' >&2
    exit 1
fi

set +e
timeout "${timeout_seconds}s" "${binary}"
status=$?
set -e

if [[ "${status}" -ne 0 && "${status}" -ne 124 ]]; then
    printf 'error=starstudio_zig_shell_launch_failed status=%s\n' "${status}" >&2
    exit "${status}"
fi

printf 'starstudio_zig_shell_launch=pass\n'
