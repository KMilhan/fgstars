#!/usr/bin/env python3
"""
Emit stable test metadata used by Forgejo Actions and local CI tooling.
"""

from __future__ import annotations

import argparse
import json
import sys
from dataclasses import asdict, dataclass
from typing import Iterable


@dataclass(frozen=True)
class TestGroup:
    name: str
    description: str
    build_targets: tuple[str, ...]
    test_names: tuple[str, ...]
    ctest_jobs: int
    needs_display: bool
    needs_indi_runtime: bool
    timeout_minutes: int

    @property
    def ctest_regex(self) -> str:
        escaped = [name.replace("+", r"\+") for name in self.test_names]
        return "^(" + "|".join(escaped) + ")$"

    def actions_matrix_entry(self) -> dict[str, object]:
        return {
            "name": self.name,
            "description": self.description,
            "build_targets": " ".join(self.build_targets),
            "ctest_regex": self.ctest_regex,
            "ctest_jobs": self.ctest_jobs,
            "needs_display": self.needs_display,
            "needs_indi_runtime": self.needs_indi_runtime,
            "timeout_minutes": self.timeout_minutes,
        }


TEST_GROUPS: tuple[TestGroup, ...] = (
    TestGroup(
        name="unit-core",
        description="Auxiliary, tools, skyobjects, time, and datahandlers stable tests.",
        build_targets=(
            "testcsvparser",
            "testfwparser",
            "testdms",
            "testcachingdms",
            "testcolorscheme",
            "testbinhelper",
            "testfov",
            "testgeolocation",
            "testksuserdb",
            "testtrixelcache",
            "testrectangleoverlap",
            "testksalmanac",
            "testartificialhorizon",
            "testgreatcircle",
            "testdeltara",
            "test_skypoint",
            "test_starobject",
            "test_kstarsdatetime",
            "test_catalogsdb",
        ),
        test_names=(
            "CSVParserTest",
            "FixedWidthParserTest",
            "DMSTest",
            "TestCachingDms",
            "TestColorscheme",
            "TestBinHelper",
            "TestFOV",
            "TestGeolocation",
            "TestKSUserDB",
            "TestTrixelCache",
            "TestRectangleOverlap",
            "TestKSAlmanac",
            "ArtificialHorizonTest",
            "GreatCircleTest",
            "DeltaRATest",
            "TestSkyPoint",
            "TestStarobject",
            "TestKStarsDateTime",
            "test_catalogsdb",
        ),
        ctest_jobs=0,
        needs_display=False,
        needs_indi_runtime=False,
        timeout_minutes=45,
    ),
    TestGroup(
        name="unit-astro-fits",
        description="Fitsviewer and capture preprocessing stable tests.",
        build_targets=(
            "testfitsdata",
            "test_ekos_defects",
            "test_ekos_subtraction",
            "test_placeholderpath",
        ),
        test_names=(
            "FitsDataTest",
            "DefectTest",
            "SubtractionTest",
            "TestPlaceholderPath",
        ),
        ctest_jobs=0,
        needs_display=False,
        needs_indi_runtime=False,
        timeout_minutes=45,
    ),
    TestGroup(
        name="unit-astro-workflow",
        description="Focus, guide, align, and scheduler stable tests.",
        build_targets=(
            "testschedulerunit",
            "testfocus",
            "testfocusstars",
            "test_poleaxis",
            "test_polaralign",
            "testguidestars",
            "teststarcorrespondence",
            "testcalibrationprocess",
        ),
        test_names=(
            "SchedulerunitTest",
            "FocusTest",
            "FocusStarsTest",
            "TestPoleAxis",
            "TestPolarAlign",
            "GuideStarsTest",
            "StarCorrespondenceTest",
            "CalibrationProcessTest",
        ),
        ctest_jobs=0,
        needs_display=False,
        needs_indi_runtime=False,
        timeout_minutes=45,
    ),
    TestGroup(
        name="ui-capture",
        description="Stable Star Studio capture and workspace tests under xvfb.",
        build_targets=(
            "test_ekos_capture",
            "test_ekos_align",
        ),
        test_names=(
            "TestEkosCapture",
            "TestEkosWorkspaceCapture",
            "TestEkosWorkspaceAlign",
        ),
        ctest_jobs=1,
        needs_display=True,
        needs_indi_runtime=True,
        timeout_minutes=60,
    ),
    TestGroup(
        name="ui-ops-scheduler",
        description="Stable scheduler UI tests under xvfb.",
        build_targets=(
            "test_ekos_scheduler",
            "test_ekos_scheduler_ops",
        ),
        test_names=(
            "TestEkosScheduler",
            "TestEkosSchedulerOps",
        ),
        ctest_jobs=1,
        needs_display=True,
        needs_indi_runtime=True,
        timeout_minutes=60,
    ),
    TestGroup(
        name="ui-ops-runtime",
        description="Stable runtime-dependent UI orchestration tests under xvfb.",
        build_targets=(
            "test_ekos_meridianflipstate",
            "test_artificial_horizon",
            "test_catalog_download",
        ),
        test_names=(
            "TestEkosMeridianFlipState",
            "TestArtificialHorizon",
            "TestCatalogDownload",
        ),
        ctest_jobs=1,
        needs_display=True,
        needs_indi_runtime=True,
        timeout_minutes=60,
    ),
)

