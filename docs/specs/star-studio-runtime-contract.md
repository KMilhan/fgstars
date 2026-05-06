# Star Studio Runtime Contract Baseline

## Status

SSB-00 baseline captured on 2026-05-07. This document records the current
runtime contract before KDE removal and repository-owned dependency work.

## Build Entry Point

The current product entry point is:

```bash
zig build
```

The Zig build file still configures and builds the legacy CMake backend. The
default product step builds the CMake `starstudio` target and installs selected
runtime data into `zig-out/`.

## Runtime Outputs

The current `zig build` output includes:

| Path | Current role |
| --- | --- |
| `zig-out/bin/starstudio` | Star Studio executable copied from the CMake build directory |
| `zig-out/share/kstars/` | Runtime data copied from `kstars/data` |
| `zig-out/share/kstars/citydb.sqlite` | Required city database used during first launch |

The data path is still `share/kstars`. Renaming product data to
`share/starstudio` belongs to later self-sufficient bundle work while legacy
KStars code is still linked.

## Launch Contract

The current launch smoke contract is:

```bash
xvfb-run -a timeout 10s zig-out/bin/starstudio
```

Exit code `124` is acceptable for this smoke check because the GUI process is
expected to stay open until the timeout stops it. The check fails if the log
contains the `citydb.sqlite` critical-file dialog or the legacy broken-setup
message.

## Star Studio Target Boundary

The current CMake target boundary is intentionally recorded as legacy:

- `starstudio` uses the same application sources as `kstars`.
- `starstudio` defines `STARSTUDIO_ENTRYPOINT`.
- `starstudio` links the full `KStarsLib`.
- `KStarsLib` pulls the KDE Frameworks and astronomy/image dependencies listed
  below.

This is the baseline that SSB-02 and SSB-02A must reduce.

## Direct KDE Framework Surface

`KStarsLib` directly links these KDE Framework targets today:

- `KF6::I18n`
- `KF6::XmlGui`
- `KF6::NewStuffWidgets`
- `KF6::KIOFileWidgets`
- `KF6::WidgetsAddons`
- `KF6::Plotting`
- `KF6::Notifications`
- `KF6::NotifyConfig` when found

## Runtime KDE Framework Surface

`ldd zig-out/bin/starstudio` currently resolves these KDE Framework libraries:

- `libKF6Archive.so.6`
- `libKF6Attica.so.6`
- `libKF6Bookmarks.so.6`
- `libKF6BookmarksWidgets.so.6`
- `libKF6BreezeIcons.so.6`
- `libKF6Codecs.so.6`
- `libKF6ColorScheme.so.6`
- `libKF6Completion.so.6`
- `libKF6ConfigCore.so.6`
- `libKF6ConfigGui.so.6`
- `libKF6ConfigWidgets.so.6`
- `libKF6CoreAddons.so.6`
- `libKF6Crash.so.6`
- `libKF6GlobalAccel.so.6`
- `libKF6GuiAddons.so.6`
- `libKF6I18n.so.6`
- `libKF6I18nQml.so.6`
- `libKF6IconThemes.so.6`
- `libKF6IconWidgets.so.6`
- `libKF6ItemViews.so.6`
- `libKF6JobWidgets.so.6`
- `libKF6KIOCore.so.6`
- `libKF6KIOFileWidgets.so.6`
- `libKF6KIOGui.so.6`
- `libKF6KIOWidgets.so.6`
- `libKF6NewStuffCore.so.6`
- `libKF6NewStuffWidgets.so.6`
- `libKF6Notifications.so.6`
- `libKF6NotifyConfig.so.6`
- `libKF6Package.so.6`
- `libKF6Plotting.so.6`
- `libKF6Service.so.6`
- `libKF6Solid.so.6`
- `libKF6Syndication.so.6`
- `libKF6WidgetsAddons.so.6`
- `libKF6WindowSystem.so.6`
- `libKF6XmlGui.so.6`

## Qt Surface

`ldd zig-out/bin/starstudio` currently resolves these Qt libraries from the
system:

- `libQt6Concurrent.so.6`
- `libQt6Core.so.6`
- `libQt6DBus.so.6`
- `libQt6DataVisualization.so.6`
- `libQt6Gui.so.6`
- `libQt6Network.so.6`
- `libQt6OpenGL.so.6`
- `libQt6PrintSupport.so.6`
- `libQt6Qml.so.6`
- `libQt6QmlMeta.so.6`
- `libQt6QmlModels.so.6`
- `libQt6QmlWorkerScript.so.6`
- `libQt6Quick.so.6`
- `libQt6QuickWidgets.so.6`
- `libQt6Sql.so.6`
- `libQt6Svg.so.6`
- `libQt6SvgWidgets.so.6`
- `libQt6WaylandClient.so.6`
- `libQt6WebSockets.so.6`
- `libQt6Widgets.so.6`
- `libQt6Xml.so.6`

## Astronomy, Device, And Image Dependency Surface

`ldd zig-out/bin/starstudio` currently resolves these astronomy, device, and
image-processing libraries from the system:

- `libXISF.so.0`
- `libcblas.so.3`
- `libcfitsio.so.10`
- `libcurl.so.4`
- `libgsl.so.28`
- `libindiclient.so.2`
- `libnova-0.16.so.0`
- `libopencv_calib3d.so.413`
- `libopencv_core.so.413`
- `libopencv_features2d.so.413`
- `libopencv_flann.so.413`
- `libopencv_imgcodecs.so.413`
- `libopencv_imgproc.so.413`
- `libopencv_photo.so.413`
- `libraw.so.25`
- `libstellarsolver6.so.2`
- `libwcs.so.8`
- `libz.so.1`
- `libzstd.so.1`

The configure cache still resolves several core source inputs from `/usr`,
including INDI client libraries, LibRaw, LibXISF, OpenCV, StellarSolver, GSL,
CURL, ZLIB, and Qt/KDE package directories. ERFA, libnova, CFITSIO, and WCSLIB
now have repository-owned source inputs under `third_party/` for their
validated build paths.

The runtime `ldd` surface can still show StellarSolver-owned astronomy stack
entries while the product uses the system StellarSolver shared library because
that library has its own runtime dependencies. The Star Studio direct CMake and
Ninja link surface is guarded by `zig build astro-deps`; removing the remaining
runtime CFITSIO or WCSLIB entries depends on vendoring StellarSolver and its
astronomy/image stack.

## INDI Runtime Boundary

The build tree exposes a vendored INDI test-runtime target under the legacy
CMake backend, including `indiserver` and the simulator drivers for telescope,
CCD, focuser, wheel, guider, weather, rotator, dome, light panel, and GPS.

That runtime is not part of the default `zig build` product bundle yet. SSB-08
must move the required INDI runtime and selected third-party sources under
`third_party/` and make the Star Studio product tests use that repository-owned
runtime by default.

## Verification

Run:

```bash
zig build
tools/eval_starstudio_runtime_contract.sh --launch-smoke
```

The verifier checks:

- `zig-out/bin/starstudio` exists and is executable
- `zig-out/share/kstars/citydb.sqlite` exists and is non-empty
- the CMake target still records the current `starstudio` to `KStarsLib`
  baseline
- `ldd` can enumerate the current KDE, Qt, and astronomy/image/device runtime
  libraries
- the launch smoke does not show the `citydb.sqlite` critical-file dialog
