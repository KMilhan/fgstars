# Star Studio Self-Sufficient Build Plan

## Status

Sequential execution plan. Use this document as the issue-ticket replacement
for removing KDE dependencies and making Star Studio build from repository-owned
sources.

## Goal

Star Studio should build and run from a fresh checkout with deterministic,
repository-owned source inputs. The user-facing output should be a portable
Star Studio bundle produced by `zig build`, with the executable at
`zig-out/bin/starstudio` and runtime assets under `zig-out/`.

## Scope

This plan covers:

- removing KDE Frameworks from the Star Studio product target
- keeping Qt as the UI toolkit while making its source input repository-owned
- vendoring INDI and selected INDI 3rd-party runtime sources
- moving dependency orchestration into Zig
- keeping legacy KStars/KDE code behind explicit legacy targets until it can be
  deleted
- proving each step with build, runtime, and UI gates

This plan does not require a single statically linked Linux executable. The
target is a self-sufficient source tree and a portable `zig-out/` runtime
layout. A single-file executable is a separate packaging problem after KDE is
gone and Qt runtime bundling is stable.

## Non-Negotiable Gates

Run the relevant gates after every completed ticket:

```bash
zig build
zig build check
zig build native-scout
```

Run the product gate for any user-facing shell, device, image-workspace, or
runtime-data change:

```bash
zig build test-ui
```

Warnings remain errors. Do not weaken `FIX_WARNINGS=ON`, C++26, or Qt6-only
validation to make a ticket pass.

## Completion Definition

This plan is complete when:

- `zig build` succeeds from a clean checkout without system KDE Frameworks
- `zig build check-kde-free` fails on any KDE include or `KF6::` link in the
  Star Studio target
- Star Studio uses Qt-only shell, settings, dialogs, notifications, file IO,
  network IO, and translation boundaries
- INDI and required INDI 3rd-party simulator/runtime sources are under
  `third_party/`
- Qt source inputs are repository-owned or copied from repository-owned
  archives without network access
- `zig-out/bin/starstudio` launches without missing data, plugin, or driver
  dialogs
- `zig-out/` contains the required runtime data, Qt plugins, INDI runtime, and
  Star Studio assets
- the legacy KStars/KDE build is optional and not used by the default
  `starstudio` Zig step

## Current Baseline

Recorded on 2026-05-07 before starting SSB-00.

- `zig build` is still a Zig-driven wrapper around the legacy CMake backend.
- The default Zig product step builds the CMake `starstudio` target and copies
  `kstars/data` into `zig-out/share/kstars`.
- The CMake `starstudio` target uses the same application sources as `kstars`
  and links the full `KStarsLib`.
- `KStarsLib` directly links KDE Frameworks including `KF6::I18n`,
  `KF6::XmlGui`, `KF6::NewStuffWidgets`, `KF6::KIOFileWidgets`,
  `KF6::WidgetsAddons`, `KF6::Plotting`, `KF6::Notifications`, and optionally
  `KF6::NotifyConfig`.
- `zig build native-scout` is present and reports the generated-code boundary.
- `zig build check-kde-free` is not implemented yet.
- No ticket in this plan has landed; the progress log starts at
  `SSB-00 pending`.

## Effort Model

The plan is a product extraction and dependency ownership project, not a small
packaging pass. The practical effort depends on how quickly the Star Studio
target stops linking the full legacy KStars/KDE graph.

| Scope | Expected effort for one developer |
| --- | ---: |
| SSB-00 to SSB-01: baseline manifest and KDE-free gate | 1-3 days |
| SSB-02 to SSB-02A: Qt-only shell and minimum product boundary | 1-2 weeks |
| SSB-03 to SSB-06: translation, settings, dialogs, notifications, KIO, and catalog surfaces | 4-8 weeks |
| SSB-07: finish Star Studio core split after the first boundary exists | 3-6 weeks |
| SSB-08: vendor INDI and selected simulator runtime | 1-3 weeks |
| SSB-09: vendor astronomy and image-processing dependencies | 3-6 weeks |
| SSB-10: vendor minimal Qt source inputs and plugins | 3-6 weeks |
| SSB-11: make Zig own the product graph instead of wrapping CMake | 4-8 weeks |
| SSB-12: produce and validate the portable `zig-out/` bundle | 1-2 weeks |

The realistic total is 4-6 months for one focused developer. With Qt vendoring,
Zig-native generated-code ownership, and cross-distribution runtime validation
risk included, 6-9 months is a safer planning envelope.

## Execution Strategy

Do not wait until SSB-07 to stop linking `KStarsLib`. The current `starstudio`
target pulls the full KDE graph through `KStarsLib`, so translation, settings,
dialog, and KIO cleanup will keep regressing unless the product boundary moves
early.

The first milestone is therefore:

1. freeze the current contract with SSB-00
2. add the KDE-free measurement gate with SSB-01
3. create a minimal Qt-only shell with SSB-02
4. immediately extract the first Star Studio product boundary with SSB-02A

After SSB-02A, the later KDE-removal tickets should touch only code reachable
from the Star Studio target. Legacy KStars remains available behind explicit
legacy targets until deletion is safe.

## Ticket Sequence

### SSB-00: Freeze The Current Contract

**Purpose:** Record the current working baseline before removing KDE or
vendoring more dependencies.

**Depends on:** none.

**Primary changes:**

- Add a small manifest under `docs/specs/` or `tools/` that records current
  Star Studio runtime outputs.
- Add a repeatable verifier for that current runtime contract.
- Ensure `zig build` emits `zig-out/bin/starstudio` and
  `zig-out/share/kstars/citydb.sqlite`.
- Record current KDE, Qt, INDI, and astronomy dependency surfaces.

**Acceptance:**

- The current Star Studio binary still starts without the `citydb.sqlite`
  critical file dialog.
- The dependency inventory lists every linked KDE Framework used by the
  Star Studio target.

**Gate:**

```bash
zig build
zig build runtime-contract
zig build check
tools/eval_starstudio_runtime_contract.sh --launch-smoke
```

The launch smoke accepts timeout exit code `124` because a successful GUI
launch normally keeps running until the timeout stops it. The check fails on
the `citydb.sqlite` critical-file dialog or legacy broken-setup message.

### SSB-01: Add KDE-Free Enforcement Gate

**Purpose:** Create the gate that will make KDE removal measurable instead of
aspirational.

**Depends on:** SSB-00.

**Primary changes:**

- Add `tools/eval_kde_free_studio.sh`.
- Add `zig build check-kde-free`.
- Make the gate inspect only the Star Studio target surface at first; legacy
  KStars may still fail the rule.

**Forbidden in Star Studio target:**

- `KF6::`
- `<K...>` includes such as `KXmlGuiWindow`, `KConfigDialog`,
  `KLocalizedString`, `KIO`, `KNotification`, `KNewStuff`
- `KDEInstallDirs`, `ECM*`, and KConfig-generated files in the Star Studio
  target path

**Acceptance:**

- The gate reports current violations with file paths and counts.
- The gate can be switched from report mode to fail mode per target.

**Gate:**

```bash
zig build check-kde-free
zig build check
```

### SSB-02: Create Qt-Only Star Studio Shell Target

**Purpose:** Stop using the legacy `KStars`/`KXmlGuiWindow` shell as the
Star Studio entry point.

