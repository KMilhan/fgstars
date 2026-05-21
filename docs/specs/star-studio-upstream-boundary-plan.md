# Star Studio Upstream Boundary Plan

## Status

Active plan for separating Star Studio product work from upstream-tracked
KStars and Ekos code.

## Goal

Keep KStars and Ekos close enough to upstream that merges remain routine, while
Star Studio becomes the product surface for capture-first GNOME HIG work.

Star Studio should stop improving itself by reshaping legacy Ekos windows. It
should consume smaller service boundaries for device control, image capture,
target finding, and alignment.

## Scope

This plan covers:

- reverting Star Studio-specific changes from upstream-tracked KStars and Ekos
  files
- keeping legacy KStars tests visible but outside the default Star Studio gate
- strengthening the existing `kstars/starstudio/` product boundary
- adding an opt-in `starstudio-zig` experiment only after the default product
  path is protected
- documenting progress through repository plan files instead of issue comments

This plan does not cover:

- rewriting KStars in Zig
- replacing CMake globally
- deleting legacy KStars tests
- hiding upstream test failures by removing test sources
- making `libqt6zig` the default release path before it has screenshot-backed
  product evidence

## Ownership Boundaries

| Area | Ownership | Policy |
| --- | --- | --- |
| `kstars/` upstream application code | Upstream-tracked | Revert local Star Studio UX edits unless they are required as a narrow backend adapter |
| `kstars/ekos/` legacy UI code | Upstream-tracked | Do not continue product polish here; keep changes minimal and merge-friendly |
| `Tests/` legacy KStars tests | Upstream-tracked | Keep sources present; skip or exclude from default Star Studio gates |
| `kstars/starstudio/` | Star Studio-owned | Main Qt/C++ product surface and service boundary host |
| future `starstudio-zig/` | Star Studio-owned experiment | Opt-in shell only; no default release replacement until proven |
| `docs/specs/star-studio-*` | Star Studio-owned | Product direction, gates, and progress logs |
| `build.zig` | Boundary infrastructure | Drive Star Studio gates while preserving upstream build compatibility |

## Testing Policy

Legacy KStars tests should remain trackable. The default Star Studio gate should
not depend on the whole legacy KStars test suite.

Durable checks that survive individual USB tickets live in
[`Star Studio Stable Verification Checklist`](star-studio-stable-verification-checklist.md).
Update that checklist whenever a USB task creates a new invariant that future
work must keep proving.

Preferred order:

1. Use CTest labels, wrapper scripts, or Zig build steps to keep legacy KStars
   tests out of the default Star Studio gate.
2. Keep an opt-in command for upstream-tracking checks, such as a dedicated
   KStars test step or documented CTest invocation.
3. Avoid adding `QSKIP` directly inside upstream test sources unless the test is
   impossible to build or run in this repository.
4. If a direct skip is required, keep the source file and use a short reason
   that names the upstream-tracking policy.

## Migration Tickets

| ID | Goal | Dependencies | Acceptance | Gate |
| --- | --- | --- | --- | --- |
| USB-01 | Classify local divergence | none | Changed KStars, Ekos, test, Star Studio, build, and doc files are listed by ownership area | `git diff --name-only upstream/master...HEAD` plus working tree diff |
| USB-02 | Revert legacy UI drift | USB-01 | Star Studio-specific product polish is removed from upstream-tracked KStars/Ekos UI files without touching owned Star Studio code | focused diff review |
| USB-03 | Move legacy tests out of default gate | USB-01 | Legacy KStars tests remain in the tree but default Star Studio validation runs only product gates | `zig build test-ui` |
| USB-04 | Validate upstream-tracking legacy test entry point | USB-03 | The existing opt-in legacy test command is run, any configure/build/test blockers are recorded, and the next legacy-test action is explicit | `zig build -Dcmake-args="-DFGSTARS_ENABLE_LEGACY_KSTARS_TESTS=ON" test-legacy` |
| USB-05 | Define Star Studio device service boundary without legacy INDI GUI ownership | USB-02, USB-04 | Star Studio has a narrow model for INDI device status and property groups without reusing legacy INDI GUI as the product UI | device model/unit test, boundary include scan, `zig build test`, `zig build screenshots` |
| USB-06 | Define Star Studio capture service boundary on the device model without Ekos/FITS UI ownership | USB-05 | Star Studio can request preview capture from a capture-ready camera, preserve device failure isolation, and display last-frame metadata through a product-owned API without depending on Ekos/FITS widgets | capture model/unit test, boundary include scan, `zig build test`, `zig build screenshots` |
| USB-07A | Define the process-boundary state contract for the Zig experiment | USB-05, USB-06 | Device and capture preview state can be represented as a mock, JSON fixture, local socket payload, or equivalent process-boundary value contract without exposing Qt/KStars object ownership | contract fixture review plus boundary scan |
| USB-07B | Add an opt-in `starstudio-zig` build skeleton | USB-07A | The repository can build a separate experimental binary or target without changing `zig-out/bin/starstudio`, default release gates, or C++ product evidence | opt-in Zig build gate plus `zig build` |
| USB-07C | Render the first GNOME HIG-aligned Zig capture shell from the boundary contract | USB-07B | `starstudio-zig` renders a minimal capture-first shell from the USB-07A state contract, follows the Star Studio GNOME HIG philosophy from the first visible frame, and remains separate from the C++ product shell | opt-in Zig run/smoke gate plus HIG review |
| USB-07C.1 | Refine the Zig shell around frame review during capture | USB-07C | `starstudio-zig` keeps recent frames reviewable while capture is running, lets left/right arrow keys move through frame history, distinguishes selected and latest frames, and shows drift context without stealing focus from the review surface | opt-in Zig run/smoke gate plus HIG review |
| USB-07D | Add separate Zig screenshot evidence | USB-07C.1 | Zig screenshots are produced under a Zig-owned artifact root and do not replace `.artifacts/starstudio-screenshots/latest` | `zig build starstudio-zig-screenshots` plus `zig build screenshots` |
| USB-07E | Prove the Zig experiment keeps the ownership boundary | USB-07D | The Zig shell avoids direct `QString`, `QWidget`, KStars object, Ekos widget, FITS widget, and legacy INDI GUI ownership and consumes only the process-boundary state contract | `zig build starstudio-zig-boundary` plus default Star Studio gates |
| USB-08A | Define the C++/Zig evidence comparison rubric | USB-07E | The plan names the screenshots, states, HIG checks, and interaction evidence that can be compared without declaring a replacement | rubric review |
| USB-08B | Automate side-by-side product evidence collection | USB-08A | C++ and Zig shells can produce comparable evidence from separate artifact roots in one documented workflow | `zig build screenshots` plus opt-in Zig screenshots |
| USB-08C | Decide whether the Zig shell is a replacement candidate | USB-08B | Replacement discussion is based on repeated screenshot-backed evidence, lower product complexity, and unchanged upstream-tracking/release gates | decision record update |

