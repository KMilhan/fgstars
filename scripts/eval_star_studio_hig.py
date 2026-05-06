#!/usr/bin/env python3
import json
import os
import sys
from pathlib import Path


REPO_ROOT = Path(__file__).resolve().parents[1]
BUILD_DIR = Path(os.environ.get("BUILD_DIR", REPO_ROOT / "cmake-build-debug"))
MANAGER_CPP = REPO_ROOT / "kstars/ekos/manager.cpp"
MANAGER_H = REPO_ROOT / "kstars/ekos/manager.h"
TEST_CPP = REPO_ROOT / "Tests/kstars_ui/test_starstudio_targetfinder.cpp"
PRODUCT_TEST_CPP = REPO_ROOT / "Tests/starstudio/test_starstudio_product.cpp"
ARTIFACT_ROOT = BUILD_DIR / "Tests/kstars_ui/.artifacts"
PRODUCT_ARTIFACT_ROOT = BUILD_DIR / "Tests/starstudio/.artifacts"


def file_text(path: Path) -> str:
    return path.read_text(encoding="utf-8")


def add_check(checks: list[dict], name: str, points: int, passed: bool, detail: str) -> int:
    checks.append(
        {
            "name": name,
            "points": points,
            "passed": passed,
            "detail": detail,
        }
    )
    return points if passed else 0


def main() -> int:
    manager = file_text(MANAGER_CPP)
    header = file_text(MANAGER_H)
    tests = file_text(TEST_CPP)
    product_tests = file_text(PRODUCT_TEST_CPP)
    source = "\n".join([manager, header, tests, product_tests])
    checks: list[dict] = []
    score = 0

    screenshots = [
        ARTIFACT_ROOT / "star-studio-shell/star-studio-shell-1280x860.png",
        ARTIFACT_ROOT / "star-studio-shell/star-studio-device-details-1280x860.png",
        ARTIFACT_ROOT / "star-studio-essential-simulator/essential-simulator.png",
        PRODUCT_ARTIFACT_ROOT / "starstudio-product/starstudio-product-shell.png",
    ]
    score += add_check(
        checks,
        "non_headless_screenshots",
        15,
        all(path.exists() and path.stat().st_size > 0 for path in screenshots),
        "Star Studio UI tests produced shell, details, and simulator screenshots.",
    )

    score += add_check(
        checks,
        "image_workspace_priority",
        15,
        all(token in source for token in ["Image Workspace", "capturePreview", "rightLayoutWidget", "Session Setup"]),
        "The image workspace remains the primary view and setup stays in the right utility pane.",
    )

    score += add_check(
        checks,
        "progressive_disclosure",
        15,
        all(token in source for token in ["Adjust Simulator", "essentialSimulatorControlsW", "setVisible(false)"]),
        "Simulator controls are hidden until the user asks to adjust them.",
    )

    score += add_check(
        checks,
        "container_rows",
        15,
        all(token in source for token in ["starStudioContainerFrame", "essentialSimulatorCameraRow", "starStudioDeviceDiagnosticsFrame"]),
        "Device, diagnostic, and session setup information use boxed container rows.",
    )

    score += add_check(
        checks,
        "symbolic_icons",
        10,
        all(token in source for token in ["starStudioSymbolicIcon", "camera-photo-symbolic", "document-edit-symbolic"]),
        "Rows and buttons use GNOME-style symbolic icons with resource fallbacks.",
    )

    obsolete_visible_terms = [
        'i18n("GPSD fix',
        'i18n("Manual site',
        'i18n("No guiding input',
        'i18n("Tracking unavailable',
        'i18n("Optical Train',
        'i18n("Use guiding input',
    ]
    score += add_check(
        checks,
        "user_task_language",
        15,
        not any(term in manager for term in obsolete_visible_terms),
        "Visible Star Studio terms avoid INDI/GPSD/PHD2 jargon and use task language.",
    )

    score += add_check(
        checks,
        "source_and_default_clarity",
        10,
        all(token in source for token in ["Live location", "User setting", "changed from driver default", "Camera Cooling"]),
        "Camera, site source, and driver-default state are explicitly named.",
    )

    score += add_check(
        checks,
        "regression_coverage",
        5,
        all(token in tests for token in ["essentialSimulatorControlsB", "testEssentialSimulatorAllCombinations", "Session Setup"])
        and all(token in product_tests for token in ["TestStarStudioProduct", "starStudioImageWorkspace", "starStudioConnectDevicesB"]),
        "Tests cover progressive disclosure and the simulator state matrix.",
    )

    result = {
        "overall_score": score,
        "llm_average": score,
        "status": "pass" if score >= 90 else "fail",
        "checks": checks,
    }
    print(json.dumps(result, indent=2, sort_keys=True))
    return 0 if score >= 90 else 1


if __name__ == "__main__":
    sys.exit(main())