**Depends on:** SSB-01.

**Primary changes:**

- Add a Qt-only shell target for `starstudio`.
- Use `QApplication`, `QMainWindow` or a dedicated Qt Widgets shell, and plain
  Qt actions/menus.
- Keep the image workspace as the first visible surface.
- Keep legacy KStars shell as an explicit legacy target.
- Keep the first shell narrow: it may show a minimum image workspace and device
  connection surface before the full capture stack is extracted.

**Acceptance:**

- `starstudio` no longer constructs `KStars` as its top-level window.
- Closing auxiliary sky-map or legacy windows does not end the Star Studio
  process.
- The shell opens without KDE XML GUI, KActionCollection, or KAboutData.
- `zig build native-scout` shows that the Star Studio entry point is no longer
  the same source bundle as `kstars`.

**Gate:**

```bash
zig build
zig build runtime-contract
zig build native-scout
zig build check-kde-free
zig build test-ui
```

`zig build test-ui` still exercises legacy KStars/Ekos-based Star Studio
acceptance tests at this stage. SSB-02 keeps that coverage green, but SSB-02A
must split or replace those tests so the Star Studio product gate proves the new
Qt-only executable boundary instead of only the legacy helper path.

### SSB-02A: Extract Minimum Star Studio Product Boundary

**Purpose:** Stop using the full `KStarsLib` as the default Star Studio product
boundary before doing broad KDE replacement work.

**Depends on:** SSB-02.

**Primary changes:**

- Add first small Star Studio-owned libraries such as `starstudio_shell`,
  `starstudio_ui`, and `starstudio_runtime`.
- Move only the minimum launch, workspace, device-summary, and runtime-data
  lookup code required by the first Star Studio window into those targets.
- Use explicit adapter seams for any temporary legacy KStars services still
  needed by the product.
- Keep planetarium-heavy, setup-wizard, catalog-download, and legacy tools out
  of the default `starstudio` link graph.

**Acceptance:**

- The default `starstudio` target no longer links the full `KStarsLib`.
- `zig build check-kde-free` can measure Star Studio violations without being
  dominated by the legacy KStars shell.
- `zig build native-scout` reports fewer CMake and generated-code boundary
  references than the SSB-00 baseline.
- First launch remains image-workspace first and does not show KStars setup or
  missing-data branding.

**Gate:**

```bash
zig build
zig build native-scout
zig build check-kde-free
xvfb-run -a -s "-screen 0 1920x1200x24" ctest --test-dir .zig-cache/cmake-debug -R TestStarStudioProductBoundary --output-on-failure
zig build test-ui
```

The product-boundary test must link `starstudio_runtime`, `starstudio_ui`, and
`starstudio_shell` directly. Legacy KStars/Ekos UI tests may remain in
`zig build test-ui`, but they are not sufficient evidence for this ticket
without `TestStarStudioProductBoundary`.

### SSB-03: Replace KDE Translation Boundary

**Purpose:** Remove `KLocalizedString` from Star Studio-visible code.

**Depends on:** SSB-02A.

**Primary changes:**

- Add a Star Studio translation wrapper backed by Qt translation primitives.
- Replace `i18n`, `xi18n`, and `KLocalizedString` only in files reachable from
  the Star Studio shell.
- Leave legacy KStars translation calls untouched until their code is no longer
  linked into Star Studio.

**Acceptance:**

- Star Studio target builds without `KF6::I18n`.
- User-visible labels still render correctly.

**Gate:**

```bash
zig build
zig build native-scout
zig build check-kde-free
xvfb-run -a -s "-screen 0 1920x1200x24" ctest --test-dir .zig-cache/cmake-debug -R TestStarStudioProductBoundary --output-on-failure
zig build test-ui
```

### SSB-04: Replace Settings And Generated KConfig

**Purpose:** Remove KConfig and `.kcfg` generated settings from the Star Studio
target.

**Depends on:** SSB-03.

**Primary changes:**

- Add a Star Studio settings model backed by `QSettings` or a small explicit
  JSON/SQLite settings store.
- Move Star Studio shell, device list, optical train, and capture workspace
  preferences to the new model.
- Keep an import path from legacy KStars settings only if it is one-way and
  isolated.

**Acceptance:**

- Star Studio target no longer depends on `KConfig`, `KConfigGui`, or
  `kconfig_add_kcfg_files`.
- Settings persist across two launches.
- Defaults and user-changed values are distinguishable in device diagnostics.

**Gate:**

```bash
zig build
zig build native-scout
zig build check-kde-free
ctest --test-dir .zig-cache/cmake-debug -R StarStudioSettings --output-on-failure
zig build test-ui
```

### SSB-05: Replace KDE Dialogs And Notifications

**Purpose:** Make Star Studio dialogs match the GNOME HIG philosophy without
KDE widgets.

**Depends on:** SSB-04.

**Primary changes:**

- Replace `KMessageBox` with a Star Studio dialog wrapper backed by Qt Widgets.
- Replace `KConfigDialog` pages used by Star Studio with inline panels,
  popovers, or Star Studio preferences containers.
- Replace `KNotification` and `KNotifyConfig` with a portal/libnotify-capable
  abstraction, initially allowed to be a quiet in-app notification model.

**Acceptance:**

- Star Studio target no longer links `KF6::WidgetsAddons`,
  `KF6::Notifications`, or `KF6::NotifyConfig`.
- Error dialogs use Star Studio language and do not mention KStars setup.
- Device and data failures show next steps.

**Gate:**

```bash
zig build
zig build native-scout
zig build check-kde-free
xvfb-run -a -s "-screen 0 1920x1200x24" ctest --test-dir .zig-cache/cmake-debug -R '^(TestStarStudioProductBoundary|StarStudioFeedback)$' --output-on-failure
zig build test-ui
```

### SSB-06: Replace KIO And KNewStuff

**Purpose:** Remove KDE network/file transfer and catalog-download surfaces.

**Depends on:** SSB-05.

**Primary changes:**

- Replace `KIO` usage with `QFile` and `QSaveFile`; introduce Qt networking
  only after an explicit Star Studio catalog download flow exists.
- Replace `KNewStuff` catalog download with a Star Studio catalog/runtime data
  manager, keeping optional downloads out of the first product surface until
  consent, storage, failure, and cancel behavior are specified.
- Ensure all download paths are optional and do not block first launch.

**Acceptance:**

- Star Studio target no longer links `KF6::KIOFileWidgets` or
  `KF6::NewStuffWidgets`.
- First launch never opens legacy download or setup wizards for bundled data.

**Gate:**

```bash
zig build
zig build native-scout
zig build check-kde-free
xvfb-run -a -s "-screen 0 1920x1200x24" ctest --test-dir .zig-cache/cmake-debug -R '^(TestStarStudioProductBoundary|StarStudioAssets)$' --output-on-failure
zig build test-ui
```

### SSB-07: Split Star Studio Core From Legacy KStars Core

**Purpose:** Finish the Star Studio core split after the minimum product
boundary exists.

**Depends on:** SSB-06.

**Primary changes:**

- Create smaller libraries such as `starstudio_astro`, `starstudio_devices`,
  `starstudio_capture`, and `starstudio_ui`.
- Move only the code Star Studio needs into those targets.
- Keep planetarium-heavy and legacy tools behind explicit legacy targets.
- Remove temporary adapters introduced by SSB-02A when the corresponding
  Star Studio-owned service exists.

