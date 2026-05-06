#!/usr/bin/env bash
set -euo pipefail

REPO_ROOT=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
cd "$REPO_ROOT"

manifest="third_party/starstudio-dependencies.json"
fail=0

printf 'qt_source_manifest=starstudio\n'
printf 'manifest=%s\n' "$manifest"

python3 - <<'PY' || fail=1
import hashlib
import json
from pathlib import Path

manifest = Path("third_party/starstudio-dependencies.json")
required = {
    "qtbase": "231ad85979864d914dc9568a1b71c91d6cf20d7b2021d059103bf0eb51cb755e",
    "qtsvg": "dfa8d653be07087d9407ed4a4ebae847f8953e0b7abd829f089803ab652a30e6",
    "qttools": "cfb1993d7a10848965b01b9cf33a54b8a4ba4e5e3a6d28d59483e73f10d9fc76",
    "qtwayland": "e710e6e760f92922b86e4dd68f6bbe94ef6510919519d1b0068e874b5ad84d37",
}

data = json.loads(manifest.read_text())
dependencies = {item["name"]: item for item in data.get("dependencies", [])}
failed = False

for name, checksum in required.items():
    item = dependencies.get(name)
    if item is None:
        print(f"missing_qt_manifest_entry={name}")
        failed = True
        continue

    print(f"qt_manifest_entry={name}")
    expected_url = f"https://download.qt.io/archive/qt/6.11/6.11.0/submodules/{name}-everywhere-src-6.11.0.tar.xz"
    expected_archive = f"third_party/qt/sources/{name}-everywhere-src-6.11.0.tar.xz"
    expected_patch_dir = f"third_party/patches/{name}"
    archive = Path(expected_archive)
    archive_checksum = ""
    if archive.is_file():
        digest = hashlib.sha256()
        with archive.open("rb") as source:
            for chunk in iter(lambda: source.read(1024 * 1024), b""):
                digest.update(chunk)
        archive_checksum = digest.hexdigest()

    checks = {
        "status": item.get("status") == "source-pinned",
        "url": item.get("upstreamUrl") == expected_url,
        "revision": item.get("sourceRevision") == "6.11.0",
        "checksum": item.get("archiveChecksum") == f"sha256:{checksum}",
        "local_archive": item.get("localArchive") == expected_archive,
        "local_archive_present": archive.is_file(),
        "local_archive_checksum": archive_checksum == checksum,
        "patch_dir": item.get("localPatchesDir") == expected_patch_dir,
        "zig_entry": item.get("zigBuildEntryPoint") == "zig build qt-source-manifest",
        "verification": item.get("verificationCommand") == "zig build qt-source-manifest",
        "update": bool(item.get("updateCommand")),
    }

    for key, passed in checks.items():
        print(f"qt_manifest_{name}_{key}={'ok' if passed else 'bad'}")
        failed = failed or not passed

if failed:
    raise SystemExit(1)
PY

for name in qtbase qtsvg qttools qtwayland; do
    patch_note="third_party/patches/${name}/README.md"
    if [[ -s "$patch_note" ]]; then
        printf 'qt_patch_note=%s\n' "$patch_note"
    else
        printf 'missing_qt_patch_note=%s\n' "$patch_note" >&2
        fail=1
    fi
done

printf 'current_qt_cmake_surface_begin\n'
if [[ -f .zig-cache/cmake-debug/CMakeCache.txt ]]; then
    rg -n '^Qt6.*_DIR:PATH=/usr/' .zig-cache/cmake-debug/CMakeCache.txt || true
else
    printf 'cmake_cache=missing\n'
fi
printf 'current_qt_cmake_surface_end\n'

printf 'current_qt_runtime_surface_begin\n'
if [[ -x zig-out/bin/starstudio ]]; then
    ldd zig-out/bin/starstudio | awk '/libQt6/ {print $1 " " $3}' | sort -u || true
else
    printf 'starstudio_binary=missing\n'
fi
printf 'current_qt_runtime_surface_end\n'

if [[ "$fail" -ne 0 ]]; then
    exit 1
fi