## `libqt6zig` Policy

`libqt6zig` is allowed as an experiment, not as the default migration target.

The first Zig shell must:

- build as a separate binary such as `starstudio-zig`
- keep `zig-out/bin/starstudio` and release gates unchanged
- use a mock, JSON, local socket, or other process boundary before a C ABI
- avoid reaching directly into `QString`, `QWidget`, or KStars object ownership
  from Zig
- have its own screenshot artifacts and non-headless gate

It can become a replacement candidate only after it proves lower product
complexity with real screenshots and tests.

## Zig Experiment Track

The Zig shell track is an experiment that runs beside the C++ Star Studio
product. It must stay out of the default product and release paths until the
USB-08 comparison work proves that it is simpler and at least as reviewable as
the C++ shell.

USB-07A starts with state, not widgets. The first durable output should be a
small process-boundary contract that can carry the USB-05 device model and
USB-06 capture preview model into another process or mock renderer. This keeps
the experiment from inheriting KStars, Ekos, Qt object, or FITS ownership before
the rendering approach is proven.

USB-07B adds only the build skeleton. It may introduce source layout,
dependency wiring, and a target name such as `starstudio-zig`, but it must not
change default `zig build`, `zig build test`, `zig build screenshots`, release
packaging, or `zig-out/bin/starstudio`.

USB-07C renders the first visible shell from the USB-07A contract. It is also
the first Zig UI review point, so the shell must follow the Star Studio GNOME
HIG philosophy from the first visible frame. The shell should be intentionally
small: capture preview status, device readiness, and last-frame metadata are
enough to prove the boundary. Product parity belongs to USB-08, not the first
renderer.

USB-07C.1 tightens that first shell around the real capture journey. During an
exposure, the new image is not useful until it arrives, so the workspace should
keep the previous and recent frames available for review. The selected frame,
latest frame, capture progress, and drift context should be separate pieces of
state so a running capture or newly arrived frame does not erase what the user
is inspecting.

USB-07D gives the experiment its own visual evidence. Zig screenshots should
land in a separate artifact root so C++ regressions and Zig regressions can be
reviewed independently. The first Zig screenshot set must also lock the status
display guardrails from USB-07C.1:

- latest frame selected with Follow Latest on
- previous frame selected with Follow Latest off and new-frame feedback visible
- frame marked Bad as a non-destructive review mark
- normal capture wait visible while frame review remains usable

USB-07E closes the experiment's first safety loop. It should add or update a
boundary scan that proves the Zig shell consumes the process-boundary contract
rather than reaching through libqt6zig into KStars, Ekos, FITS, or legacy INDI
GUI ownership.

USB-08 compares evidence, not language preference. It should first define the
rubric, then automate side-by-side evidence collection, and only then decide
whether the Zig shell is a replacement candidate.

## Progress Log

