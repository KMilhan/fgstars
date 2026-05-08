# Star Studio Implementation Blueprint

## Status

Implementation-order source of truth.

This document translates
[`Star Studio GNOME HIG Philosophy`](star-studio-gnome-hig-philosophy.md) into
workable engineering order. It intentionally describes the product as Star
Studio, not as a transition milestone from another interface.

Experimental shell work, including any `starstudio-zig` target, is tracked in
[`Star Studio Upstream Boundary Plan`](star-studio-upstream-boundary-plan.md).
It does not change this product implementation order until a separate
replacement decision lands.

## Guiding Rule

Keep user-facing improvements tied to simulator-backed, non-headless UI tests.
The product may keep internal KStars and Ekos backend adapters while the
external experience and product state stay in Star Studio-owned boundaries.

## Current Gate

`scripts/eval_starstudio_acceptance.sh` is the product gate. It runs the
Star Studio smoke, journey, failure-state, simulator, screenshot, and GNOME HIG
checks on a Qt `xcb` display. By default it uses an isolated Xvfb display so the
tests do not take focus from the active GNOME session.

This remains the C++ Star Studio product gate. Experimental shell gates must be
opt-in and must not replace this command or its screenshot artifacts.

The gate covers:

- Star Studio opens as the primary shell.
- The Sky Map is secondary and does not own process lifetime.
- bundled data resolves from the installed Star Studio layout.
- Target Finder and Center Target journeys stay in the capture context.
- device activation, session uncertainty, and failure states remain visible.
- later device attach or failure does not reset already usable devices.
- essential simulator combinations cover camera, mount, optical train, site,
  and guiding inputs.
- screenshots are available for GNOME HIG review.

## Implementation Order

| Step | Goal | Primary files | Gate |
| --- | --- | --- | --- |
| 1 | Keep the image workspace visually dominant | `kstars/starstudio/workspace.cpp`, `ShellWindow` | Star Studio shell screenshots |
| 2 | Make device readiness obvious | `starstudio_devices`, workspace device rows, product tests | `StarStudioDevices`, screenshots |
| 3 | Bring diagnostics into Star Studio-owned state | `starstudio_devices`, diagnostics containers, narrow backend adapters | boundary scan, simulator screenshots |
| 4 | Make Target Finder the sky-map entry point | target search, sky map launch behavior | target finder journey |
| 5 | Make Center Target the normal alignment action | align orchestration, solve feedback | center target journey |
| 6 | Define capture preview state on the device boundary | `starstudio_capture`, `starstudio_devices`, image workspace | capture model tests, screenshots |
| 7 | Keep advanced tools available without owning the first screen | menu actions, advanced panels | smoke and screenshot checks |

## Layout Rules

- The image workspace stays central and larger than side panels.
- The right panel contains session support, not a wall of raw properties.
- Device rows use containers, labels, icons, and diagnostic affordances.
- Primary actions use task language.
- Advanced subsystem terms appear in details, logs, and diagnostics.
- The Sky Map is opened intentionally and closing it does not close the shell.

## Device Rules

Each device category should expose the same understandable model:

- desired device
- activation state
- connection state
- session identity or uncertainty
- blocking issue, if any
- most important live value
- settings changed from defaults
- diagnostics link

Device state is isolated by default:

- adding, starting, stopping, or repairing one device does not restart the full
  device profile
- a failed non-camera device does not erase the camera's last known connected
  or capture-ready state
- shared process loss is shown as session uncertainty, not as a silent reset of
  every device row

Capture state must consume the device model instead of duplicating it:

- preview capture can run only from a capture-ready camera
- capture blocking reasons name the specific missing or failed dependency
- last-frame metadata remains visible when a later dependency fails
- recent frames remain reviewable while a new capture is running
- left/right arrow keys navigate recent frames when the image workspace has
  focus
- selected frame and latest frame remain distinct so capture progress or frame
  arrival does not erase what the user is inspecting
- `Follow Latest` is a visible mode: selecting a previous frame turns it off,
  selecting the latest frame or the mode control turns it on
- newly arrived frames use a badge, toast, or similarly transient feedback when
  the user is reviewing a previous frame
- drift context is visible near the selected frame without requiring a
  diagnostic panel
- dither, guiding settle, recenter, cooldown, and device delay states explain
  why capture is waiting without covering frame review
- obvious bad-frame triage is available from the frame review path so users can
  mark frames as `Good` or `Bad` before opening a dedicated blink workflow
- bad-frame triage marks are non-destructive review marks until a later storage
  identity policy explicitly says otherwise
- persistent status, transient feedback, and blocking alerts are visually
  distinct and proportional to the event
- the first frame-review implementation prioritizes inclusive GNOME HIG
  look-and-feel over filename, directory, or storage-identity policy
- Ekos capture widgets and FITS viewer widgets stay outside the product shell

Priority device facts:

- Camera: temperature, gain/noise relationship, focus effect, exposure state
- Mount: tracking, parking, slew/sidereal state, target state
- Optical Train: physical imaging set such as reducer, OTA, camera, filter
- Site: manual versus GPS-resolved location and local time
- Guiding: source, quality, availability, and last correction status

## Testing Rules

- UI tests are non-headless; offscreen tests are not the product gate.
- `scripts/eval_starstudio_acceptance.sh` is the default acceptance command.
- Screenshot review is required for layout or visual hierarchy changes.
- Legacy KStars/Ekos tests remain subsystem coverage, not proof that the Star
  Studio journey works.

## Definition of Done

A Star Studio change is done when:

- the first visible experience is capture-first
- the image workspace remains the main surface
- users can understand device readiness without a separate INDI window
- failed actions expose next steps and diagnostics
- the relevant Star Studio acceptance slice passes
- the implementation follows the GNOME HIG philosophy document
