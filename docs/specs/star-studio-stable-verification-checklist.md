# Star Studio Stable Verification Checklist

## Status

Living checklist for checks that should remain true after individual USB
tickets finish.

## Purpose

USB tickets can change implementation order, but some verification stays stable
across the whole Star Studio boundary effort. Keep those checks here as small,
repeatable units so each future task can update the checklist instead of hiding
new permanent gates inside one ticket note.

## Maintenance Rule

When a USB task lands:

1. Add any new durable invariant to this checklist.
2. Keep each item small enough to verify independently.
3. Name the command, test, artifact, or manual inspection that proves it.
4. Move ticket-specific evidence into the USB plan progress log, not here.
5. If a check stops proving the invariant, revise the check in the same change
   that changes the plan.

## Always-On Hygiene

| ID | Stable Check | Evidence | Update Trigger |
| --- | --- | --- | --- |
| SV-01 | Staged changes exclude unrelated dirty files and generated artifacts unless the task explicitly owns them | `git diff --cached --name-only` before commit | Every commit |
| SV-02 | Text diffs have no trailing whitespace or conflict markers | `git diff --check` | Every commit |
| SV-03 | Touched C++ Star Studio sources follow the repository style | `bash tools/run_astyle.sh --check <touched-cpp-files>` | Any C++ change |
| SV-04 | Completed changes are pushed to `origin/master` when working on the default branch | `git status --short --branch` and `git log -1 --oneline` after push | Every completed task |

## Product Gate

| ID | Stable Check | Evidence | Update Trigger |
| --- | --- | --- | --- |
| SV-10 | The default product gate stays Star Studio-owned and green | `zig build test` | Every USB implementation task |
| SV-11 | Legacy KStars/Ekos tests stay present but outside the default Star Studio gate | `zig build test` shows Star Studio product tests rather than the full legacy suite | Changes to `Tests/CMakeLists.txt`, `Tests/kstars_ui`, `Tests/ekos`, or acceptance scripts |
| SV-12 | New Star Studio model or boundary behavior has a focused CTest name | `ctest` output from `zig build test` lists the new focused test | New model, adapter, or boundary behavior |
| SV-13 | Product-owned screenshots are generated after user-facing shell, device, capture, or layout changes | `zig build screenshots` and `.artifacts/starstudio-screenshots/latest` | User-facing Star Studio changes |
| SV-14 | Screenshot artifacts include product shell, main shell, device detail, and simulator captures until a replacement artifact set is documented | `find -L .artifacts/starstudio-screenshots/latest -maxdepth 1 -name '*.png'` | Screenshot script or UI surface changes |

## Build And Runtime Surface

| ID | Stable Check | Evidence | Update Trigger |
| --- | --- | --- | --- |
| SV-15 | The default build still produces the Star Studio product binary | `zig build` | Build graph, dependency, or product target changes |
| SV-16 | Lightweight build-system checks still pass | `zig build check` | Build graph or verifier changes |
| SV-17 | The native/product boundary remains measurable | `zig build native-scout` | Source ownership or generated-code boundary changes |
| SV-18 | The KDE-free target surface remains measurable | `zig build check-kde-free` | KDE/KF include or link boundary changes |
| SV-19 | Release/runtime surface checks stay available when release packaging changes | `zig build release`, `zig build release-runtime-surface`, `ldd zig-out/bin/starstudio` | Release layout or runtime dependency changes |
| SV-20 | Vendored dependency checks reject host Eigen resolution for the legacy CMake path | `zig build astro-deps` and `tools/eval_vendored_dependency_surface.sh` | Eigen, dependency-surface, or legacy CMake dependency changes |

## Experimental Zig Shell