| ID | Commit | Notes |
| --- | --- | --- |
| USB-00 | this commit | Retire the global CMake-to-Zig rewrite plan and define the upstream boundary strategy |
| USB-01 | this commit | Classify divergence into upstream-tracked KStars/Ekos, legacy tests, Star Studio-owned product code, build-boundary work, and docs/other |
| USB-02 | this commit | Restore `kstars/ekos/` from `upstream/master` so legacy Ekos UI code remains upstream-trackable |
| USB-03 | this commit | Keep legacy KStars/Ekos tests as a skipped default CTest placeholder and make `zig build test` run the Star Studio product gate |
| USB-04 | this commit | Make `test-legacy` build the opt-in legacy suite before CTest, require the repository-owned Qt prefix needed by the vendored INDI runtime, add the OpenCV video module required by FITS stack headers, and record the remaining upstream/C++26 legacy build blockers |
| USB-05 | this commit | Add the Star Studio-owned per-device activation/session model, keep later device attach/failure isolated from already usable devices, scan the product source for legacy INDI/Ekos UI ownership leaks, and render the device rows from the boundary model |
| USB-06 | this commit | Add the Star Studio-owned preview capture request/result model on top of the device boundary, preserve last-frame state across session and dependency failures, scan capture UI ownership, and render preview status from the capture model |
| USB-07-GROOM | this commit | Split the remaining Zig experiment work into process-boundary state, opt-in build, renderer, screenshot, boundary-scan, evidence-comparison, and replacement-candidate tickets |
| USB-07A | this commit | Add the Star Studio process-boundary state snapshot and compact JSON payload for device and capture preview state, plus a focused CTest, boundary scan, and `zig build process-boundary-contract` gate |
| USB-07B | this commit | Add the opt-in `starstudio-zig` Zig build skeleton, keep it outside the default product/release path, and verify it names the USB-07A process-boundary schema without replacing `zig-out/bin/starstudio` |
| USB-07C | this commit | Render the first opt-in GTK4 Zig capture shell from the USB-07A schema, enforce GNOME HIG self-check markers, and add a non-default launch smoke while keeping the C++ product path unchanged |
| USB-07C.1-GROOM | this commit | Add the capture-time frame review journey to the Zig experiment plan, stable verification checklist, GNOME HIG philosophy, and implementation blueprint before changing the shell |
| USB-07C.1 | this commit | Add mock recent-frame review to the opt-in GTK4 Zig shell, keep selected/latest/capture-wait/drift/triage state separate, support left/right frame navigation, and defer storage identity policy |
| USB-07D | this commit | Add Zig-owned screenshot evidence under `.artifacts/starstudio-zig-screenshots/latest`, lock the four review states, and keep C++ screenshots under `.artifacts/starstudio-screenshots/latest` |
| USB-07E | this commit | Add `zig build starstudio-zig-boundary` and require the Zig shell to stay behind the process-boundary state contract without Qt/KStars/Ekos/FITS/legacy-INDI ownership |
| USB-08A | this commit | Define the evidence comparison rubric for C++ and Zig shells before automating side-by-side capture or making a replacement-candidate decision |
| USB-08B | this commit | Add one opt-in side-by-side evidence workflow that captures C++ and Zig screenshots into separate roots and writes a single USB-08A rubric review pointer |
| USB-08C | this commit | Reviewed repeated side-by-side evidence, default gates, Zig ownership scans, and complexity signals; kept the Zig shell as an opt-in experiment rather than a replacement candidate |

## USB-01 Classification

| Area | Current divergence |
| --- | --- |
| Upstream-tracked KStars/Ekos | `kstars/ekos/**` had Star Studio UX and workspace drift and is restored by USB-02 |
| Legacy Tests | `Tests/kstars_ui/**`, `Tests/ekos/**`, and related subsystem tests remain in source but leave the default Star Studio gate |
| Star Studio-owned | `kstars/starstudio/**`, `Tests/starstudio/**`, and `docs/specs/star-studio-*` remain the product work area |
| Build-boundary | `build.zig`, `build.zig.zon`, `.forgejo/**`, `scripts/**`, `tools/**`, and vendored dependency/runtime work support the product boundary |
| Docs/other | Repository policy, CI notes, licensing, and deprecated docs are not part of legacy UI drift |

## USB-03 Default Test Contract

Default validation is product-first:

```bash
zig build test
```

This runs the Star Studio acceptance gate. Legacy KStars/Ekos tests remain
present in the tree, but CMake registers `LegacyKStarsTestsSkipped` by default
instead of building the full legacy suite.

To intentionally run legacy tests while tracking upstream, configure with:

```bash
zig build -Dcmake-args="-DFGSTARS_ENABLE_LEGACY_KSTARS_TESTS=ON" test-legacy
```

## USB-04 Legacy Test Validation

USB-04 validated the opt-in legacy test path with:

```bash
zig build -Dbuild-dir=.zig-cache/usb04-legacy-tests -Dcmake-args="-DFGSTARS_ENABLE_LEGACY_KSTARS_TESTS=ON" test-legacy
```

Findings:

- `test-legacy` must build the configured legacy tree before invoking CTest;
  otherwise CTest registers legacy tests but reports them as `Not Run` because
  the executables do not exist.
- The legacy all-build path also needs the repository-owned Qt prefix before
  building the vendored INDI simulator runtime. Without that dependency, INDI
  links against missing Qt bundled image libraries.
- The vendored OpenCV surface needs the `video` module because
  `kstars/fitsviewer/fitsstack.h` includes `opencv2/video/tracking.hpp`.
- After those entry-point and dependency fixes, the next blocker is upstream
  legacy C++26 warning-as-error fallout in Ekos/KStars code: duplicate
  `CAPTURE_TIMEOUT_THRESHOLD` macro definitions between guide and capture
  headers, and a non-const `SSolver::Parameters::operator==` that becomes
  ambiguous under C++20-and-newer comparison rewriting.

USB-04 stops at recording those upstream-tracked source blockers. Do not patch
legacy Ekos/KStars UI or test sources here unless a later task explicitly scopes
that upstream-tracking repair.

## USB-05 Device Boundary Validation Plan

USB-05 is a service/model boundary task. It does not create a new GUI binary or
replace the current C++ Star Studio shell.

Required evidence:

1. Add focused model coverage for Star Studio-owned device state.
   The test should cover simulator-style camera, mount, and focuser inputs,
   then assert stable product fields such as display name, activation state,
   connection state, source or driver label, optional session/server identity,
   and grouped property summaries.
2. Model device activation per device instead of assuming a single all-or-none
   INDI profile start. At minimum, the model must distinguish available,
   starting, running, connected, failed, and stopped devices.
3. Add a non-disruptive attach test. Starting or attaching a focuser after a
   camera is already running must not force the camera device, its server
   session, or its capture-ready state back through stopped/reconfigured.
   Failures from the later device must stay scoped to that device.
4. Add failure-isolation coverage. A failed mount, focuser, filter wheel, or
   auxiliary device must not downgrade an already connected camera unless the
   camera directly depends on that device for the requested operation. Shared
   process or server failure may mark sibling devices as uncertain, but it must
   be represented as a session-level problem and must not erase each device's
   last known state.
