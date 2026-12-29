#!/usr/bin/env bash

set -euo pipefail

SCRIPT_DIR=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)
REPO_ROOT=$(cd -- "${SCRIPT_DIR}/.." && pwd)

bash "${SCRIPT_DIR}/capture_starstudio_screenshots.sh"
STARSTUDIO_SCREENSHOT_DIR="${REPO_ROOT}/.artifacts/starstudio-screenshots/latest" \
    python3 "${SCRIPT_DIR}/eval_star_studio_hig.py"