**Acceptance:**

- Star Studio link graph excludes KStars shell, legacy tools, KDE XML GUI, and
  unused setup wizards.
- `zig build native-scout` reports a smaller generated-code boundary than the
  baseline in SSB-00.
- Star Studio capture, device connection, and image workspace tests use
  Star Studio-owned libraries by default.

**Gate:**

```bash
zig build
zig build native-scout
zig build check-kde-free
xvfb-run -a -s "-screen 0 1920x1200x24" ctest --test-dir .zig-cache/cmake-debug -R '^(TestStarStudioProductBoundary|StarStudioCoreSplit)$' --output-on-failure
zig build test-ui
```

### SSB-08: Vendor INDI Runtime Sources

**Purpose:** Make device runtime and simulator behavior repository-owned.

**Depends on:** SSB-07.

**Primary changes:**

- Move INDI source ownership to `third_party/indi` using `git subtree`.
- Add `third_party/indi-3rdparty` using `git subtree`.
- Build the minimum runtime set first: server, camera simulator, telescope
  simulator, focuser simulator, wheel simulator, guider simulator, weather,
  rotator, dome, light panel, and GPS simulator.
- Keep optional hardware drivers off until explicitly enabled.

**Acceptance:**

- `zig build` does not require system `indiserver` or simulator drivers.
- Star Studio device connection tests use the vendored runtime.
- INDI 3rd-party source exists but only selected targets build by default.

**Gate:**

```bash
zig build
zig build indi-runtime
zig build test-ui
ctest --test-dir .zig-cache/cmake-debug -R StarStudio.*Simulator --output-on-failure
```

### SSB-09: Vendor Astronomy And Image Dependencies

**Purpose:** Remove system dependency drift for core astronomy and image
processing libraries.

**Depends on:** SSB-08.

**Primary changes:**

- Add repository-owned sources or archives for Eigen, CFITSIO, WCSLIB, libnova,
  ERFA, StellarSolver, LibRaw, LibXISF, and the OpenCV components actually used.
- Build only required OpenCV modules.
- Track licenses and source origins in a vendored dependency manifest.

**Acceptance:**

- `zig build` can build these libraries from repository-owned source inputs.
- `zig build check` reports no accidental system resolution for vendored
  libraries unless explicitly requested.
- The first slice vendors ERFA for test-time astrometry checks without
  resolving `liberfa` from the host.

**Gate:**

```bash
zig build
zig build astro-deps
zig build check
ldd zig-out/bin/starstudio
```

#### SSB-09A: Vendor ERFA Test Dependency

**Purpose:** Prove the vendored dependency pattern on the smallest astronomy
library before moving larger runtime dependencies such as CFITSIO, WCSLIB,
libnova, StellarSolver, LibRaw, LibXISF, or OpenCV.

**Depends on:** SSB-08.

**Primary changes:**

- Add ERFA source under `third_party/erfa` using `git subtree`.
- Add ERFA to `third_party/starstudio-dependencies.json`.
- Build `kstars_vendored_erfa` from repository-owned source during
  `BUILD_TESTING`.
- Keep `Tests/skyobjects/test_starobject` on the vendored `ERFA::ERFA` target.
- Add a dependency-surface evaluator that fails when ERFA resolves from
  `/usr/include` or `/usr/lib`.

**Acceptance:**

- `zig build astro-deps` builds `libkstars_vendored_erfa.a`.
- `TestStarobject` links against `libkstars_vendored_erfa.a`.
- `tools/eval_vendored_dependency_surface.sh` reports no system ERFA cache or
  Ninja references.

**Gate:**

```bash
zig build astro-deps
cmake --build .zig-cache/cmake-debug --target test_starobject -- -j"$(nproc)"
ctest --test-dir .zig-cache/cmake-debug -R TestStarobject --output-on-failure
zig build check
```

#### SSB-09B: Vendor libnova CMake Target

**Purpose:** Move the first runtime astronomy calculation dependency to
repository-owned source while preserving the legacy `NOVA_*` CMake variable
contract used by KStars and tests.

**Depends on:** SSB-09A.

**Primary changes:**

- Add libnova source under `third_party/libnova` using `git subtree`.
- Add libnova to `third_party/starstudio-dependencies.json`.
- Build `kstars_vendored_nova` from the upstream source list.
- Set `NOVA_INCLUDE_DIR` to the vendored include root and `NOVA_LIBRARIES` to a
  CMake target so existing consumers need no source changes.
- Extend the dependency-surface evaluator to fail when Nova resolves from
  `/usr/include/libnova` or `/usr/lib/libnova.so`.

**Acceptance:**

- `zig build astro-deps` builds `libkstars_vendored_nova.a`.
- `TestSkyPoint` links against `libkstars_vendored_nova.a`.
- `tools/eval_vendored_dependency_surface.sh` reports no system Nova cache or
  Ninja references.

**Gate:**

```bash
zig build astro-deps
cmake --build .zig-cache/cmake-debug --target test_skypoint -- -j"$(nproc)"
ctest --test-dir .zig-cache/cmake-debug -R TestSkyPoint --output-on-failure
zig build check
```

#### SSB-09C: Vendor CFITSIO CMake Target

**Purpose:** Move FITS file I/O to repository-owned CFITSIO source while
preserving the legacy `CFITSIO_*` CMake variable contract used by FITS viewer,
INDI camera, scheduler, and tests.

**Depends on:** SSB-09B.

**Primary changes:**

- Add CFITSIO source under `third_party/cfitsio` using `git subtree`.
- Add CFITSIO to `third_party/starstudio-dependencies.json`.
- Build upstream CFITSIO as a static vendored target through
  `kstars_vendored_cfitsio`.
- Remove the unused Fortran wrapper sources from the vendored C target.
- Keep warnings as errors for the target and record only target-local warning
  families that are upstream/generated-code compatibility exceptions.
- Set `CFITSIO_INCLUDE_DIR` and `CFITSIO_LIBRARIES` to the vendored target so
  existing consumers need no source changes.
- Sanitize the system StellarSolver imported target link interface so direct
  `libcfitsio.so` link entries do not re-enter the Star Studio link surface.

**Acceptance:**

- `zig build astro-deps` builds `libcfitsio.a`.
- `tools/eval_vendored_dependency_surface.sh` reports no system CFITSIO cache
  or Ninja references.
- FITS data tests build and run against the vendored CFITSIO target.
- Runtime contract notes that system StellarSolver may still load its own
  `libcfitsio.so` until StellarSolver is vendored.

**Gate:**

```bash
zig build astro-deps
cmake --build .zig-cache/cmake-debug --target testfitsdata -- -j"$(nproc)"
ctest --test-dir .zig-cache/cmake-debug -R FitsDataTest --output-on-failure
zig build check
```

#### SSB-09D: Vendor WCSLIB CMake Target

**Purpose:** Move FITS World Coordinate System parsing to repository-owned
WCSLIB source while keeping the legacy `WCSLIB_*` CMake variable contract used
by FITS, solver, and coordinate consumers.

**Depends on:** SSB-09C.

**Primary changes:**

- Add WCSLIB 8.5 source under `third_party/wcslib` from the official release
  archive and record its SHA-256 in `third_party/starstudio-dependencies.json`.