5. Add or extend a boundary check that fails when `kstars/starstudio/**`
   includes legacy INDI GUI widgets, Ekos module widgets, or other upstream UI
   classes directly. Backend adapter includes are allowed only when they expose
   a narrow value/service boundary.
6. Run the default product gate:

   ```bash
   zig build test
   ```

7. Capture visual evidence:

   ```bash
   zig build screenshots
   ```

   Inspect `.artifacts/starstudio-screenshots/latest` and verify the product
   shell and device-detail screenshots show device state without exposing legacy
   INDI control panels.

Non-goals:

- Do not add `starstudio-zig` or any new default GUI program.
- Do not reuse legacy INDI control widgets as the Star Studio product surface.
- Do not require a full INDI profile restart when the user adds, removes,
  starts, stops, or repairs one device after another device is already usable.
- Do not repair unrelated legacy Ekos/KStars C++26 warnings in the USB-05
  change unless the repair is required by the new Star Studio-owned boundary.

USB-05 is complete when the product can render useful device status from the
new boundary, later device attachment does not disturb already-running devices,
the boundary scan protects that ownership line, and the default Star Studio
gate remains green.

## USB-05 Device Boundary Result

USB-05 adds the first Star Studio-owned device boundary without changing the
legacy INDI GUI into the product surface.

Implemented evidence:

- `DeviceStatus` now carries per-device activation state, connection state,
  session uncertainty, driver/session labels, capture readiness, and grouped
  property summaries.
- `attachOrReplaceDevice()` adds or replaces one device role at a time, so
  adding a focuser after a camera is usable does not restart or reset the
  camera entry.
- `failDevice()` marks only the failed device as failed/problem and clears only
  that device's capture readiness.
- `markSessionProblem()` represents shared process loss as session uncertainty,
  preserving each matching device's activation, connection, capture-ready, and
  last-known state fields.
- `StarStudioDevices` covers a connected camera plus later focuser attach and
  focuser failure isolation.
- `StarStudioDeviceBoundaryIncludes` scans `kstars/starstudio/**` for direct
  legacy INDI GUI, Ekos widget, KStars UI, and FITS UI ownership leaks.
- The workspace device list now renders from `defaultDeviceStatuses()` instead
  of hardcoded UI rows.
- `zig build screenshots` now captures product-owned shell, main-shell,
  device-detail, and simulator PNGs from `Tests/starstudio` instead of
  depending on disabled legacy KStars UI binaries.

## USB-06 Capture Boundary Validation Plan

USB-06 is the matching capture service boundary on top of the USB-05 device
model. It should let Star Studio ask for preview capture and display
last-frame metadata without depending on Ekos capture widgets or FITS viewer
widgets as UI components.

Required evidence:

1. Add focused model coverage for capture request and result state. The test
   should cover a preview request, pending/running/completed/error states,
   exposure metadata, image identity, and last-frame summary fields.
2. Bind preview eligibility to the USB-05 device model. A request may proceed
   only when the selected camera is capture-ready and not session-uncertain.
   A session-level problem should block or defer capture without erasing the
   camera's last known device state.
3. Preserve failure isolation across capture dependencies. A focuser, mount,
   filter wheel, or auxiliary failure may make a specific preview request
   blocked, degraded, or waiting for user action, but it must not downgrade the
   camera device unless the camera itself failed.
4. Represent dependency failures as capture-state problems. The capture model
   should name the blocking dependency, keep the last usable frame metadata,
   and expose a next step without reopening Ekos or a FITS viewer.
5. Add or extend a boundary check that fails when Star Studio capture code
   includes Ekos capture widgets, FITS viewer widgets, or upstream UI classes
   directly. Data adapters may depend on stable value types, but the product
   shell must consume Star Studio-owned capture state.
6. Run the default product gate:

   ```bash
   zig build test
   ```

7. Capture visual evidence:

   ```bash
   zig build screenshots
   ```

   Inspect `.artifacts/starstudio-screenshots/latest` and verify the product
   shell, main-shell, and simulator screenshots show preview capture state,
   last-frame metadata, and blocked/degraded capture state without reopening
   Ekos or FITS UI ownership.

Non-goals:

- Do not make legacy Ekos capture UI the Star Studio workflow.
- Do not make FITS viewer widgets part of the product shell.
- Do not let a failed non-camera device erase the camera's last known capture
  readiness or last-frame summary.
- Do not start the `libqt6zig` shell experiment before USB-05 and USB-06 have
  both produced service-boundary evidence.

USB-06 is complete when Star Studio can drive a preview-capture-shaped workflow
through owned state, capture readiness follows the USB-05 device boundary,
the boundary scan protects the capture ownership line, and the screenshot
evidence shows a capture-first product path.

## USB-06 Capture Boundary Result

USB-06 adds the first Star Studio-owned preview capture boundary on top of the
USB-05 device model.

Implemented evidence:

- `CapturePreviewStatus` now represents waiting, ready, pending, running,
  completed, blocked, and failed preview states.
- Preview eligibility is derived from a capture-ready camera device with a
  stable session, not from Ekos capture widgets.
- Session uncertainty blocks preview requests while preserving the camera's
  last known state and last-frame metadata.
- Dependency failures name the blocking device and preserve the last usable
  frame instead of downgrading the camera.
- `StarStudioCaptureBoundary` covers preview request, queued/running/completed
  state, blocked session state, dependency-blocked state, and failed capture
  state.
- `StarStudioCaptureBoundaryIncludes` scans the Star Studio capture and
  workspace sources for direct legacy Ekos/FITS UI ownership leaks.

## USB-07A Process Boundary State Contract

Validation plan:

1. Keep the contract on Star Studio-owned value state:

   - `DeviceStatus`
   - `CapturePreviewStatus`

