#!/usr/bin/env python3
import json
import os
import sys
from pathlib import Path


REPO_ROOT = Path(__file__).resolve().parents[1]
BUILD_DIR = Path(os.environ.get("BUILD_DIR", REPO_ROOT / "cmake-build-debug"))
PRODUCT_TEST_CPP = REPO_ROOT / "Tests/starstudio/test_starstudio_product.cpp"
PRODUCT_ARTIFACT_ROOT = BUILD_DIR / "Tests/starstudio/.artifacts"
PRODUCT_SOURCES = [
    REPO_ROOT / "kstars/starstudio/workspace.cpp",
    REPO_ROOT / "kstars/starstudio/shellwindow.cpp",
    REPO_ROOT / "kstars/starstudio/devices.cpp",
    REPO_ROOT / "kstars/starstudio/capture.cpp",
    REPO_ROOT / "kstars/starstudio/feedback.cpp",
    REPO_ROOT / "kstars/starstudio/settings.cpp",
    PRODUCT_TEST_CPP,
]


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
    source = "\n".join(file_text(path) for path in PRODUCT_SOURCES)
    product_tests = file_text(PRODUCT_TEST_CPP)
    checks: list[dict] = []
    score = 0

    screenshots = [
        PRODUCT_ARTIFACT_ROOT / "starstudio-product/starstudio-product-shell.png",
    ]
    score += add_check(
        checks,
        "non_headless_screenshots",
        15,
        all(path.exists() and path.stat().st_size > 0 for path in screenshots),
        "Star Studio product tests produced the product shell screenshot.",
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
        all(token in source for token in ["starStudioDeviceRow", "essentialSimulatorCameraRow", "starStudioDeviceDiagnosticsFrame"]),
        "Device, diagnostic, and session setup information use boxed container rows.",
    )

    score += add_check(
        checks,
        "symbolic_icons",
        10,
        all(token in source for token in ["starStudioSymbolicIcon", "SP_ComputerIcon", "SP_FileDialogContentsView"]),
        "Rows and buttons use native symbolic-style Qt icons on the product surface.",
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
        not any(term in source for term in obsolete_visible_terms),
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
        all(token in product_tests for token in ["TestStarStudioProduct", "starStudioImageWorkspace", "starStudioConnectDevicesB"]),
        "Product tests cover the owned Star Studio shell boundary.",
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
