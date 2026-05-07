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
| UIR-04 | Rebuild GNOME HIG acceptance slice | UIR-01, UIR-02, UIR-03 | acceptance script exercises the first-run journey with simulator-backed controls | `zig build test-ui` |

## Progress Log

| ID | Commit | Notes |
| --- | --- | --- |
| UIR-01 | this commit | Wire primary shell actions to local Star Studio state and cover them with product tests |
| UIR-02 | this commit | Move default simulator summary above the device diagnostics panel |
| UIR-03 | this commit | Rebalance shell spacing and right-panel width so the image workspace leads |