- Build the C-only static library through an ExternalProject-backed
  `kstars_vendored_wcslib` target.
- Configure WCSLIB with `--disable-shared`, `--disable-fortran`,
  `--disable-utils`, `--disable-flex`, `--without-pgplot`, and
  `--without-cfitsio` so the target stays focused on Star Studio's WCS parser
  need.
- Run the actual WCSLIB C library build with warnings as errors and only
  target-local generated-scanner warning exceptions.
- Install only the C library and headers into the build prefix; do not install
  upstream generated documentation.
- Set `WCSLIB_INCLUDE_DIR` and `WCSLIB_LIBRARIES` to the vendored imported
  target so existing consumers need no source changes.
- Sanitize the system StellarSolver imported target link interface so direct
  `libwcs.so` entries do not re-enter the Star Studio link surface.

**Acceptance:**

- `zig build astro-deps` builds `libwcs.a`.
- `tools/eval_vendored_dependency_surface.sh` reports no system WCSLIB cache
  or Ninja references.
- FITS data tests build and run against the vendored WCSLIB target.
- Runtime contract notes that system StellarSolver may still load its own WCS
  runtime dependency until StellarSolver is vendored.

**Gate:**

```bash
zig build astro-deps
cmake --build .zig-cache/cmake-debug --target testfitsdata -- -j"$(nproc)"
ctest --test-dir .zig-cache/cmake-debug -R FitsDataTest --output-on-failure
zig build check
```

#### SSB-09E: Vendor LibXISF CMake Target

**Purpose:** Remove the system `libXISF.so` dependency from KStarsLib-based
FITS tests and legacy image-loading paths while keeping Star Studio's current
Qt-only runtime free of a new XISF dependency.

**Depends on:** SSB-09D.

**Primary changes:**

- Add LibXISF source under `third_party/libxisf` pinned to upstream tag
  `v0.2.13` (`bfba76a39d2651719228841503b3a84cc5820362`).
- Add LibXISF to `third_party/starstudio-dependencies.json` with
  GPL-3.0-or-later license notes and dependency notes for lz4, pugixml, zlib,
  and optional zstd.
- Build upstream LibXISF as a static vendored target without changing existing
  KStarsLib consumers.
- Preserve the existing `LibXISF_FOUND`, `LibXISF_INCLUDE_DIR`,
  `LibXISF_LIBRARY`, and `LibXISF::LibXISF` CMake contract.
- Extend `tools/eval_vendored_dependency_surface.sh` so system
  `/usr/include` and `/usr/lib/libXISF.so` entries fail the vendored dependency
  gate.
- Keep the runtime contract explicit that this is a legacy/KStarsLib test
  dependency until Star Studio owns its FITS/XISF image path directly.

**Acceptance:**

- `zig build astro-deps` builds a repository-owned LibXISF target.
- `tools/eval_vendored_dependency_surface.sh` reports no system LibXISF cache
  or Ninja references.
- FITS data tests build and run with `HAVE_XISF` enabled.
- `ldd zig-out/bin/starstudio` does not gain `libXISF.so`.

**Gate:**

```bash
zig build astro-deps
cmake --build .zig-cache/cmake-debug --target testfitsdata -- -j"$(nproc)"
ctest --test-dir .zig-cache/cmake-debug -R FitsDataTest --output-on-failure
zig build check
ldd zig-out/bin/starstudio
```

#### SSB-09F: Vendor LibRaw CMake Target

**Purpose:** Remove the system `libraw.so` dependency from RAW image-loading
paths and KStarsLib-based tests without adding RAW runtime baggage to the
Star Studio shell before it owns that workflow.

**Depends on:** SSB-09E.

**Primary changes:**

- Add LibRaw source under `third_party/libraw` pinned to upstream tag `0.22.1`
  (`b860248a89d9082b8e0a1e202e516f46af9adb29`).
- Add LibRaw to `third_party/starstudio-dependencies.json` with
  `LGPL-2.1-or-later OR CDDL-1.0` license notes.
- Build only the required static RAW library first; keep examples, OpenMP, and
  Android packaging refresh as separate follow-up slices.
- Preserve the existing `LibRaw_FOUND`, `LibRaw_INCLUDE_DIR`, and
  `LibRaw_LIBRARIES` CMake variable contract used by KStarsLib and tests.
- Extend the dependency-surface evaluator to fail on `/usr/include/libraw` and
  `/usr/lib/libraw.so`.
- Add or identify a focused RAW fixture gate before claiming full RAW
  behavioral coverage.

**Acceptance:**

- `zig build astro-deps` builds a repository-owned LibRaw target.
- `tools/eval_vendored_dependency_surface.sh` reports no system LibRaw cache or
  Ninja references.
- A focused RAW loader smoke test exercises `FITSData::loadRAWImage` through a
  `.cr2` file extension and verifies LibRaw rejects invalid data clearly.
- A later fixture slice must add a small redistributable RAW success fixture
  before Star Studio claims end-user RAW workflow coverage.
- `ldd zig-out/bin/starstudio` does not gain `libraw.so`.

**Gate:**

```bash
zig build astro-deps
cmake --build .zig-cache/cmake-debug --target testfitsdata -- -j"$(nproc)"
ctest --test-dir .zig-cache/cmake-debug -R FitsDataTest --output-on-failure
zig build check
ldd zig-out/bin/starstudio
```

#### SSB-09G: Vendor StellarSolver And Its Direct Solver Stack

**Purpose:** Remove the remaining system StellarSolver runtime dependency that
can reintroduce system CFITSIO, WCSLIB, GSL, CURL, and Qt link assumptions
through the imported `StellarSolver::stellarsolver` target.

**Depends on:** SSB-09F.

**Primary changes:**

- Add StellarSolver source under `third_party/stellarsolver` pinned to a tag
  compatible with the current `find_package(StellarSolver REQUIRED 2.6)`
  contract; the current local package tracks the 2.7 ABI.
- Replace the system imported target with a repository-owned static or bundled
  target while preserving `StellarSolver::stellarsolver`.
- Link the vendored target to repository-owned CFITSIO and WCSLIB targets.
- Keep GSL as a documented system solver dependency for this slice and track it
  as a separate follow-up because StellarSolver 2.7 exposes it directly.
- Keep CURL/ZLIB in the runtime contract as remaining system support libraries;
  they are not reintroduced by the vendored StellarSolver shared-library path.
- Extend the dependency-surface evaluator to fail on
  `/usr/lib/libstellarsolver*`, `/usr/include/libstellarsolver`, and any
  reintroduced system CFITSIO/WCSLIB references.

**Acceptance:**

- `zig build astro-deps` builds a repository-owned StellarSolver target.
- Solver and FITS tests link without system StellarSolver, CFITSIO, or WCSLIB;
  GSL remains an explicit documented follow-up.
- Runtime contract no longer lists StellarSolver as the reason system CFITSIO
  or WCSLIB can appear.

**Gate:**

```bash
zig build astro-deps
zig build test-ui
zig build check
ldd zig-out/bin/starstudio
```

#### SSB-09H: Vendor Required OpenCV Modules

**Purpose:** Replace the broad system OpenCV package with only the source-owned
modules Star Studio and the solver stack actually use.

**Depends on:** SSB-09G.

**Primary changes:**