2. Convert those models into process-boundary snapshots instead of exposing
   widgets, KStars objects, Ekos objects, FITS objects, legacy INDI GUI objects,
   or owning pointers.
3. Serialize the snapshot as a compact JSON payload with an explicit schema:

   ```text
   starstudio.process-boundary-state.v1
   ```

4. Prove that session uncertainty, camera readiness, blocking dependency text,
   and last-frame metadata survive the process-boundary conversion.
5. Run the focused contract gate:

   ```bash
   zig build process-boundary-contract
   ```

6. Run the boundary scan directly when the contract or future Zig experiment
   sources change:

   ```bash
   bash tools/eval_starstudio_process_boundary_contract.sh .
   ```

Non-goals:

- Do not add `starstudio-zig` or a new GUI binary.
- Do not expose `DeviceStatus::groups` as the process-boundary contract.
- Do not introduce a C ABI, Qt object ownership, or direct KStars/Ekos/FITS/INDI
  GUI ownership.
- Do not replace the C++ Star Studio product gate or screenshot artifacts.

Implemented evidence:

- `ProcessBoundaryState` flattens USB-05 device state and USB-06 capture preview
  state into a process-boundary snapshot.
- `processBoundaryStateJson()` emits the `starstudio.process-boundary-state.v1`
  JSON payload for a later mock, local socket, or Zig renderer.
- `StarStudioProcessBoundaryContract` verifies uncertain camera sessions,
  preserved last-frame metadata, blocking dependency reasons, and omission of
  UI property groups from the payload.
- `StarStudioProcessBoundaryContractIncludes` scans the process-boundary source
  and future `starstudio-zig/` sources for ownership leaks.

## USB-07B Opt-In Zig Shell Skeleton

Validation plan:

1. Add a `starstudio-zig/` source root for the experimental shell.
2. Build it only through an explicit opt-in Zig step:

   ```bash
   zig build starstudio-zig
   ```

3. Keep the skeleton small enough that it proves build wiring only. It should
   name the USB-07A process-boundary schema but should not render UI yet.
4. Verify the skeleton binary does not replace `zig-out/bin/starstudio`:

   ```bash
   bash tools/eval_starstudio_zig_shell_skeleton.sh zig-out/bin/starstudio-zig zig-out/bin/starstudio
   ```

5. Re-run the default product build to prove the C++ Star Studio binary remains
   the default:

   ```bash
   zig build
   ```

Non-goals:

- Do not introduce libqt6zig rendering yet.
- Do not add screenshots for the Zig shell yet.
- Do not make `starstudio-zig` part of `zig build`, `zig build test`,
  `zig build screenshots`, release packaging, or completion evidence.
- Do not consume C++/Qt/KStars objects directly from Zig.

Implemented evidence:

- `starstudio-zig/main.zig` builds as a standalone opt-in Zig executable.
- `zig build starstudio-zig` installs `zig-out/bin/starstudio-zig` and runs the
  skeleton smoke verifier.
- The skeleton prints the `starstudio.process-boundary-state.v1` contract name
  while leaving rendering explicitly not started.
- `tools/eval_starstudio_zig_shell_skeleton.sh` verifies the skeleton output and
  confirms it did not replace `zig-out/bin/starstudio`.

## USB-07C First Zig Capture Shell

Validation plan:

1. Render a minimal visible `starstudio-zig` shell from the USB-07A
   process-boundary schema.
2. Treat
   [`Star Studio GNOME HIG Philosophy`](star-studio-gnome-hig-philosophy.md)
   as binding for this first renderer, not as a later polish pass.
3. Keep the first shell capture-first:

   - the preview/image area is the primary surface
   - camera readiness is visible without raw INDI/Ekos wording
   - preview status and last-frame metadata are visible
   - device or capture failure text names the blocking device and next action

4. Keep the UI calm and native-adjacent:

   - use native window chrome instead of custom duplicated title controls
   - avoid decorative chrome, nested cards, and marketing-style hero layout
   - use task language before subsystem language
   - preserve keyboard-readable labels and accessible grouping

5. Prove the shell is still experimental and opt-in:

   ```bash
   zig build starstudio-zig
   ```

6. Re-run the existing product gates so the C++ Star Studio shell remains the
   default product path:

   ```bash
   zig build
   zig build test
   ```

Non-goals:

- Do not pursue full C++/Zig parity.
- Do not add the final Zig screenshot artifact contract; that belongs to
  USB-07D.
- Do not replace `zig-out/bin/starstudio`, release gates, or C++ screenshot
  artifacts.
- Do not expose INDI, Ekos, FITS, or KStars object ownership in Zig.

Implemented evidence:

- `starstudio-zig` now opens an opt-in GTK4 window with native window chrome.
- The first Zig shell keeps the preview/image area primary and shows camera
  readiness, preview status, last-frame metadata, and the next capture action.
- `--self-check` reports the USB-07A schema, GTK4 render surface, and GNOME
  HIG alignment markers without opening a window.
- `tools/eval_starstudio_zig_shell_skeleton.sh` verifies the non-interactive
  HIG/self-check output and still confirms `starstudio-zig` did not replace
  `zig-out/bin/starstudio`.
- `tools/eval_starstudio_zig_shell_launch.sh` opens the shell briefly in the
  active graphical session and treats timeout as a successful no-crash launch.

## USB-07C.1 Capture-Time Frame Review Shell

Validation plan:

1. Reframe the central Zig workspace as a recent-frame review surface, not only
   as active capture status.
2. Maintain a small mock frame history from the USB-07A process-boundary state
   shape so the UI can render more than one recent frame before real capture
   transport exists.
3. Let left/right arrow keys move the selected frame backward and forward
   through recent captures.
