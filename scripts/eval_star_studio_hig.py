#!/usr/bin/env python3
"""Evaluate Star Studio GNOME HIG, live geometry, and zero-Qt/KDE guarantees."""

import json
import os
import subprocess
import sys
from pathlib import Path


REPO_ROOT = Path(__file__).resolve().parents[1]
UI_BIN = Path(os.environ.get("STARSTUDIO_BIN", REPO_ROOT / "zig-out/bin/starstudio"))
DAEMON_BIN = Path(os.environ.get("STARSTUDIO_DAEMON", REPO_ROOT / "zig-out/bin/starstudio-daemon"))
SCREENSHOT_DIR = Path(
    os.environ.get(
        "STARSTUDIO_SCREENSHOT_DIR",
        REPO_ROOT / ".artifacts/starstudio-screenshots/latest",
    )
)
WINDOW_UI = REPO_ROOT / "starstudio/ui/resources/window.ui"
TARGET_DIALOG_UI = REPO_ROOT / "starstudio/ui/resources/target_dialog.ui"

PNG_MAGIC = b"\x89PNG\r\n\x1a\n"
REQUIRED_PNGS = [
    "01-initial-empty-shell.png",
    "02-target-finder-dialog.png",
    "03-centered-live-preview.png",
    "04-sequence-review-history-bad.png",
    "05-equipment-diagnostics-expanded.png",
]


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


def ldd_output(binary: Path) -> str:
    if not binary.exists():
        return ""
    proc = subprocess.run(
        ["ldd", str(binary)],
        check=False,
        capture_output=True,
        text=True,
    )
    return proc.stdout if proc.returncode == 0 else ""


def is_valid_png(path: Path) -> bool:
    if not path.is_file() or path.stat().st_size < 1024:
        return False
    with path.open("rb") as f:
        return f.read(8) == PNG_MAGIC


