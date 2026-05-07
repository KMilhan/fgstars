#!/usr/bin/env bash
set -euo pipefail

REPO_ROOT=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
cd "$REPO_ROOT"

if ! command -v zig >/dev/null 2>&1; then
    printf 'missing_tool=zig\n' >&2
    exit 1
fi

if ! git diff --quiet || ! git diff --cached --quiet; then
    printf 'clean_kde_free_build=dirty_worktree\n' >&2
    exit 1
fi

kde_lib_count=0
if command -v ldconfig >/dev/null 2>&1; then
    kde_lib_count=$(ldconfig -p 2>/dev/null | rg -c 'libKF6|libKF5' || true)
fi

if [[ "$kde_lib_count" -gt 0 ]]; then
    printf 'clean_kde_free_build=host_kde_frameworks_detected\n' >&2
    printf 'host_kde_library_count=%s\n' "$kde_lib_count" >&2
    exit 1
fi

tmp_root=${STARSTUDIO_CLEAN_BUILD_ROOT:-$(mktemp -d)}
keep_root=${STARSTUDIO_CLEAN_BUILD_KEEP:-0}
worktree="${tmp_root%/}/fgstars-clean"
log="${tmp_root%/}/starstudio-clean-kde-free-build.log"

if [[ "$keep_root" != 1 ]]; then
    trap 'rm -rf "$tmp_root"' EXIT
fi

rm -rf "$worktree"
mkdir -p "$worktree"

commit=$(git rev-parse --short=12 HEAD)
git archive --format=tar HEAD | tar -xf - -C "$worktree"

printf 'clean_kde_free_build=begin\n'
printf 'clean_kde_free_commit=%s\n' "$commit"
printf 'clean_kde_free_worktree=%s\n' "$worktree"
printf 'clean_kde_free_log=%s\n' "$log"
printf 'host_kde_library_count=%s\n' "$kde_lib_count"

(
    cd "$worktree"
    zig build
) >"$log" 2>&1

if [[ -f "${worktree}/.zig-cache/cmake-debug/CMakeCache.txt" ]]; then
    printf 'legacy_cmake_cache_created=%s\n' "${worktree}/.zig-cache/cmake-debug/CMakeCache.txt" >&2
    exit 1
fi

if rg 'Found KF6|libKF6|KDE Frameworks|ECM|KStars cannot run properly|Critical File Not Found' "$log" \
    | rg -v '/Qt6/3rdparty/extra-cmake-modules/' >/dev/null; then
    printf 'clean_kde_free_log_regression=1\n' >&2
    rg -n 'Found KF6|libKF6|KDE Frameworks|ECM|KStars cannot run properly|Critical File Not Found' "$log" \
        | rg -v '/Qt6/3rdparty/extra-cmake-modules/' >&2 || true
    exit 1
fi

binary="${worktree}/zig-out/bin/starstudio"
if [[ ! -x "$binary" ]]; then
    printf 'missing_clean_kde_free_binary=%s\n' "$binary" >&2
    exit 1
fi

if ldd "$binary" | awk '{print $1}' | rg -q '^libKF6'; then
    printf 'clean_kde_free_runtime_kde=1\n' >&2
    ldd "$binary" | rg 'libKF6' >&2 || true
    exit 1
fi

printf 'clean_kde_free_binary=%s\n' "$binary"
printf 'clean_kde_free_runtime_kde=0\n'
printf 'clean_kde_free_build=pass\n'