STABLE_TEST_NAMES: tuple[str, ...] = tuple(
    test_name for group in TEST_GROUPS for test_name in group.test_names
)

STABLE_NON_UI_TEST_NAMES: tuple[str, ...] = tuple(
    test_name
    for group in TEST_GROUPS
    if not group.needs_display
    for test_name in group.test_names
)

STABLE_UI_TEST_NAMES: tuple[str, ...] = tuple(
    test_name
    for group in TEST_GROUPS
    if group.needs_display
    for test_name in group.test_names
)


def ctest_regex(test_names: Iterable[str]) -> str:
    escaped = [name.replace("+", r"\+") for name in test_names]
    return "^(" + "|".join(escaped) + ")$"


def group_by_name(name: str) -> TestGroup:
    for group in TEST_GROUPS:
        if group.name == name:
            return group
    available = ", ".join(group.name for group in TEST_GROUPS)
    raise SystemExit(f"Unknown test group '{name}'. Expected one of: {available}")


def emit_lines(values: Iterable[str]) -> None:
    for value in values:
        print(value)


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--format",
        required=True,
        choices=(
            "actions-matrix",
            "stable-tests",
            "stable-regex",
            "stable-non-ui-regex",
            "stable-ui-regex",
            "ctest-regex",
            "build-targets",
            "group-json",
        ),
    )
    parser.add_argument("--group", help="Test group name for group-specific formats.")
    parser.add_argument(
        "--pretty",
        action="store_true",
        help="Pretty-print JSON outputs.",
    )
    return parser.parse_args()


def main() -> None:
    args = parse_args()

    if args.format == "actions-matrix":
        payload = [group.actions_matrix_entry() for group in TEST_GROUPS]
        json.dump(payload, sys.stdout, indent=2 if args.pretty else None)
        sys.stdout.write("\n")
        return

    if args.format == "stable-tests":
        emit_lines(STABLE_TEST_NAMES)
        return
    if args.format == "stable-regex":
        print(ctest_regex(STABLE_TEST_NAMES))
        return
    if args.format == "stable-non-ui-regex":
        print(ctest_regex(STABLE_NON_UI_TEST_NAMES))
        return
    if args.format == "stable-ui-regex":
        print(ctest_regex(STABLE_UI_TEST_NAMES))
        return

    if not args.group:
        raise SystemExit(f"--group is required for --format {args.format}")

    group = group_by_name(args.group)
    if args.format == "ctest-regex":
        print(group.ctest_regex)
        return
    if args.format == "build-targets":
        emit_lines(group.build_targets)
        return
    if args.format == "group-json":
        payload = asdict(group) | {"ctest_regex": group.ctest_regex}
        json.dump(payload, sys.stdout, indent=2 if args.pretty else None)
        sys.stdout.write("\n")
        return

    raise SystemExit(f"Unsupported format: {args.format}")


if __name__ == "__main__":
    main()
