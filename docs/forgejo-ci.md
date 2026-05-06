<!--
SPDX-FileCopyrightText: 2026 Star Studio contributors
SPDX-License-Identifier: AGPL-3.0-or-later
-->

# Star Studio Forgejo CI

This repository uses Forgejo Actions for continuous integration. Workflow files
live under `.forgejo/workflows/` and are the only active CI entry points.

## Triggers

Forgejo runs CI when a pull request is opened or updated, and when changes are
pushed to `master` or `main`.

## Workflows

- **Forgejo Build and Test (`build-and-test.yml`)** runs the same Qt 6 build
  and stable CTest slices on Ubuntu 26.04 LTS, Fedora, and Arch Linux.
- **Forgejo Validation (`validation.yml`)** runs changed-file AStyle checks and
  lightweight `.ui` accessibility checks.

## Runtime

The build workflow starts from plain distribution containers and installs the
required Qt 6, KDE Frameworks, astronomy, and test packages inside each job:

- `scripts/ci_prepare_build_deps.sh` owns apt, dnf, and pacman package sets for
  compilation.
- `scripts/ci_configure.sh` owns the CMake flags used by CI.
- `scripts/ci_prepare_runtime.sh` installs the X11 packages needed by UI tests
  on apt, dnf, and pacman based images.
- `scripts/ci_run_ctest.sh` wraps CTest and starts `dbus-run-session`,
  `xvfb-run`, and `openbox` for non-headless UI slices.
- `scripts/ci_matrix.py` is the source of truth for stable CTest names.
- `scripts/ci_merge_junit.py` merges JUnit output and fails if an expected
  stable test did not run.

## Local Checks

Run these checks from the repository root before changing CI topology:

```bash
zig build check
```

The equivalent script-level commands are:

```bash
bash scripts/eval_ci_topology.sh
python3 scripts/ci_matrix.py --format stable-regex
python3 scripts/ci_merge_junit.py --self-check
```

The repository no longer carries the old top-level CI Docker image builders,
Coverity upload script, Snap recipe, root Flatpak manifest, or KDE Krazy and
legacy clang analyzer wrappers. CI changes should update the Forgejo workflows
and the `scripts/ci_*` helpers directly.