- Add a repository-owned OpenCV source input pinned to a specific release.
- Build only the required modules from the current link graph: `core`,
  `imgproc`, `imgcodecs`, `calib3d`, and `photo`, plus `flann` and
  `features2d` as transitive dependencies proven by the build.
- Avoid `pkg-config opencv4`'s broad all-module link surface.
- Extend the dependency-surface evaluator to fail on `/usr/include/opencv4`
  and `/usr/lib/libopencv_*.so` for vendored modules.

**Acceptance:**

- `zig build astro-deps` builds the required OpenCV modules from
  repository-owned source.
- FITS/image tests link against the vendored OpenCV module set.
- `ldd zig-out/bin/starstudio` does not show system OpenCV libraries.

**Gate:**

```bash
zig build astro-deps
zig build test-ui
zig build check
ldd zig-out/bin/starstudio
```

#### SSB-09I: Vendor GSL And CBLAS For The Solver Stack

**Purpose:** Remove the remaining direct system GSL and CBLAS dependency from
the vendored StellarSolver target.

**Depends on:** SSB-09H.

**Primary changes:**

- Add repository-owned GSL source input pinned to a specific release.
- Build the official static GSL and CBLAS libraries from the pinned release
  archive so KStars focus/statistics code and StellarSolver share the same
  repository-owned target contract.
- Replace `find_package(GSL REQUIRED)` resolution in the vendored
  StellarSolver path with repository-owned targets.
- Extend the dependency-surface evaluator to fail on `/usr/include/gsl`,
  `/usr/lib/libgsl.so`, and `/usr/lib/libgslcblas.so` for the Star Studio
  solver stack.

**Acceptance:**

- `zig build astro-deps` builds the vendored GSL/CBLAS targets.
- Solver and FITS tests link without system GSL or CBLAS.
- Runtime contract no longer lists GSL as a remaining system solver dependency.

**Gate:**

```bash
zig build astro-deps
zig build check
ldd zig-out/bin/starstudio
```

#### SSB-09J: Vendor Eigen Header Contract

**Purpose:** Remove the host Eigen CMake package requirement from the legacy
root CMake configure path while keeping the existing `Eigen3::Eigen` consumer
contract.

**Depends on:** SSB-09I.

**Primary changes:**

- Add Eigen source under `third_party/eigen` using `git subtree`.
- Add Eigen to `third_party/starstudio-dependencies.json`.
- Expose a repository-owned header-only `Eigen3::Eigen` interface target before
  falling back to `find_package(Eigen3 REQUIRED CONFIG)`.
- Extend the dependency-surface evaluator to fail on host Eigen include or
  CMake package resolution.

**Acceptance:**

- `zig build astro-deps` verifies the vendored Eigen target.
- KStarsLib and tests keep linking through `Eigen3::Eigen`.
- `tools/eval_vendored_dependency_surface.sh` reports no system Eigen cache or
  Ninja references.

**Gate:**

```bash
zig build astro-deps
zig build check
```

### SSB-10: Vendor Minimal Qt Source Inputs

**Purpose:** Make Qt source inputs repository-owned without pulling unnecessary
Qt modules.

**Depends on:** SSB-09J.

**Primary changes:**

- Add minimal Qt source inputs under `third_party/qt` or repository-owned
  source archives.
- Start with required modules only: `qtbase`, `qtsvg`, `qttools`, and any
  module still proven necessary by the current link graph.
- Build required plugins: platform, image formats, SQL SQLite driver, SVG, and
  accessibility support where applicable.

**Acceptance:**

- `zig build` can build against repository-owned Qt inputs.
- `zig-out/` contains required Qt plugins.
- Star Studio starts on a clean target image without system Qt packages.

**Gate:**

```bash
zig build
QT_DEBUG_PLUGINS=1 xvfb-run -a timeout 15s zig-out/bin/starstudio
zig build test-ui
```

#### SSB-10A: Freeze Qt Runtime And Plugin Surface

**Purpose:** Make the Qt runtime bundle requirement measurable before wiring
repository-owned Qt build outputs into the product graph.

**Depends on:** SSB-09I.

**Primary changes:**

- Add a verifier that reports the Qt shared libraries required by
  `zig-out/bin/starstudio`.
- Report the plugin candidates needed by the first portable bundle:
  platforms, image formats, SVG icon/image support, SQLite SQL driver, and XCB
  GL integration plugins.
- Keep the first gate in report mode because SSB-10B owns copying plugins into
  `zig-out/`.

**Acceptance:**

- `zig build qt-runtime-surface` reports the current Qt library and plugin
  surface.
- The verifier can be switched to strict mode when `zig-out/plugins` becomes
  part of the product bundle.
- The plan names the plugin categories that must be bundled before SSB-10 is
  complete.

**Gate:**

```bash
zig build qt-runtime-surface
zig build check
```

#### SSB-10B: Add Repository-Owned Qt Source Manifest

**Purpose:** Track Qt source ownership before building Qt from source.

**Depends on:** SSB-10A.

**Primary changes:**

- Add pinned source records for `qtbase`, `qtsvg`, and any additional module
  still proven necessary by SSB-10A evidence.
- Record checksums, licenses, local patch directories, and update commands in
  `third_party/starstudio-dependencies.json`.
- Add placeholder patch notes for each Qt module.

**Acceptance:**

- The dependency manifest identifies every Qt source archive required by the
  product bundle.
- `zig build check` fails if a required Qt source record or patch note is
  missing.

**Gate:**

```bash
zig build qt-source-manifest
zig build check
```

#### SSB-10C: Bundle Host Qt Runtime Plugins As A Transitional Gate

**Purpose:** Prove the `zig-out/plugins` runtime layout before replacing host
Qt binaries with repository-owned Qt build outputs.

**Depends on:** SSB-10B.

**Primary changes:**

- Copy only the plugin categories required by the Star Studio executable into
  `zig-out/plugins`.
- Set or document the launch-time plugin search path used by the Star Studio
  runner and release bundle.
- Turn the Qt runtime verifier strict for missing bundled plugins.

**Acceptance:**

- `zig-out/plugins` contains the required platform, image, SVG/icon, SQLite,
  and XCB/Wayland support plugins.
- A strict Qt runtime plugin step passes after bundling is introduced.
- Non-headless UI tests still pass using the bundled plugin layout.

**Gate:**

```bash
zig build
zig build qt-runtime-bundle
zig build test-ui
```

#### SSB-10D: Build Minimal Qt From Repository-Owned Sources

**Purpose:** Replace host Qt development packages with repository-owned Qt
build outputs for the Star Studio product target.

**Depends on:** SSB-10C.

**Primary changes:**

- First land `SSB-10D.0` by caching the Qt source archives under
  `third_party/qt/sources`, verifying their SHA-256 values offline, and
  reporting product host-Qt runtime debt separately from legacy UI-test debt.
- Land `SSB-10D.1` by extracting those repository-owned archives into
  `.zig-cache/qt-src` with checksum and license-directory checks.
- Land `SSB-10D.2` by building an opt-in `qtbase` prefix from the cached
  sources before wiring the default Star Studio configure to it.
- Land `SSB-10D.3` by compiling and launching Star Studio product-boundary code
  against that prefix, with host Qt libraries treated as a smoke failure.
- Land `SSB-10D.4` by promoting `qtsvg` into the first-class Qt prefix build
  and copying `zig-out/plugins` from `.zig-cache/qt-prefix/plugins`.