4. Keep selected frame and latest frame distinct. A capture in progress or a
   newly arrived frame must not force-jump away from a frame the user is
   inspecting.
5. Show drift context for the selected frame in task language. The first pass
   may use mock drift metadata; solver or guiding-derived drift calculation is
   later integration work.
6. Keep capture progress and camera readiness visible outside the frame review
   surface so the user can inspect history without losing operational status.
7. Show wait reasons such as dither, guiding settle, recenter, cooldown, or
   device delay in the capture context without covering or resetting the
   selected frame.
8. Add a lightweight bad-frame triage path in the review surface. The first
   pass should support a Lightroom-like rhythm for marking obvious Good/Bad
   candidates before a dedicated blink workflow is needed.
9. Prioritize inclusive GNOME HIG look-and-feel: clear labels, visible focus,
   keyboard-readable actions, non-color-only state, and compact task language.
10. Keep frame identity policy out of this pass. Do not choose filename,
    directory, sidecar, or catalog semantics until a later task picks one
    storage identity model.
11. Prove the refined shell remains experimental and opt-in:

   ```bash
   zig build starstudio-zig
   zig build starstudio-zig-launch-smoke
   ```

12. Re-run default product gates affected by the plan change or touched code:

   ```bash
   zig build
   zig build test
   ```

Non-goals:

- Do not add the final Zig screenshot artifact contract; that belongs to
  USB-07D.
- Do not implement real plate-solve, guide, or star-detection drift
  computation.
- Do not decide whether Good/Bad review marks are stored in filenames,
  directories, sidecars, a catalog, or another identity scheme.
- Do not replace the C++ Star Studio product shell or its screenshot artifacts.
- Do not expose INDI, Ekos, FITS, or KStars object ownership in Zig.

Implemented evidence:

- `starstudio-zig` now opens on a frame review workspace with four mock recent
  frames.
- The latest frame is the initial selection, but selected frame and latest
  frame are represented separately.
- Left/right arrow keys move through the recent-frame history while the review
  workspace has focus.
- Previous/next symbolic buttons, Good/Bad buttons, and a visible
  Follow Latest switch make the same actions discoverable without reading a
  keyboard-shortcut sentence.
- Follow Latest is on by default, turns off when a previous frame is selected,
  and turns on again when the latest frame or the Follow Latest switch is
  selected. While it is off, new-frame feedback is visible without stealing the
  selected frame.
- Capture wait reason, drift context, and Good/Bad triage actions are
  visible without covering the selected frame.
- `--self-check` reports keyboard navigation, dither-settle wait state,
  visible navigation controls, proportional status feedback layers, visible
  drift context, non-destructive Good/Bad triage actions, action feedback
  labels, and deferred storage identity policy.

## USB-07D Separate Zig Screenshot Evidence

Validation plan:

1. Keep Zig evidence under a separate artifact root so C++ product screenshots
   stay untouched: `.artifacts/starstudio-zig-screenshots/latest`.
2. Add a dedicated opt-in Zig screenshot build step:

   ```bash
   zig build starstudio-zig-screenshots
   ```

3. Keep `zig build screenshots` unchanged so C++ product evidence remains the
   default screenshot gate.
4. Lock scenario names in `starstudio-zig` so screenshot capture is scriptable
   and stable across refactors.
5. Capture and preserve four Zig evidence states:
   - latest-selected with Follow Latest on
   - previous-selected with Follow Latest off and new-frame feedback visible
   - marked-Bad review state
   - normal capture-wait state
6. Keep the Zig shell opt-in and separate from `zig-out/bin/starstudio`.

Implemented evidence:

- `starstudio-zig` now accepts `--scenario` (`latest-follow-on`,
  `previous-hold-new`, `marked-bad`, `capture-wait`) so screenshot capture can
  force each required evidence state.
- `tools/capture_starstudio_zig_screenshots.sh` captures the four required
  screenshots into `.artifacts/starstudio-zig-screenshots/<timestamp>` and
  updates `.artifacts/starstudio-zig-screenshots/latest`.
- `zig build starstudio-zig-screenshots` now exists as an opt-in gate and runs
  the Zig-only capture script after building `starstudio-zig`.
- `tools/eval_starstudio_zig_shell_skeleton.sh` now verifies that
  `--self-check` exposes the stable screenshot scenario list.
- `zig build screenshots` remains unchanged and still writes C++ product
  evidence to `.artifacts/starstudio-screenshots/latest`.

## USB-07E Zig Ownership Boundary

Validation plan:

1. Add a Zig-specific ownership scan that runs against `starstudio-zig/`.
2. Fail the scan if the Zig experiment references Qt/KStars/Ekos/FITS/legacy
   INDI ownership symbols such as `QString`, `QWidget`, `KStars`, `Ekos`,
   `FITSView`, `FITSData`, `INDI::`, or `ISD::`.
3. Fail the scan if the Zig experiment imports C/C++ ownership surfaces via
   `@cImport`, `#include`, `kstars/`, `ekos/`, `fitsviewer/`, or `indi/`.
4. Require the USB-07A schema string and a `BoundaryState` value in the Zig
   shell so the renderer stays tied to the process-boundary contract.
5. Wire the scan into both a dedicated opt-in command and the existing
   `starstudio-zig` gate:

   ```bash
   zig build starstudio-zig-boundary
   zig build starstudio-zig
   ```

6. Re-run default product gates to prove the C++ Star Studio path remains
   unchanged:

   ```bash
   zig build
   zig build test
   ```

Implemented evidence:

- `tools/eval_starstudio_zig_boundary.sh` now scans `starstudio-zig/` for
  forbidden Qt/KStars/Ekos/FITS/legacy-INDI ownership symbols and import paths.
- `zig build starstudio-zig-boundary` exposes the scan as a dedicated opt-in
  gate.
