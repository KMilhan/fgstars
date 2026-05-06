# Star Studio Implementation Blueprint

## Status

Implementation-order source of truth.

This document translates
[`Star Studio GNOME HIG Philosophy`](star-studio-gnome-hig-philosophy.md) into
workable engineering order. It intentionally describes the product as Star
Studio, not as a transition milestone from another interface.

## Guiding Rule

Keep user-facing improvements tied to simulator-backed, non-headless UI tests.
The product may keep internal KStars and Ekos classes while the external
experience becomes Star Studio.

## Current Gate

`scripts/eval_starstudio_acceptance.sh` is the product gate. It runs the
Star Studio smoke, journey, failure-state, simulator, screenshot, and GNOME HIG
checks on a Qt `xcb` display. By default it uses an isolated Xvfb display so the
tests do not take focus from the active GNOME session.

The gate covers:

- Star Studio opens as the primary shell.
- The Sky Map is secondary and does not own process lifetime.
- bundled data resolves from the installed Star Studio layout.
- Target Finder and Center Target journeys stay in the capture context.
- device connection and failure states remain visible.
- essential simulator combinations cover camera, mount, optical train, site,
  and guiding inputs.
- screenshots are available for GNOME HIG review.

## Implementation Order

| Step | Goal | Primary files | Gate |
| --- | --- | --- | --- |
| 1 | Keep the image workspace visually dominant | `Manager`, `CapturePreviewWidget`, workspace host | Star Studio shell screenshots |
| 2 | Make device connection obvious | Manager device rows, profile/device selection UI | failure-state and simulator tests |
| 3 | Bring device diagnostics into Star Studio | INDI panel bridge, diagnostics containers | simulator combinations |
| 4 | Make Target Finder the sky-map entry point | target search, sky map launch behavior | target finder journey |
| 5 | Make Center Target the normal alignment action | align orchestration, solve feedback | center target journey |
| 6 | Polish capture review | preview, history, image overlays | capture and shell journey |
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
- connection state
- blocking issue, if any
- most important live value
- settings changed from defaults
- diagnostics link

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