- Land `SSB-10D.5` by building the Star Studio executable through a standalone
  product CMake project that links only against `.zig-cache/qt-prefix`.
- Land `SSB-10D.6` by promoting `zig build`, `zig build run`,
  `zig build runtime-contract`, and `zig build qt-runtime-surface` to the
  repository-owned Qt product path while keeping the legacy CMake path explicit.
- Build the minimal Qt module set from repository-owned Qt source inputs with
  warnings treated as errors where the upstream build system supports it.
- Point Star Studio configure at the repository-owned Qt prefix.
- Keep the legacy host-Qt path explicit and non-default if it remains useful
  for comparison.

**Acceptance:**

- `zig build qt-archive-cache` proves each Qt archive is present locally and
  matches the manifest checksum.
- `zig build qt-source-tree` rebuilds the local Qt source tree from cached
  archives without network access.
- `zig build qt-prefix` produces `.zig-cache/qt-prefix/lib/cmake/Qt6` and the
  required QtCore, QtGui, QtWidgets, XCB platform, and SQLite driver outputs.
- `zig build qt-prefix-smoke` links Star Studio product-boundary code to
  `.zig-cache/qt-prefix/lib/libQt6*.so`, not `/usr/lib/libQt6*.so`.
- `zig build qt-prefix-runtime-bundle` copies the required platform, SVG/icon,
  SQLite, and XCB/Wayland plugins from `.zig-cache/qt-prefix/plugins`.
- `zig build qt-prefix-product` writes `zig-out/bin/starstudio` from the
  standalone Star Studio product build and fails if `ldd` resolves Qt from
  `/usr/lib` or finds any `libKF6*`.
- `zig build` and `zig build runtime-contract` use that standalone product
  output rather than reinstalling the legacy CMake `starstudio` binary.
- `zig build qt-runtime-surface` reports `product_host_qt_library_remains` and
  `product_test_host_qt_library_remains` separately from legacy UI tests.
- `zig build` can build Star Studio against the repository-owned Qt prefix.
- `ldd zig-out/bin/starstudio` resolves Qt libraries from `zig-out/` or the
  repository-owned build prefix, not `/usr/lib`.
- `zig build test-ui` passes non-headless with the repository-owned Qt runtime.

**Gate:**

```bash
zig build qt-archive-cache
zig build qt-source-tree
zig build qt-prefix
zig build qt-prefix-smoke
zig build qt-prefix-runtime-bundle
zig build qt-prefix-product
zig build
zig build runtime-contract
zig build qt-runtime-surface
```

### SSB-11: Make Zig The Real Build Graph Owner

**Purpose:** Move from Zig wrapping generated-code backends to Zig owning the
default product graph.

**Depends on:** SSB-10.

**Primary changes:**

- Land `SSB-11.0` by adding an opt-in `zig build zig-native-product` gate that
  compiles the current Star Studio product sources with Zig `Compile` steps,
  links them to the repository-owned Qt prefix, and audits the resulting
  binary for host Qt and KDE Frameworks.
- Land `SSB-11.1` by making the default `zig build` product install that Zig
  `Compile` output at `zig-out/bin/starstudio`, while keeping the CMake-backed
  `qt-prefix-product` step available as an explicit compatibility comparison.
- Keep small helper invocations for `moc`, `uic`, and `rcc`, but define their
  inputs and outputs in `build.zig`.
- Remove default product dependence on CMake target discovery.
- Leave CMake only as a legacy compatibility path.

**Acceptance:**

- `zig build --help` shows the product steps without CMake wording in default
  descriptions.
- `zig build zig-native-product` writes `zig-out/bin/starstudio` from
  Zig-owned C++ source inputs and fails if `ldd` resolves Qt from `/usr/lib` or
  finds any `libKF6*`.
- `zig build starstudio`, `zig build runtime-contract`, and `zig build
  qt-runtime-surface` use that Zig-owned product path instead of the
  CMake-backed `qt-prefix-product` output.
- `legacy-cmake-*` targets are optional.

**Gate:**

```bash
zig build zig-native-product
zig build
zig build check
zig build check-kde-free
zig build test-ui
```

### SSB-12: Produce The Portable Star Studio Bundle

**Purpose:** Make the output usable without installing system Star Studio data,
KDE Frameworks, INDI runtime, or Qt plugins.

**Depends on:** SSB-11.

**Primary changes:**

- Land `SSB-12.0` by introducing `zig build release` as the portable bundle
  gate, copying Qt runtime libraries into `zig-out/lib`, switching the product
  RUNPATH to `$ORIGIN/../lib`, and installing product data under
  `share/starstudio` with a local `bin/qt.conf` for plugin discovery.
- Land `SSB-12.1` by copying the vendored INDI simulator runtime into the
  release bundle, building the vendored POSIX INDI client library, and auditing
  simulator binary RUNPATH values for portable `$ORIGIN/../lib` lookup.
- Land `SSB-12.2` by configuring that INDI runtime against repo-owned CFITSIO,
  libnova, GSL/CBLAS, and LibXISF archives, forcing those static archives to be
  position independent, and failing the runtime bundle if those libraries
  regress to `/usr/lib` dynamic links.
- Land `SSB-12.3` by adding a release-wide ELF/link audit over `zig-out/bin`,
  `zig-out/lib`, and `zig-out/plugins` so every remaining system runtime
  library is visible from `zig build release`.
- Land `SSB-12.4` by keeping the GTK3 Qt platform theme plugin out of the
  default portable bundle, because it brings a large host GTK stack into an
  otherwise Qt-owned Star Studio runtime.
- Land `SSB-12.5` by configuring the repository-owned Qt prefix to prefer Qt's
  bundled zlib, DoubleConversion, FreeType, HarfBuzz, libjpeg, libpng, PCRE2,
  and SQLite implementations, disabling CUPS and GTK3 at configure time, and
  reconfiguring the prefix automatically when the Star Studio configure
  contract changes.
- Land `SSB-12.6` by adding a `qt-prefix-config` release gate that fails if
  Qt's `config.summary` regresses to system zlib, DoubleConversion, FreeType,
  HarfBuzz, libjpeg, libmd4c, libpng, PCRE2, SQLite, GLib, ICU, libb2, CUPS, or
  GTK3.
- Land `SSB-12.7` by disabling host GLib, ICU, libb2, and zstd-backed MIME
  database compression in the repository-owned Qt prefix. GCC 16 currently
  still reports warnings while building upstream Qt sources even with
  `-warnings-are-errors`; track that as external-source warning debt before
  claiming the whole self-sufficient build goal complete.
- Land `SSB-12.8` by replacing the broad `libQt6*.so*` release copy with the
  Qt library stems required by the Star Studio shell and bundled desktop
  plugins. This keeps EGLFS/KMS and other unused Qt support libraries out of the
  default portable desktop bundle.
- Land `SSB-12.9` by keeping optional platform input context plugins out of the
  default portable bundle. They may be added later by an explicit desktop
  integration profile, but they should not expand the baseline runtime surface.
- Land `SSB-12.10` by promoting the removed host desktop support stack to a
  release audit failure. GLib, GObject, GThread, GUDev, PCRE2, ICU, libb2, and
  libmd4c must not quietly re-enter the default portable bundle.