| ID | Stable Check | Evidence | Update Trigger |
| --- | --- | --- | --- |
| SV-70 | The Zig shell stays opt-in and never replaces `zig-out/bin/starstudio` until an explicit replacement decision lands | `zig build starstudio-zig`, `bash tools/eval_starstudio_zig_shell_skeleton.sh zig-out/bin/starstudio-zig zig-out/bin/starstudio`, and `zig build` | USB-07B or later Zig build changes |
| SV-71 | The Zig experiment consumes process-boundary state before any C ABI or direct Qt/KStars object ownership | `zig build process-boundary-contract` and `bash tools/eval_starstudio_process_boundary_contract.sh .` | USB-07A, USB-07C, or USB-07E changes |
| SV-72 | Default C++ product gates remain unchanged when the Zig experiment changes | `zig build test`, `zig build screenshots`, and release gate review | USB-07B or later Zig experiment changes |
| SV-73 | Zig screenshots use a separate artifact root from `.artifacts/starstudio-screenshots/latest` | opt-in Zig screenshot gate plus artifact path review | USB-07D or USB-08B screenshot changes |
| SV-74 | Zig evidence comparison starts from an explicit rubric rather than language preference | USB-08A rubric review | USB-08 comparison or replacement-candidate work |
| SV-75 | The first visible Zig shell follows the Star Studio GNOME HIG philosophy instead of deferring design polish | `zig build starstudio-zig`, `zig build starstudio-zig-launch-smoke`, and USB-07C HIG review against `docs/specs/star-studio-gnome-hig-philosophy.md` | USB-07C or later Zig UI changes |
| SV-76 | The Zig shell keeps recent frames reviewable while capture is running | `zig build starstudio-zig`, `zig build starstudio-zig-launch-smoke`, and USB-07C.1 HIG review | USB-07C.1 or later Zig frame/capture UI changes |
| SV-77 | The Zig shell keeps selected frame, latest frame, capture progress, and drift context visibly distinct | `zig build starstudio-zig`, `zig build starstudio-zig-launch-smoke`, and USB-07C.1 HIG review | USB-07C.1 or later Zig frame/capture UI changes |
| SV-78 | Capture wait reasons stay visible without covering or resetting frame review | `zig build starstudio-zig`, `zig build starstudio-zig-launch-smoke`, and USB-07C.1 HIG review | USB-07C.1 or later Zig capture-state UI changes |
| SV-79 | Bad-frame triage is reachable from frame review as non-destructive `Good`/`Bad` marks before a dedicated blink workflow is required | `zig build starstudio-zig`, `zig build starstudio-zig-launch-smoke`, and USB-07C.1 HIG review | USB-07C.1 or later Zig frame review changes |
| SV-80 | First-pass frame review proves inclusive GNOME HIG look-and-feel before choosing a storage identity scheme | USB-07C.1 HIG review plus diff review showing no filename, directory, sidecar, or catalog policy is introduced | USB-07C.1 or later frame triage changes |
| SV-81 | `Follow Latest` is visible as a switch: previous-frame review turns it off, latest-frame review turns it on, and new-frame feedback does not steal selection while it is off | `zig build starstudio-zig`, `zig build starstudio-zig-launch-smoke`, and self-check markers | USB-07C.1 or later frame navigation changes |
| SV-82 | Capture and review status uses proportional feedback layers: persistent session rows for ongoing state, transient inline feedback or toast for new frames and marks, and blocking alerts only for failures | `zig build starstudio-zig`, `zig build starstudio-zig-launch-smoke`, and HIG review | USB-07C.1 or later status feedback changes |
| SV-83 | Visible status text names its subject before state so users can tell whether a message belongs to camera, capture, selected frame, latest frame, follow mode, or review mark | HIG review plus screenshot inspection | USB-07C.1 or later status text changes |
| SV-84 | Normal waiting states such as dither settle or cooldown remain calmer than blocking failures and never look like destructive errors | HIG review plus screenshot inspection | USB-07C.1 or later capture wait/failure UI changes |
| SV-85 | Selected frame, latest frame, Follow Latest, and new-frame feedback remain visibly separate states | `zig build starstudio-zig`, `zig build starstudio-zig-launch-smoke`, self-check markers, and USB-07D screenshot set | USB-07C.1 or later frame review changes |

## Ownership Boundaries

