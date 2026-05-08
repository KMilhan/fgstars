#!/usr/bin/env bash

set -euo pipefail

SCRIPT_DIR=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)
REPO_ROOT=$(cd -- "${SCRIPT_DIR}/.." && pwd)
ZIG_BINARY=${1:-"${REPO_ROOT}/zig-out/bin/starstudio-zig"}
ARTIFACT_ROOT=${STARSTUDIO_SIDE_BY_SIDE_ROOT:-"${REPO_ROOT}/.artifacts/starstudio-side-by-side"}
OUTPUT_DIR=${STARSTUDIO_SIDE_BY_SIDE_OUTPUT_DIR:-"${ARTIFACT_ROOT}/$(date +%Y%m%d-%H%M%S)"}
CXX_ROOT="${REPO_ROOT}/.artifacts/starstudio-screenshots"
ZIG_ROOT="${REPO_ROOT}/.artifacts/starstudio-zig-screenshots"
REVIEW_FILE="${OUTPUT_DIR}/review.md"

printf 'starstudio_side_by_side_evidence=begin\n'
printf 'output_dir=%s\n' "${OUTPUT_DIR}"

mkdir -p "${OUTPUT_DIR}"

bash "${REPO_ROOT}/scripts/capture_starstudio_screenshots.sh"
bash "${REPO_ROOT}/tools/capture_starstudio_zig_screenshots.sh" "${ZIG_BINARY}"

if [[ ! -L "${CXX_ROOT}/latest" && ! -d "${CXX_ROOT}/latest" ]]; then
    printf 'error=missing_cxx_latest latest=%s\n' "${CXX_ROOT}/latest" >&2
    exit 1
fi

if [[ ! -L "${ZIG_ROOT}/latest" && ! -d "${ZIG_ROOT}/latest" ]]; then
    printf 'error=missing_zig_latest latest=%s\n' "${ZIG_ROOT}/latest" >&2
    exit 1
fi

CXX_LATEST=$(realpath "${CXX_ROOT}/latest")
ZIG_LATEST=$(realpath "${ZIG_ROOT}/latest")

required_cxx=(
    "starstudio-product-shell.png"
    "starstudio-main-shell.png"
    "starstudio-device-detail.png"
    "starstudio-simulator.png"
)

required_zig=(
    "01-latest-selected-follow-on.png"
    "02-previous-selected-follow-off-new-frame-feedback.png"
    "03-marked-bad.png"
    "04-capture-wait.png"
)

for file in "${required_cxx[@]}"; do
    if [[ ! -s "${CXX_LATEST}/${file}" ]]; then
        printf 'error=missing_cxx_evidence file=%s\n' "${CXX_LATEST}/${file}" >&2
        exit 1
    fi
done

for file in "${required_zig[@]}"; do
    if [[ ! -s "${ZIG_LATEST}/${file}" ]]; then
        printf 'error=missing_zig_evidence file=%s\n' "${ZIG_LATEST}/${file}" >&2
        exit 1
    fi
done

cat >"${REVIEW_FILE}" <<EOF
# Star Studio Side-by-Side Evidence

Generated: $(date -Iseconds)

## Artifact Roots

| Shell | Latest evidence |
| --- | --- |
| C++ product shell | \`${CXX_LATEST}\` |
| Zig experiment | \`${ZIG_LATEST}\` |

## C++ Evidence Files

$(printf -- '- `%s`\n' "${required_cxx[@]}")

## Zig Evidence Files

$(printf -- '- `%s`\n' "${required_zig[@]}")

## USB-08A Rubric Coverage

| Rubric row | Evidence in this bundle |
| --- | --- |
| Artifact roots | Separate C++ and Zig latest directories are named above. |
| Build gates | This workflow runs the existing C++ screenshot capture and Zig screenshot capture gates. |
| Product binary identity | C++ evidence remains tied to \`zig-out/bin/starstudio\`; Zig evidence remains tied to \`zig-out/bin/starstudio-zig\`. |
| Product shell baseline | C++ \`starstudio-product-shell.png\`, \`starstudio-main-shell.png\`, \`starstudio-device-detail.png\`, and \`starstudio-simulator.png\`. |
| Latest selected / Follow Latest on | Zig \`01-latest-selected-follow-on.png\`. |
| Previous selected / Follow Latest off | Zig \`02-previous-selected-follow-off-new-frame-feedback.png\`. |
| Marked Bad | Zig \`03-marked-bad.png\`. |
| Capture wait | Zig \`04-capture-wait.png\`. |
| GNOME HIG checks | Review image-first layout, discoverable controls, keyboard-readable flow, proportional status, task language, inclusive state cues, and density discipline against the named screenshots. |
| Interaction evidence | Review frame navigation, Follow Latest, new-frame feedback, triage, and capture-wait behavior against the named Zig screenshots and \`zig build starstudio-zig\` self-check output. |
| Ownership/complexity signals | Pair this bundle with \`zig build test\`, \`zig build starstudio-zig-boundary\`, and touched-file/LOC review before USB-08C. |
EOF

ln -sfn "${OUTPUT_DIR}" "${ARTIFACT_ROOT}/latest"

printf 'starstudio_side_by_side_evidence=pass\n'
printf 'review_file=%s\n' "${REVIEW_FILE}"
printf 'cxx_latest=%s\n' "${CXX_LATEST}"
printf 'zig_latest=%s\n' "${ZIG_LATEST}"