- Land `SSB-12.11` by vendoring libev 4.33 and pointing the vendored INDI
  runtime at the repository-built static libev archive. This removes the first
  remaining INDI server-only dynamic runtime dependency from the portable
  bundle.
- Land `SSB-12.12` by removing libcurl from the shared `libindidriver` link
  interface. The bundled Star Studio simulators do not use curl directly, so
  curl should not remain a transitive runtime dependency for every simulator.
- Land `SSB-12.13` by disabling QtCore zstd support in the repository-owned Qt
  prefix. The release audit now fails if libzstd returns through QtCore or a Qt
  plugin.
- Land `SSB-12.14` by pointing the bundled INDI simulator runtime at the
  repository-owned Qt prefix's static bundled libjpeg. The release audit now
  fails if libjpeg returns as a host runtime dependency.
- Land `SSB-12.15` by adding FFTW 3.3.11 under `third_party/fftw` and linking
  the INDI simulator runtime to its static PIC `libfftw3.a`. Keep DSP-enabled
  simulators intact; fail audits if host libfftw3 returns.
- Land `SSB-12.16` by building a static PIC zlib from the repository-owned
  `third_party/libxisf/zlib` source and using it for the INDI simulator
  runtime. The release audit now fails if host libz returns through INDI.
- Land `SSB-12.17` by disabling QtCore liburing support in the repository-owned
  Qt prefix. The default product shell does not need liburing-specific file I/O,
  and the release audit now fails if host liburing returns.
- Land `SSB-12.18` by omitting Qt's XCB OpenGL integration plugins from the
  default portable bundle. The Star Studio shell is QWidget/raster-first, and
  the release audit now fails if the GLX-only `libxcb-glx` runtime returns.
- Land `SSB-12.19` by bundling Qt Wayland's `xdg-shell` integration alongside
  the Wayland platform plugin. A GNOME Wayland launch must not report missing
  shell integrations before falling back or opening the Star Studio shell.
- Land `SSB-12.20` by vendoring Adwaita Fonts and bundling the selected font
  files under `zig-out/lib/fonts`. A copied Star Studio bundle must not warn
  that Qt cannot find its font directory before the shell opens.
- Land `SSB-12.21` by adding a final `zig build completion-evidence` gate that
  depends on release, KDE-free, native-scout, check, and non-headless UI
  evidence. The gate must also launch `zig-out/bin/starstudio` under Xvfb and
  fail on missing data, platform plugin, shell-integration, font, or KStars
  setup regressions.
- Land `SSB-12.22` by removing Qt Wayland cache reliance from the repository
  Qt prefix. The prefix builder must configure, build, install, and verify
  `qtwayland` from `third_party/qt` sources whenever a clean Zig cache is used.
- Land `SSB-12.23` by adding a clean-checkout KDE-free build gate. The gate
  must refuse hosts that already provide `libKF6` or `libKF5`, archive the
  current commit into a fresh worktree, run plain `zig build`, and fail if the
  legacy CMake cache, KDE build logs, or KDE runtime links appear.
- Land `SSB-12.24` by removing the final release gate's dependency on the
  top-level legacy Ninja graph for the vendored INDI runtime. The release gate
  now builds only the required vendored dependency targets through a separate
  Makefiles build directory, configures `submodules/indi` directly, installs
  the simulator runtime, and runs `tools/eval_vendored_indi_runtime.sh`.
- Land `SSB-12.25` by removing the non-headless Star Studio acceptance gate's
  dependency on the top-level legacy Ninja graph. The acceptance runner now
  prepares its small legacy UI test binaries through a separate Makefiles build
  directory before running the existing CTest and GNOME HIG checks.
- Land `SSB-12.26` by narrowing the clean-checkout KDE-free log guard so Qt's
  own bundled `Qt6/3rdparty/extra-cmake-modules` install log is not treated as
  a KDE Frameworks regression. The gate must still fail on `Found KF6`,
  `libKF6`, `KDE Frameworks`, legacy setup dialogs, and any other unbundled ECM
  evidence outside the Qt-owned prefix.
- Add `zig build release`.
- Produce a deterministic portable layout:

```text
zig-out/
  bin/starstudio
  bin/qt.conf
  lib/
  plugins/
  share/starstudio/
  share/indi/
```

- Rename remaining product runtime data from `share/kstars` to
  `share/starstudio`, keeping a compatibility lookup only while legacy code is
  still linked.

**Acceptance:**

- A copied `zig-out/` directory runs on a clean supported Linux target with no
  system KDE Frameworks.
- `zig build release` verifies `zig-out/bin/starstudio`, `zig-out/lib`,
  `zig-out/plugins`, and `zig-out/share/starstudio` from the default Zig product
  graph.
- `zig build release` also verifies `zig-out/share/indi/drivers.xml`,
  `zig-out/bin/indiserver`, and the bundled INDI simulator binaries and
  libraries.
- The INDI simulator bundle does not dynamically link system `libnova`,
  `libcfitsio`, `libgsl`, `libgslcblas`, `libXISF`, or disabled Theora/Ogg
  runtime libraries.
- `zig build release-runtime-surface` reports bundled ELF files, bundled
  libraries, remaining system libraries, and fails on missing links, KDE
  Frameworks, host Qt, or core vendored dependency regressions.
- The default Qt plugin bundle does not include `platformthemes/libqgtk3.so`;
  GNOME HIG alignment remains a Star Studio UI responsibility rather than a
  host GTK theme dependency.
- Missing runtime data errors mention Star Studio assets and diagnostics, not
  broken KStars setup.
- `ldd zig-out/bin/starstudio` shows no KDE Frameworks.

**Gate:**

```bash
zig build release
ldd zig-out/bin/starstudio
xvfb-run -a timeout 15s zig-out/bin/starstudio
zig build test-ui
zig build completion-evidence
zig build clean-kde-free-build
```

## Dependency Policy

Use `third_party/` for repository-owned source inputs:

```text
third_party/
  indi/
  indi-3rdparty/
  qt/
  eigen/
  cfitsio/
    patches recorded in third_party/patches/cfitsio/
  wcslib/
  libnova/
  erfa/
  stellarsolver/
  libraw/
  libxisf/
    zlib/
  opencv/
  libev/
  fftw/
```

Each vendored dependency must include:

- upstream URL
- source revision or archive checksum
- license summary
- local patches directory, if any
- Zig build entry point or adapter
- update command
- verification command

Do not vendor optional dependencies until a Star Studio product path needs
them.

## KDE Removal Map

| KDE surface | Star Studio replacement |
| --- | --- |
| `KXmlGuiWindow` | Qt-only Star Studio shell |
| `KActionCollection`, `KActionMenu` | `QAction`, `QMenu`, explicit command model |
| `KAboutData` | Star Studio about metadata |
| `KLocalizedString`, `i18n` | Qt translation wrapper |
| `KConfig`, `.kcfg`, `KConfigDialog` | Star Studio settings model |
| `KMessageBox` | Star Studio dialog wrapper |
| `KIO`, `KJob` | `QFile`, `QSaveFile`, explicit Qt networking only after product flow design |
| `KNotifications`, `KNotifyConfig` | Star Studio notification abstraction |
| `KNewStuff` | Star Studio catalog/runtime data manager |
| `KDEInstallDirs`, ECM install helpers | Zig install layout |

