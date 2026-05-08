# Star Studio UI Regression Recovery Plan

## Status

Active recovery plan for broad Star Studio shell and first-run journey
regressions.

## Scope

Restore the product shell to the GNOME HIG and implementation blueprint after
regressions where primary actions stopped doing useful work, simulator defaults
fell below the first screen, and the right-side support area competed with the
image workspace.

## Tickets

| ID | Goal | Dependencies | Acceptance | Gate |
| --- | --- | --- | --- | --- |
| UIR-01 | Restore crash-free primary action wiring | none | Find Target, Connect Devices, Add Devices, Edit List, Star Map, Advanced, Center Target, Plan, and Capture Preview all update Star Studio state without opening legacy-first surfaces or crashing | `zig build`, product interaction test |
| UIR-02 | Restore first-screen simulator visibility | UIR-01 | Camera, Mount, Imaging Optics, Site, and Guiding simulator defaults are visible before the long device diagnostics panel | non-headless screenshot |
| UIR-03 | Restore image-centric layout balance | UIR-01 | image workspace remains the largest stable region and the right panel is a bounded support column | non-headless screenshot |
| UIR-04 | Establish Star Studio visual system | UIR-03 | The standalone shell uses native window chrome, Qt GNOME portal theming, Wayland Adwaita decoration, and no duplicate in-app window controls | `zig build`, non-headless screenshot |
| UIR-05 | Rebuild GNOME HIG acceptance slice | UIR-01, UIR-02, UIR-03, UIR-04 | acceptance script exercises the first-run journey with simulator-backed controls | `zig build test-ui` |
| UIR-06 | Supersede legacy device backport with Star Studio device boundary | UIR-04, USB-05 | Connect Devices starts from the Star Studio shell and renders Camera, Mount, Imaging Optics, Site, and Guiding readiness from Star Studio-owned device state instead of legacy INDI panel ownership | product acceptance slice |
| UIR-07 | Backport Target Finder backend | UIR-04 | Find Target uses catalog search while keeping the capture workspace primary | product acceptance slice |
| UIR-08 | Backport Capture Preview workspace | UIR-04 | Capture Preview shows real frame metadata, history, and image state in the Star Studio image workspace | product acceptance slice |
| UIR-09 | Backport Center Target plate solving | UIR-06, UIR-07, UIR-08 | Center Target runs the legacy solve/slew flow through Star Studio state and diagnostics | product acceptance slice |

## Progress Log

| ID | Commit | Notes |
| --- | --- | --- |
| UIR-01 | this commit | Wire primary shell actions to local Star Studio state and cover them with product tests |
| UIR-02 | this commit | Move default simulator summary above the device diagnostics panel |
| UIR-03 | this commit | Rebalance shell spacing and right-panel width so the image workspace leads |
| UIR-04 | this commit | Add the Star Studio style module and remove duplicate in-app window controls |
| UIR-04 | this commit | Replace the Fusion/QSS imitation with Qt GNOME portal theme defaults and bundled Wayland Adwaita window decoration |
| UIR-04 | this commit | Guard native integration before QApplication construction and bundle the Wayland graphics integration plugins |
| UIR-06 | USB-05 | Superseded the legacy device-state backport path with the Star Studio-owned per-device activation/session boundary |

## Boundary Alignment

UIR-06 originally described backporting legacy INDI/profile state into Star
Studio rows. USB-05 changes that direction: Star Studio owns the product device
model, and backend adapters may feed it only through narrow state boundaries.

Future recovery work should not reopen the legacy INDI panel as the product
surface. Device-related UI recovery must keep per-device activation, session
uncertainty, and failure isolation intact.