| ID | Stable Check | Evidence | Update Trigger |
| --- | --- | --- | --- |
| SV-20 | `kstars/starstudio/**` does not take direct ownership of legacy INDI GUI, Ekos widgets, FITS viewer widgets, or upstream KStars UI classes | `bash tools/eval_starstudio_device_boundary.sh .` or the corresponding CTest | Star Studio include or adapter changes |
| SV-21 | Backend adapters expose narrow value/service state before product UI consumes them | Diff review shows Star Studio-owned structs or service functions at the product boundary | New backend integration |
| SV-22 | USB work does not make legacy Ekos/KStars UI polish the product path again | Diff review keeps Star Studio product work under `kstars/starstudio/**`, `Tests/starstudio/**`, and docs unless a plan explicitly scopes upstream-tracked repairs | Changes outside Star Studio-owned areas |
| SV-23 | Opt-in legacy test entry points remain trackable and documented even when blocked by upstream warning-as-error fallout | `zig build -Dcmake-args="-DFGSTARS_ENABLE_LEGACY_KSTARS_TESTS=ON" test-legacy` when the task changes that path, or a recorded blocker otherwise | Legacy test/build path changes |

## Device Boundary

| ID | Stable Check | Evidence | Update Trigger |
| --- | --- | --- | --- |
| SV-30 | Device activation is represented per device, not as one all-or-none profile state | `StarStudioDevices` | Device model changes |
| SV-31 | Adding or replacing one device does not reset already usable devices | `StarStudioDevices` attach coverage | Device attach/start/stop changes |
| SV-32 | A failed non-camera device does not erase camera activation, connection, session, or capture-ready state | `StarStudioDevices` failure-isolation coverage | Device failure changes |
| SV-33 | Shared server or process failure is represented as session uncertainty while preserving last known device state | `StarStudioDevices` session problem coverage | Session/server adapter changes |
| SV-34 | Device rows render from Star Studio-owned device state rather than hardcoded legacy control rows | Product test plus screenshot inspection | Workspace device UI changes |

## Capture Boundary

| ID | Stable Check | Evidence | Update Trigger |
| --- | --- | --- | --- |
| SV-40 | Preview capture eligibility depends on a capture-ready camera from the device model | `StarStudioCaptureBoundary` | Capture request changes |
| SV-41 | Session uncertainty blocks or defers capture without erasing last known camera state | `StarStudioCaptureBoundary` | Capture/session changes |
| SV-42 | Dependency failure names the blocking device and preserves last-frame metadata when possible | `StarStudioCaptureBoundary` | Capture dependency changes |
| SV-43 | Capture UI avoids Ekos capture widgets and FITS viewer widgets as product surfaces | `StarStudioCaptureBoundaryIncludes` | Capture UI or adapter changes |
| SV-44 | Screenshot evidence shows preview, last-frame, and blocked/degraded capture state without reopening legacy UI ownership | `zig build screenshots` plus visual inspection | Capture UI changes |

## Plan Hygiene

| ID | Stable Check | Evidence | Update Trigger |
| --- | --- | --- | --- |
| SV-50 | The active USB plan names the next actionable ticket after each completed ticket | `docs/specs/star-studio-upstream-boundary-plan.md` review | Every USB completion |
| SV-51 | Validation plans include exact gates and screenshot evidence before implementation starts | USB ticket section review | Before starting a new USB ticket |
| SV-52 | Stale backport, Manager, INDI panel, Ekos widget, or FITS widget wording is removed or explicitly marked legacy when it conflicts with the product boundary | `rg -n 'backport|Manager|INDI panel|Ekos widget|FITS widget' docs/specs` and context review | Plan grooming |
| SV-53 | Completed task results go into the plan progress log, while durable checks go into this checklist | Diff review of docs/specs | Every plan update |

## Heavy Completion Gates

| ID | Stable Check | Evidence | Update Trigger |
| --- | --- | --- | --- |
| SV-60 | Final completion evidence remains runnable as one command when release work changes | `zig build completion-evidence` | Release, runtime, or launch-smoke changes |
| SV-61 | Clean KDE-free build proof stays separate from screenshot or artifact-producing runs | `zig build clean-kde-free-build` in a clean checkout on a host/container without `libKF6` or `libKF5` | KDE-free build path changes |
| SV-62 | Launch smoke remains available for product binary runtime failures | `xvfb-run -a timeout 15s zig-out/bin/starstudio` or the launch-smoke inside `completion-evidence` | Runtime data, plugin, or executable launch changes |

Run screenshot/UI evidence and clean-checkout KDE-free evidence in separate
checkouts or after cleaning generated artifacts. Screenshot runs create
`.artifacts`, while the clean KDE-free verifier may reject a dirty worktree.
