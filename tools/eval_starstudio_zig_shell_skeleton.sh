#!/usr/bin/env bash

set -euo pipefail

binary=${1:-zig-out/bin/starstudio-zig}
product_binary=${2:-zig-out/bin/starstudio}

printf 'starstudio_zig_shell_skeleton=begin\n'
printf 'binary=%s\n' "${binary}"

if [[ ! -x "${binary}" ]]; then
    printf 'error=missing_starstudio_zig_binary\n' >&2
    exit 1
fi

output=$("${binary}" --self-check 2>&1)
printf '%s\n' "${output}"

if [[ "${output}" != *"starstudio_zig_shell=ready"* ]]; then
    printf 'error=missing_zig_shell_status\n' >&2
    exit 1
fi

if [[ "${output}" != *"state_contract=starstudio.process-boundary-state.v1"* ]]; then
    printf 'error=missing_process_boundary_contract_reference\n' >&2
    exit 1
fi

if [[ "${output}" != *"render_surface=gtk4"* ]]; then
    printf 'error=missing_gtk_render_surface\n' >&2
    exit 1
fi

if [[ "${output}" != *"hig_alignment=capture-first,native-window-chrome,task-language,accessible-grouping"* ]]; then
    printf 'error=missing_hig_alignment\n' >&2
    exit 1
fi

if [[ "${output}" != *"keyboard_navigation=left-right"* ]]; then
    printf 'error=missing_frame_review_keyboard_navigation\n' >&2
    exit 1
fi

if [[ "${output}" != *"follow_latest_mode=on"* ]]; then
    printf 'error=missing_follow_latest_mode\n' >&2
    exit 1
fi

if [[ "${output}" != *"follow_latest_control=switch"* ]]; then
    printf 'error=follow_latest_not_visible_switch\n' >&2
    exit 1
fi

if [[ "${output}" != *"new_frame_feedback=badge-when-reviewing-previous"* ]]; then
    printf 'error=missing_new_frame_feedback\n' >&2
    exit 1
fi

if [[ "${output}" != *"visible_navigation_controls=previous,next,follow-latest-switch"* ]]; then
    printf 'error=missing_visible_frame_navigation_controls\n' >&2
    exit 1
fi

if [[ "${output}" != *"capture_wait_reason=dither_settling"* ]]; then
    printf 'error=missing_capture_wait_reason\n' >&2
    exit 1
fi

if [[ "${output}" != *"status_feedback=persistent-session-row,transient-inline-badge,blocking-alert-only-for-failures"* ]]; then
    printf 'error=missing_status_feedback_layers\n' >&2
    exit 1
fi

if [[ "${output}" != *"drift_context=visible"* ]]; then
    printf 'error=missing_drift_context\n' >&2
    exit 1
fi

if [[ "${output}" != *"triage_actions=good,bad"* ]]; then
    printf 'error=missing_frame_triage_actions\n' >&2
    exit 1
fi

if [[ "${output}" != *"triage_semantics=non-destructive-review-mark"* ]]; then
    printf 'error=missing_non_destructive_triage_semantics\n' >&2
    exit 1
fi

if [[ "${output}" != *"action_feedback=selection-and-triage-labels"* ]]; then
    printf 'error=missing_action_feedback\n' >&2
    exit 1
fi

if [[ "${output}" != *"storage_identity_policy=deferred"* ]]; then
    printf 'error=storage_identity_policy_not_deferred\n' >&2
    exit 1
fi

if [[ "${output}" != *"screenshot_scenarios=latest-follow-on,previous-hold-new,marked-bad,capture-wait"* ]]; then
    printf 'error=missing_screenshot_scenarios\n' >&2
    exit 1
fi

if [[ "${output}" == *"INDI"* || "${output}" == *"Ekos"* || "${output}" == *"FITS"* || "${output}" == *"KStars"* ]]; then
    printf 'error=zig_shell_exposes_legacy_subsystem_language\n' >&2
    exit 1
fi

if [[ -e "${product_binary}" ]]; then
    zig_realpath=$(realpath "${binary}")
    product_realpath=$(realpath "${product_binary}")
    if [[ "${zig_realpath}" == "${product_realpath}" ]]; then
        printf 'error=zig_skeleton_replaced_product_binary\n' >&2
        exit 1
    fi
fi

printf 'starstudio_zig_shell_skeleton=pass\n'