- `zig build starstudio-zig` now also depends on the boundary scan, so visible
  Zig shell work cannot skip the ownership check.
- The scan requires `starstudio.process-boundary-state.v1` and `BoundaryState`
  in the Zig source.

## USB-08A Evidence Comparison Rubric

Validation plan:

1. Compare product evidence, not implementation preference.
2. Require both shells to keep separate artifact roots:
   `.artifacts/starstudio-screenshots/latest` for the C++ product shell and
   `.artifacts/starstudio-zig-screenshots/latest` for the Zig experiment.
3. Define comparable visual states before automating side-by-side capture.
4. Define GNOME HIG and inclusive-design checks that can be reviewed from
   screenshots and focused smoke output.
5. Define interaction evidence for frame review, status feedback, and
   keyboard-readable navigation.
6. Define ownership, default-gate, and complexity signals that must be reviewed
   before USB-08C can decide whether the Zig shell is a replacement candidate.

Required evidence set:

| Evidence | C++ product shell | Zig experiment |
| --- | --- | --- |
| Artifact root | `.artifacts/starstudio-screenshots/latest` | `.artifacts/starstudio-zig-screenshots/latest` |
| Build gate | `zig build screenshots` | `zig build starstudio-zig-screenshots` |
| Product binary identity | `zig-out/bin/starstudio` remains the release candidate | `zig-out/bin/starstudio-zig` remains opt-in |
| Boundary gate | `zig build test` device/capture boundary tests | `zig build starstudio-zig-boundary` |
| Default path check | `zig build` and `zig build test` pass without requiring Zig screenshots | `zig build starstudio-zig` passes without replacing the product binary |

Comparable screenshot states:

| State | Required visual evidence | Replacement relevance |
| --- | --- | --- |
| Product shell baseline | Image workspace is primary, session/device context is readable, and advanced controls do not dominate first view | Prevents a shell that looks simpler only because it removed necessary product context |
| Latest selected / Follow Latest on | Latest frame is selected, incoming-frame intent is visible, and automatic-follow state is represented as state rather than a one-shot command | Tests whether live capture review has a clear default mode |
| Previous selected / Follow Latest off | Previous frame remains selected while new-frame feedback is visible and does not steal focus | Tests the user journey that motivated USB-07C.1 |
| Marked Bad | Bad is shown as a non-destructive review mark, not deletion or storage policy | Preserves the Lightroom-like triage rhythm without committing to file identity |
| Capture wait | Wait reason is visible in capture/session context while frame review remains usable | Tests calm status handling during dither/guiding/recenter/device waits |

GNOME HIG and inclusive-design checks:

| Check | Pass condition |
| --- | --- |
| Image-first layout | The image/review workspace gets the dominant stable area and is not framed as a decorative preview card |
| Discoverable controls | Previous/next navigation, Follow Latest, Good/Bad, and capture actions are visible without requiring hidden keyboard knowledge |
| Keyboard-readable flow | Left/right frame review remains named in self-check or smoke evidence and visible focus does not depend on color alone |
| Proportional status | Persistent session state, transient new-frame or mark feedback, and blocking failure alerts are visually distinct |
| Task language | Primary visible labels avoid legacy module jargon such as INDI, Ekos, FITS, PHD2, or driver internals |
| Inclusive state cues | Selected/latest/bad/wait states are expressed with labels or structure, not only hue |
| Density discipline | Session/device status is scannable without becoming a settings wall or nested-card layout |

Interaction evidence:

| Interaction | Required proof before USB-08C |
| --- | --- |
| Frame navigation | Recent frames can be moved backward and forward with visible previous/next controls and left/right keyboard evidence |
| Follow Latest | Selecting an older frame disables follow-latest; selecting the latest frame or the switch enables it again |
| New frame feedback | A newly arrived frame is noticeable while the user remains on a previous selected frame |
| Triage | Good/Bad marks update visible review feedback and stay non-destructive |
| Capture wait | The reason for waiting is visible without resetting selected-frame state |

Ownership and complexity signals:

| Signal | C++ product shell | Zig experiment |
| --- | --- | --- |
| Upstream boundary | Does not reintroduce Ekos/KStars UI drift outside owned Star Studio code | Does not import or own KStars/Ekos/FITS/legacy-INDI objects |
| Release impact | Default `zig build`, `zig build test`, and release product remain stable | Opt-in target only until USB-08C decision |
| Artifact clarity | C++ evidence is still produced by `zig build screenshots` | Zig evidence is produced separately and cannot overwrite C++ `latest` |
| Cognitive load | Review touched files, LOC, and number of concepts required to implement the same user journey | Review whether Zig reduces UI complexity without hiding required operational state |
| Failure isolation | Device/capture failures remain isolated in product-owned models | Process-boundary state can represent device/capture failures without coupling shells to live object ownership |

Replacement-candidate blockers:

- The Zig shell cannot become a replacement candidate if it needs direct
  KStars, Ekos, FITS, legacy INDI GUI, `QString`, or `QWidget` ownership.
- The Zig shell cannot become a replacement candidate if its screenshots are
  not comparable to the C++ product states above.
- The Zig shell cannot become a replacement candidate if it looks simpler by
  omitting required capture/session/device status.
- The Zig shell cannot become a replacement candidate if it changes
  `zig-out/bin/starstudio`, default release gates, or C++ screenshot evidence
  before an explicit USB-08C decision.
- The C++ product shell remains the release path unless USB-08B produces
  repeatable side-by-side evidence and USB-08C records a replacement decision.

Implemented evidence:

- This rubric defines the screenshot states, HIG checks, interaction evidence,
  ownership signals, complexity signals, and replacement blockers required
  before USB-08B and USB-08C.