def main() -> int:
    checks: list[dict] = []
    score = 0

    # 1. Native Libadwaita UI + zero Qt/KDE runtime linkage.
    ui_ldd = ldd_output(UI_BIN)
    daemon_ldd = ldd_output(DAEMON_BIN)
    has_adw = "libadwaita-1.so" in ui_ldd and "libgtk-4.so" in ui_ldd
    forbidden_libs = ("libQt6", "libQt5", "libKF6", "libKF5")
    zero_qt_kde = (
        bool(ui_ldd)
        and bool(daemon_ldd)
        and not any(lib in ui_ldd or lib in daemon_ldd for lib in forbidden_libs)
    )
    score += add_check(
        checks,
        "native_libadwaita_linkage",
        15,
        has_adw and zero_qt_kde,
        "starstudio links native GTK4/Libadwaita and neither binary links Qt or KDE libraries.",
    )

    # 2. Non-headless compositor PNG captures exist and are valid PNGs.
    missing_or_invalid = [name for name in REQUIRED_PNGS if not is_valid_png(SCREENSHOT_DIR / name)]
    score += add_check(
        checks,
        "non_headless_screenshots",
        15,
        len(missing_or_invalid) == 0,
        "All 5 live compositor screenshots are valid non-empty PNG files."
        if not missing_or_invalid
        else f"Missing or invalid screenshots: {', '.join(missing_or_invalid)}",
    )

    # Load live runtime self-check metrics produced by starstudio --self-check.
    self_check_path = SCREENSHOT_DIR / "self-check.json"
    metrics: dict = {}
    if self_check_path.is_file():
        try:
            metrics = json.loads(self_check_path.read_text(encoding="utf-8"))
        except json.JSONDecodeError:
            metrics = {}

    # 3. Live widget geometry audit reports zero clipped widgets.
    win_w = int(metrics.get("windowWidth", 0))
    win_h = int(metrics.get("windowHeight", 0))
    checked = int(metrics.get("checkedWidgets", 0))
    clipped = int(metrics.get("clippedWidgets", -1))
    score += add_check(
        checks,
        "live_geometry_zero_clipping",
        15,
        win_w >= 900 and win_h >= 600 and checked >= 100 and clipped == 0,
        f"window={win_w}x{win_h}, checkedWidgets={checked}, clippedWidgets={clipped}.",
    )

    # 4. Image workspace dominates viewport (>= 55% live area) with native Adw split shell.
    canvas_ratio = float(metrics.get("canvasAreaRatio", 0.0))
    window_ui = WINDOW_UI.read_text(encoding="utf-8") if WINDOW_UI.is_file() else ""
    target_ui = TARGET_DIALOG_UI.read_text(encoding="utf-8") if TARGET_DIALOG_UI.is_file() else ""
    native_widgets = all(
        token in window_ui
        for token in [
            "AdwApplicationWindow",
            "AdwOverlaySplitView",
            "AdwHeaderBar",
            "AdwToastOverlay",
            "AdwStatusPage",
            "AdwPreferencesPage",
            "AdwExpanderRow",
        ]
    ) and "AdwDialog" in target_ui
    score += add_check(
        checks,
        "image_workspace_priority",
        15,
        canvas_ratio >= 0.60 and native_widgets,
        f"canvasAreaRatio={canvas_ratio:.3f} (>= 0.60 required) with native Libadwaita chrome.",
    )

    # 5. Zero GLib/GTK/Adwaita warnings or criticals during full live flow.
    glib_warnings = int(metrics.get("glibWarnings", -1))
    score += add_check(
        checks,
        "zero_glib_warnings",
        10,
        glib_warnings == 0,
        f"Structured GLib/GTK/Adwaita warning count = {glib_warnings}.",
    )

    # 6. Real OpenNGC catalog + mount.center plate solve + sequence + guiding telemetry.
    catalog_n = int(metrics.get("catalogResults", 0))
    captured_n = int(metrics.get("capturedFrames", 0))
    stars_n = int(metrics.get("detectedStars", 0))
    centered_ok = metrics.get("alignmentCentered", False) is True
    seq_ok = metrics.get("sequenceCompleted", False) is True
    guiding_rms = float(metrics.get("guidingRmsArcsec", 0.0))
    score += add_check(
        checks,
        "real_catalog_center_sequence_guiding",
        15,
        catalog_n >= 1 and centered_ok and seq_ok and captured_n >= 4 and stars_n >= 1 and guiding_rms > 0.0,
        f"catalog={catalog_n}, centered={centered_ok}, sequenceCompleted={seq_ok}, frames={captured_n}, stars={stars_n}, guidingRMS={guiding_rms:.2f}\".",
    )

    # 7. Frame review history inspection pauses Follow Latest, tracks unseen arrivals, and applies non-destructive Bad mark.
    triage = str(metrics.get("selectedTriage", ""))
    follow_latest = metrics.get("followLatest", True)
    unseen_n = int(metrics.get("unseenLatestCount", 0))
    score += add_check(
        checks,
        "frame_review_and_triage",
        10,
        triage == "bad" and follow_latest is False and unseen_n >= 1,
        f"selectedTriage={triage!r}, followLatest={follow_latest}, unseenLatestCount={unseen_n}.",
    )

    # 8. User-task language & progressive disclosure without raw INDI/GPSD/PHD2 jargon.
    ui_xml = window_ui + "\n" + target_ui
    jargon = ("GPSD", "PHD2", "Optical Train", "INDI Server", "Manual site")
    score += add_check(
        checks,
        "task_language_and_disclosure",
        5,
        "AdwExpanderRow" in window_ui and not any(term in ui_xml for term in jargon),
        "Equipment uses progressive AdwExpanderRow disclosure and plain user-task language.",
    )

    result = {
        "overall_score": score,
        "llm_average": score,
        "status": "pass" if score >= 95 else "fail",
        "metrics": metrics,
        "checks": checks,
    }
    print(json.dumps(result, indent=2, sort_keys=True))
    return 0 if score >= 95 else 1


if __name__ == "__main__":
    sys.exit(main())
