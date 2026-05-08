# Star Studio GNOME HIG Philosophy

## Status

Product and interaction design source of truth.

Star Studio is an astrophotography workspace. It is built on proven astronomy
and device-control code, but its user experience should feel like a calm GNOME
desktop application: focused, inclusive, direct, and respectful of attention.

The GNOME Human Interface Guidelines are the design reference for this product
surface. Star Studio follows their emphasis on simplicity, consistency,
accessibility, progressive disclosure, and adaptive layouts while keeping the
technical depth required by astrophotography.

## Product Position

Star Studio is not a planetarium-first application.

The sky map is useful, but it is a supporting tool for finding and framing a
target. The image workspace is the center of the application because the user is
trying to create and judge images. Device controls, solving, guiding, focusing,
and scheduling should serve that workspace instead of competing with it.

The first screen should answer these questions:

- What am I trying to capture?
- Is my equipment connected and ready?
- What did the camera last see?
- What should I do next?

## Design Commitments

### Image Workspace First

The captured image or next preview is the primary object on screen. It receives
the largest stable area, owns overlays, and stays visible while the user moves
through target selection, focusing, guiding, and capture.

### Frame Review During Capture

During an exposure, the user cannot inspect the new image yet. The workspace
should keep previous and recent frames available so the user can compare drift,
focus, clouds, and framing while the current capture continues.

Left/right arrow keys should move through recent frames when the image
workspace has focus. A newly arrived frame should update the latest-frame state,
but it should not steal the selected frame unless the user has chosen to follow
latest. Capture progress, selected frame, latest frame, and drift context should
remain visually distinct.

`Follow Latest` is a visible switch, not a one-shot action. It is on by default.
Choosing a previous frame turns it off so new frames arrive as noticeable
updates without stealing the selected frame. Choosing the latest frame or
turning `Follow Latest` back on resumes automatic selection of incoming frames.

Waiting between captures should be explained in the capture context. Dither,
guiding settle, recenter, cooldown, and device delay states should show the
reason for the wait and the next expected transition without covering or
resetting the selected frame.

Status feedback should stay proportional to the event. Ongoing capture status
belongs in persistent session rows, newly arrived frames or mark changes belong
in transient inline feedback such as a small badge or toast, and blocking
alerts are reserved for failures that stop the journey.

Frame review should support fast triage before dedicated blink comparison is
needed. Users should be able to mark obvious bad frames, compare neighboring
frames, and mark frames as `Good` or `Bad` with a Lightroom-like review rhythm
while the capture sequence continues. `Bad` is a non-destructive review mark,
not a file deletion or storage policy.

The first version should sell the feel of the workflow before it commits to a
storage identity scheme. It should make frame review approachable with GNOME
HIG inclusive-design cues: clear labels, visible focus, keyboard-friendly
actions, non-color-only state, and compact language that explains what the user
can do now.

### Inclusive By Default

Star Studio should avoid making users prove expertise before they can proceed.
Primary labels use task language such as `Find Target`, `Center Target`,
`Capture Preview`, and `Start Sequence`. Technical terms such as INDI, solver,
sync, PHD2, and meridian flip remain available in details and diagnostics.

### Progressive Disclosure

Common actions appear first. Advanced settings are close by, but they should be
inside details, popovers, secondary panels, or diagnostics until needed. A
beginner should not have to understand every subsystem to connect a camera and
capture a preview. An expert should still be able to inspect and override the
subsystem state.

### Calm Status, Clear Failure

Status should be legible without relying on red/green traffic-light colors.
Each device row should show intent, current state, and the next useful action.
Failures should say what failed, why it matters, and where to inspect details.

### Local, Human Language

The interface should speak from the user's point of view:

- `Camera` instead of `CCD Simulator`
- `Mount` instead of telescope driver jargon
- `Site` instead of GPSD as the primary label
- `Guiding` instead of PHD2 as the primary label
- `Optical Train` only when the UI explains the physical equipment set

### Adwaita-Adjacent Visuals

The Qt interface should still follow GNOME visual expectations where practical:

- restrained spacing and alignment
- symbolic icons for common actions
- containers for grouped device and diagnostic state
- header-bar-like top structure
- no decorative chrome that competes with the image
- readable typography and accessible contrast

### Adaptive Density

Astrophotography has changing, high-volume information. Star Studio should not
solve that by dumping every property into the main view. It should use layered
density:

- main workspace for image and task state
- compact device summary for readiness
- expandable diagnostics for changing device properties
- history and logs as secondary review surfaces

## Required First-Run Journey

The first-run experience must allow a user to move forward without knowing
legacy module boundaries:

1. Add or choose devices.
2. See which devices are connected, missing, or misconfigured.
3. Search for a target.
4. Unpark or prepare the mount when needed.
5. Capture a rough solve frame.
6. Focus roughly enough to continue.
7. Run polar alignment if the setup requires it.
8. Focus again.
9. Go to or manually slew to the target.
10. Center the target with plate solving.
11. Capture a preview or start a sequence.

The UI may expose advanced module controls, but it should not require the user
to discover this flow by opening unrelated legacy panels.

## Device Panel Model

The device panel is part of Star Studio, not a separate legacy control window.

Each device category should show:

- what the user wants to connect
- whether it is connected
- what is blocking connection
- the most important live state
- changed settings that differ from defaults
- a diagnostic detail view for advanced properties

Device state should use text, icons, grouping, and severity levels rather than
ambiguous colored backgrounds.

Device failures should be isolated by default. Adding or repairing a focuser,
mount, filter wheel, guide device, or auxiliary device should not require the
whole device profile to stop and restart when another device is already usable.
A failure in one device should stay on that device unless a requested operation
directly depends on it.

Shared process or server failure is different from device failure. Star Studio
should show that as session uncertainty, preserve each device's last known
state, and avoid erasing capture readiness or last-frame context until the
camera itself is known to be unusable.

## Star Map Role

The star map is `Target Finder` or `Sky Map`, depending on context. It should
not open as the dominant first window. Closing it should not close Star Studio.
It supports object discovery, visibility, and framing, while the capture
workspace remains the main application surface.

## Acceptance Standard

Star Studio design work is acceptable when:

- the image workspace is visually dominant
- task language is primary and subsystem language is secondary
- device connection status is understandable without opening a separate INDI
  window
- changed device settings are visible in diagnostics
- keyboard, pointer, and screen-reader users can infer structure from labels
  and grouping
- non-headless UI tests and screenshots exercise the journey

## Non-Goals

This philosophy does not require:

- rewriting the application in GTK
- removing the astronomy engine
- removing expert controls
- hiding logs or diagnostics
- renaming every internal class before user-facing language improves