- USB-08A does not change binaries, screenshot scripts, release gates, or C++
  product behavior.

## USB-08B Side-by-Side Evidence Collection

Validation plan:

1. Keep the existing C++ screenshot root:
   `.artifacts/starstudio-screenshots/latest`.
2. Keep the existing Zig screenshot root:
   `.artifacts/starstudio-zig-screenshots/latest`.
3. Add one opt-in workflow that runs both screenshot capture paths and creates
   a review pointer under a third root:
   `.artifacts/starstudio-side-by-side/latest`.
4. The review pointer must name both latest directories and the concrete files
   that cover the USB-08A rubric.
5. The workflow must not replace `zig-out/bin/starstudio`, default release
   gates, default tests, or either shell's existing screenshot artifact root.

Implemented evidence:

- `tools/capture_starstudio_side_by_side_evidence.sh` runs the existing C++
  screenshot capture and Zig screenshot capture scripts.
- `zig build starstudio-side-by-side-evidence` builds the opt-in Zig shell,
  captures both evidence sets, and writes
  `.artifacts/starstudio-side-by-side/latest/review.md`.
- The generated review pointer records:
  - C++ latest screenshot directory
  - Zig latest screenshot directory
  - required C++ evidence files
  - required Zig evidence files
  - USB-08A rubric rows covered by the bundle
- C++ product screenshots and Zig experiment screenshots remain in separate
  artifact roots.

## USB-08C Replacement Candidate Decision

Decision: `starstudio-zig` is not a Star Studio replacement candidate yet.

Validation plan:

1. Review repeated side-by-side evidence from the USB-08B workflow.
2. Verify default product gates still pass and remain tied to
   `zig-out/bin/starstudio`.
3. Verify the Zig experiment still passes its ownership boundary scan.
4. Compare complexity signals without treating missing product state as
   simplicity.
5. Record whether the C++ shell remains the release path.

Implemented evidence:

- `zig build starstudio-side-by-side-evidence` was run twice on
  2026-05-21. The generated review pointers were:
  - `.artifacts/starstudio-side-by-side/20260521-232734/review.md`
  - `.artifacts/starstudio-side-by-side/20260521-233224/review.md`
- Both bundles produced the required C++ product screenshots:
  - `starstudio-product-shell.png`
  - `starstudio-main-shell.png`
  - `starstudio-device-detail.png`
  - `starstudio-simulator.png`
- Both bundles produced the required Zig frame-review screenshots:
  - `01-latest-selected-follow-on.png`
  - `02-previous-selected-follow-off-new-frame-feedback.png`
  - `03-marked-bad.png`
  - `04-capture-wait.png`
- `zig build test` passed after isolating CTest from bundled Qt plugin paths.
- `QT_PLUGIN_PATH="$PWD/zig-out/plugins" zig build test` passed, proving the
  default product gate is robust against a bundled-plugin environment.
- `zig build qt-prefix-runtime-bundle starstudio-zig-boundary` passed, proving
  the product runtime plugin bundle still exists while the Zig shell stays
  behind the process-boundary contract.

Decision rationale:

- The Zig shell has useful evidence: it renders the frame-review states from
  USB-07C.1, keeps selected/latest/follow/triage/wait states distinct, and the
  boundary scan keeps it away from direct KStars, Ekos, FITS, legacy INDI GUI,
  `QString`, and `QWidget` ownership.
- The Zig shell is also much smaller in current source shape:
  `starstudio-zig/main.zig` is 493 lines, while the current
  `kstars/starstudio/*.cpp` and `kstars/starstudio/*.h` product surface totals
  2,407 lines.
- That lower line count is not enough to make it a replacement candidate. The
  C++ product screenshots still show the broader release shell: image workspace,
  session setup, equipment connection state, device detail, simulator controls,
  and product runtime context. The Zig screenshots prove a focused mock
  frame-review shell, not a full product shell with the same operational state.
- The current Zig evidence therefore risks looking simpler because it omits
  required capture/session/device status. USB-08A names that as a replacement
  blocker.
- `zig-out/bin/starstudio` remains the release path. `zig-out/bin/starstudio-zig`
  remains opt-in evidence only.

Follow-up:

- Do not replace the C++ shell from the current Zig experiment.
- Any future replacement reconsideration should start as a new documented ticket
  or plan with live process-boundary input, feature-comparable screenshots,
  keyboard interaction evidence, default gate stability, and a migration path
  that keeps `zig-out/bin/starstudio` unchanged until a later explicit switch.

## Remaining Plan Notes

USB-04 is no longer about creating a new entry point. USB-03 already added
`test-legacy` and documented the opt-in CMake flag. USB-04 should validate that
entry point against the current upstream-tracked tree and record the first real
blocker, if any.

USB-05 and USB-06 are complete. Star Studio should not regain velocity by
editing Ekos or FITS widgets. Device and capture work must keep moving through
product-owned service APIs that can later be used by the C++ shell or an
opt-in Zig shell.

USB-07A through USB-07E are complete. The Zig experiment now has a process
boundary contract, opt-in build, first GTK4 shell, frame-review UX, separate
screenshot evidence, and ownership scan coverage. The experiment should still
render against mock, JSON, local socket, or another process boundary before any
C ABI is introduced.

USB-08A through USB-08C are complete. The first evidence-backed replacement
decision keeps the Zig shell opt-in because it proves a focused mock
frame-review shell, not a full product replacement with comparable
capture/session/device state.

## Next Action

No USB migration ticket is active after USB-08C. Before starting more Zig
replacement work, create a new plan ticket that begins with live
process-boundary input and feature-comparable screenshots instead of replacing
the C++ release shell from the current mock renderer.