## Stop Conditions

Pause and update this document before continuing if:

- a ticket requires weakening warnings-as-errors
- a ticket makes Star Studio require a system KDE Framework again
- a vendored dependency makes the default build impractically slow without a
  cache strategy
- a license obligation changes product distribution requirements
- a Star Studio acceptance gate no longer represents the user journey

## Progress Log

Append completed commits here as tickets land.

| Ticket | Commit | Notes |
| --- | --- | --- |
| SSB-00 | this commit | Added runtime contract baseline, verifier, Zig step, and launch-smoke gate |
| SSB-01 | this commit | Added report-mode KDE-free gate with optional fail mode |
| SSB-02 | this commit | Added Qt-only Star Studio shell target and runtime boundary gate |
| SSB-02A | this commit | Extracted Star Studio-owned runtime, UI, and shell product boundary libraries |
| SSB-03 | this commit | Added Qt-backed Star Studio translation boundary and verifier coverage |
| SSB-04 | this commit | Added QSettings-backed Star Studio settings model and diagnostics coverage |
| SSB-05 | this commit | Added Qt-backed Star Studio feedback dialog and inline notification boundary |
| SSB-06 | this commit | Added Qt-backed Star Studio runtime asset manager and first-launch catalog guard |
| SSB-07 | this commit | Split capture, device, and site state into Star Studio-owned core libraries |
| SSB-08 | this commit | Added a Zig vendored INDI runtime gate and moved test driver metadata to the runtime prefix |
| SSB-09A | this commit | Vendored ERFA as the first astronomy dependency slice and added a system-resolution guard |
| SSB-09B | this commit | Vendored libnova behind the existing NOVA CMake variable contract |
| SSB-09C | this commit | Vendored CFITSIO behind the existing CFITSIO CMake variable contract |
| SSB-09D | 2a71113bba | Vendored WCSLIB behind the existing WCSLIB CMake variable contract |
| SSB-09E | this commit | Vendored LibXISF behind the existing LibXISF CMake target and variable contract |
| SSB-09F | this commit | Vendored LibRaw behind the existing LibRaw CMake variable contract |
| SSB-09G | this commit | Vendored StellarSolver behind the existing StellarSolver::stellarsolver target contract |
| SSB-09H | this commit | Vendored OpenCV behind the existing OpenCV CMake variable contract |
| SSB-09I | 139e71d4a8 | Vendored GSL and CBLAS behind the existing GSL::gsl target contract |
| SSB-09J | this commit | Vendored Eigen behind the existing Eigen3::Eigen header-only target contract |
| SSB-10A | 3562117bae | Added a Qt runtime and plugin surface gate for the Star Studio product boundary |
| SSB-10B | c567ecceb0 | Added pinned Qt source archive records and patch-note gates |
| SSB-10C | 026f057ff1 | Bundled transitional Qt runtime plugins under `zig-out/plugins` and added a strict plugin gate |
| SSB-10D.0 | c012259b37 | Cached repository-owned Qt source archives and split product host-Qt debt from legacy test debt |
| SSB-10D.1 | 42da78bd1f | Added a cache-only Qt source extraction gate for repository-owned archives |
| SSB-10D.2 | 2c20bd017a | Added an opt-in qtbase prefix build from repository-owned source archives |
| SSB-10D.3 | 7331282912 | Added a Star Studio product smoke build against the repository-owned Qt prefix |
| SSB-10D.4 | 4828138923 | Promoted QtSvg into the repository-owned Qt prefix and bundled plugins from that prefix |
| SSB-10D.5 | 5f871d0fcc | Added a standalone Star Studio product build that links against the repository-owned Qt prefix |
| SSB-10D.6 | 155c587d60 | Promoted the default Zig product and runtime gates to the repository-owned Qt prefix path |
| SSB-11.0 | 102998062e | Added an opt-in Zig Compile product graph for the Star Studio Qt-only shell |
| SSB-11.1 | a29225c7e0 | Promoted the default Star Studio product path to the Zig Compile output |
| SSB-11.2 | this commit | Removed legacy CMake product reuse from default Make/Zig runtime bundle paths and reused completed Qt prefixes without invoking CMake |
| SSB-12.0 | 5a8d6b57cc | Added the first portable bundle gate with local Qt libraries and Star Studio runtime data |
| SSB-12.1 | be51a041de | Bundled the vendored INDI simulator runtime into the portable release layout |
| SSB-12.2 | 33a127a84 | Pointed the bundled INDI runtime at repo-owned astronomy/image archives and added system-link regression gates |
| SSB-12.3 | 7e87946824 | Added a release-wide ELF dependency surface audit for the portable bundle |
| SSB-12.4 | 7e87946824 | Excluded the GTK3 Qt platform theme plugin from the default portable bundle |
| SSB-12.5 | 3f2316a5a | Preferred bundled Qt 3rd-party libraries and disabled host CUPS/GTK3 in the repository-owned Qt prefix |
| SSB-12.6 | 53a4cf30a | Added a release gate for Qt prefix `config.summary` bundled-library regressions |
| SSB-12.7 | f5f37f1b | Removed additional host GLib, ICU, libb2, libmd4c, and zstd pressure from the repository-owned Qt prefix |
| SSB-12.8 | 301c2f6b | Trimmed the release Qt runtime copy to the Star Studio shell and bundled desktop plugin library stems |
| SSB-12.9 | 3e812dbd | Omitted optional platform input context plugins from the default portable desktop bundle |
| SSB-12.10 | 8d6e86be | Failed the release audit if removed host desktop support libraries re-enter the bundle |
| SSB-12.11 | 948841b | Vendored static libev for the INDI server runtime |
| SSB-12.12 | 13b48c0 | Removed curl from the shared INDI simulator runtime surface |
| SSB-12.13 | 0e3a912 | Disabled QtCore zstd support in the repository-owned Qt prefix |
| SSB-12.14 | 20a87a4 | Reused the repository-owned Qt bundled libjpeg for the INDI runtime |
| SSB-12.15 | 5d4d7ac | Added a vendored static FFTW3 build for the INDI runtime |
| SSB-12.16 | 7cfb719 | Reused repository-owned zlib sources for a static INDI runtime link |
| SSB-12.17 | 7ffdec1 | Disabled QtCore liburing support in the repository-owned Qt prefix |
| SSB-12.18 | 3574985 | Omitted XCB OpenGL integration plugins from the default portable bundle |
| SSB-12.19 | 49ba8b0 | Bundled Qt Wayland xdg-shell integration for GNOME Wayland launches |
| SSB-12.20 | 3bf7d5c | Vendored Adwaita Fonts for the portable Qt font directory |
| SSB-12.21 | a2a5a75d6e | Added and ran the final self-sufficient build completion evidence gate |
| SSB-12.22 | be7d15a4f | Made Qt Wayland an explicit repository-owned Qt prefix build module |
| SSB-12.23 | be7d15a4f | Added a clean-checkout KDE-free Zig build evidence gate |
| SSB-12.24 | 2738595d | Removed the release gate's remaining top-level legacy Ninja dependency for vendored INDI |
| SSB-12.25 | 2738595d | Removed the UI acceptance gate's remaining top-level legacy Ninja dependency |
| SSB-12.26 | c856b83b | Refined the clean-checkout KDE-free log guard and passed it in an Arch container |
