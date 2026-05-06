#!/usr/bin/env bash
# SPDX-FileCopyrightText: 2026 Star Studio contributors
# SPDX-License-Identifier: AGPL-3.0-or-later

set -euo pipefail

root="$(git rev-parse --show-toplevel)"
cd "$root"

cmake_files=$(find . -name 'CMakeLists.txt' -not -path './cmake-build-debug/*' -not -path './.git/*' | wc -l)
automoc_refs=$(rg -n 'CMAKE_AUTOMOC|ki18n_wrap_ui|kconfig_add_kcfg_files|qt6_add_dbus_adaptor|ecm_qt_declare_logging_category|qt6_add_resources' \
  CMakeLists.txt kstars Tests -g 'CMakeLists.txt' -g '!cmake-build-debug/**' | wc -l)
starstudio_refs=$(rg -n 'add_executable\(starstudio|STARSTUDIO_ENTRYPOINT|target_link_libraries\(starstudio' \
  kstars/CMakeLists.txt kstars/starstudio/CMakeLists.txt | wc -l)
starstudio_owned_libraries=$(rg -n 'add_library\(starstudio_(translation|runtime|astro|capture|devices|settings|feedback|assets|ui|shell)' \
  kstars/CMakeLists.txt kstars/starstudio/CMakeLists.txt | wc -l)
starstudio_astro_target=$(rg -n 'add_library\(starstudio_astro' \
  kstars/starstudio/CMakeLists.txt | wc -l)
starstudio_capture_target=$(rg -n 'add_library\(starstudio_capture' \
  kstars/starstudio/CMakeLists.txt | wc -l)
starstudio_devices_target=$(rg -n 'add_library\(starstudio_devices' \
  kstars/starstudio/CMakeLists.txt | wc -l)
starstudio_assets_target=$(rg -n 'add_library\(starstudio_assets' \
  kstars/starstudio/CMakeLists.txt | wc -l)
starstudio_settings_target=$(rg -n 'add_library\(starstudio_settings' \
  kstars/starstudio/CMakeLists.txt | wc -l)
starstudio_feedback_target=$(rg -n 'add_library\(starstudio_feedback' \
  kstars/starstudio/CMakeLists.txt | wc -l)
starstudio_translation_target=$(rg -n 'add_library\(starstudio_translation' \
  kstars/starstudio/CMakeLists.txt | wc -l)
starstudio_translation_calls=$(rg -n 'userText\(' \
  kstars/starstudio Tests/starstudio -g '*.h' -g '*.cpp' | wc -l)
starstudio_links_kstarslib=0
if rg -q 'target_link_libraries\((starstudio|starstudio_[A-Za-z0-9_]+)[^\n]*KStarsLib' \
  kstars/CMakeLists.txt kstars/starstudio/CMakeLists.txt; then
  starstudio_links_kstarslib=1
fi
starstudio_shell_sources=$(find kstars/starstudio -type f \( -name '*.cpp' -o -name '*.h' -o -name '*.ui' \) 2>/dev/null | wc -l)

printf 'native_zig_scout=starstudio\n'
printf 'cmake_files=%s\n' "$cmake_files"
printf 'qt_kde_generated_boundary_refs=%s\n' "$automoc_refs"
printf 'starstudio_cmake_entry_refs=%s\n' "$starstudio_refs"
printf 'starstudio_owned_libraries=%s\n' "$starstudio_owned_libraries"
printf 'starstudio_astro_target=%s\n' "$starstudio_astro_target"
printf 'starstudio_capture_target=%s\n' "$starstudio_capture_target"
printf 'starstudio_devices_target=%s\n' "$starstudio_devices_target"
printf 'starstudio_assets_target=%s\n' "$starstudio_assets_target"
printf 'starstudio_settings_target=%s\n' "$starstudio_settings_target"
printf 'starstudio_feedback_target=%s\n' "$starstudio_feedback_target"
printf 'starstudio_translation_target=%s\n' "$starstudio_translation_target"
printf 'starstudio_translation_calls=%s\n' "$starstudio_translation_calls"
printf 'starstudio_links_kstarslib=%s\n' "$starstudio_links_kstarslib"
printf 'starstudio_shell_sources=%s\n' "$starstudio_shell_sources"
printf 'status=tracked\n'
printf 'recommendation=keep_zig_as_primary_driver_and_move_native_targets_one_generated_boundary_at_a_time\n'

if [[ "$starstudio_links_kstarslib" -ne 0 ]]; then
  printf 'error=starstudio_links_kstarslib\n' >&2
  exit 1
fi

if [[ "$starstudio_refs" -lt 2 ]]; then
  printf 'error=starstudio_entrypoint_not_detected\n' >&2
  exit 1
fi

if [[ "$starstudio_shell_sources" -lt 1 ]]; then
  printf 'error=starstudio_shell_sources_not_detected\n' >&2
  exit 1
fi

if [[ "$starstudio_owned_libraries" -lt 10 ]]; then
  printf 'error=starstudio_product_boundary_libraries_not_detected\n' >&2
  exit 1
fi

if [[ "$starstudio_translation_target" -lt 1 ]]; then
  printf 'error=starstudio_translation_target_not_detected\n' >&2
  exit 1
fi

if [[ "$starstudio_translation_calls" -lt 2 ]]; then
  printf 'error=starstudio_translation_boundary_not_detected\n' >&2
  exit 1
fi

if [[ "$starstudio_settings_target" -lt 1 ]]; then
  printf 'error=starstudio_settings_target_not_detected\n' >&2
  exit 1
fi

if [[ "$starstudio_feedback_target" -lt 1 ]]; then
  printf 'error=starstudio_feedback_target_not_detected\n' >&2
  exit 1
fi

if [[ "$starstudio_assets_target" -lt 1 ]]; then
  printf 'error=starstudio_assets_target_not_detected\n' >&2
  exit 1
fi

if [[ "$starstudio_astro_target" -lt 1 ]]; then
  printf 'error=starstudio_astro_target_not_detected\n' >&2
  exit 1
fi

if [[ "$starstudio_capture_target" -lt 1 ]]; then
  printf 'error=starstudio_capture_target_not_detected\n' >&2
  exit 1
fi

if [[ "$starstudio_devices_target" -lt 1 ]]; then
  printf 'error=starstudio_devices_target_not_detected\n' >&2
  exit 1
fi
