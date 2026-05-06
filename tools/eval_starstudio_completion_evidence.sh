#!/usr/bin/env bash
set -euo pipefail

REPO_ROOT=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
cd "$REPO_ROOT"

binary="zig-out/bin/starstudio"
log=".artifacts/starstudio-completion-launch.log"
fail=0

printf 'starstudio_completion_evidence=begin\n'

if [[ ! -x "$binary" ]]; then
    printf 'missing_completion_binary=%s\n' "$binary" >&2
    exit 1
fi

printf 'completion_binary=%s\n' "$binary"

tools/eval_kde_free_studio.sh --fail-on-violation
tools/eval_starstudio_zig_native_product.sh "$binary" "zig-out/lib"
tools/eval_starstudio_runtime_contract.sh
tools/eval_starstudio_release_runtime_surface.sh

printf 'completion_ldd_begin\n'
ldd "$binary" | sort
printf 'completion_ldd_end\n'

if ldd "$binary" | awk '{print $1}' | rg -q '^libKF6'; then
    printf 'completion_forbidden_kde_runtime=1\n' >&2
    fail=1
else
    printf 'completion_forbidden_kde_runtime=0\n'
fi

mkdir -p "$(dirname "$log")"

set +e
env -u WAYLAND_DISPLAY -u XDG_SESSION_TYPE QT_QPA_PLATFORM=xcb \
    xvfb-run -a timeout 15s "$binary" >"$log" 2>&1
launch_rc=$?
set -e

printf 'completion_launch_exit=%s\n' "$launch_rc"
printf 'completion_launch_log=%s\n' "$log"

if [[ "$launch_rc" -ne 0 && "$launch_rc" -ne 124 ]]; then
    printf 'completion_launch_unexpected_exit=%s\n' "$launch_rc" >&2
    fail=1
fi

if rg -q 'Critical File Not Found|citydb\.sqlite|KStars cannot run properly|It appears that your setup is broken|Could not load the Qt platform plugin|No shell integration|QFontDatabase: Cannot find font' "$log"; then
    printf 'completion_launch_regression=1\n' >&2
    fail=1
else
    printf 'completion_launch_regression=0\n'
fi

if [[ "$fail" -ne 0 ]]; then
    printf 'starstudio_completion_evidence=fail\n' >&2
    exit 1
fi

printf 'starstudio_completion_evidence=pass\n'
