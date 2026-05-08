# Star Studio

Star Studio is a desktop workspace for astrophotography. Its goal is to help
people connect equipment, choose a target, center it, and review captured images
without making them assemble the workflow from low-level astronomy modules.

The project builds on the long-running KStars and Ekos codebase. We are grateful
for that foundation. Star Studio is the capture-first product surface in this
repository: the image workspace is central, the sky map supports target
selection, and device details are presented as understandable session state.

## Design Direction

Star Studio follows a GNOME HIG-inspired product philosophy:

- keep the main task visible
- use plain, human labels before subsystem jargon
- make common actions easy and advanced controls discoverable
- group changing information into calm, readable containers
- explain device failures with next steps and diagnostics
- keep the captured image as the primary workspace

The design source of truth is
[`docs/specs/star-studio-gnome-hig-philosophy.md`](docs/specs/star-studio-gnome-hig-philosophy.md).
The implementation order is tracked in
[`docs/specs/star-studio-implementation-blueprint.md`](docs/specs/star-studio-implementation-blueprint.md).

## User Experience Goals

The first-run journey should be understandable to someone setting up an imaging
session:

1. Add the devices they want to connect.
2. See which devices are connected, disconnected, or blocked.
3. Inspect diagnostics for each device without opening a separate legacy panel.
4. Search for a target from the Star Studio shell.
5. Prepare the mount, focus, align, center the target, and capture a preview.

Advanced astronomy and device-control features remain available. They should not
be the first thing a new user has to understand.

## Building

Star Studio currently uses Qt 6, KDE Frameworks 6, INDI, StellarSolver, OpenCV,
and astronomy support libraries. The Forgejo CI package lists are the most
current build reference for supported Linux targets:

- Ubuntu 26.04 LTS
- Fedora
- Arch Linux

See [`scripts/ci_prepare_build_deps.sh`](scripts/ci_prepare_build_deps.sh) for
distribution package names.

Local development can use the full build package set from
`scripts/ci_prepare_build_deps.sh`. For USB-08 evidence work specifically,
`zig build test`, `zig build screenshots`, and the legacy C++ evidence gates
still require host CMake, ECM, and Qt/KDE development packages such as Qt
WebSockets. The repository carries Eigen plus many third-party astronomy and
image sources, but these legacy gates still use host CMake package discovery
for Qt/KDE generated-code paths, and the repository-owned Qt prefix is
currently a smaller product-runtime subset rather than every Qt module required
by the legacy root CMake project. UI and screenshot gates also need an X11 test
runtime. Install the runtime packages from
[`scripts/ci_prepare_runtime.sh`](scripts/ci_prepare_runtime.sh), which provide
`dbus-run-session`, `xvfb-run`, and related X11 helpers.

The opt-in Zig screenshot gate and USB-08 side-by-side evidence workflow also
need window capture tools. If the full build package set is already installed,
these are the extra runtime and capture packages to check:

```bash
# Ubuntu/Debian
sudo apt-get install cmake extra-cmake-modules qt6-base-dev qt6-base-dev-tools qt6-declarative-dev qt6-websockets-dev dbus dbus-x11 xvfb xauth x11-utils openbox xdotool imagemagick gnome-screenshot

# Fedora
sudo dnf install cmake extra-cmake-modules qt6-qtbase-devel qt6-qtdeclarative-devel qt6-qttools-devel qt6-qtwebsockets-devel dbus-x11 xorg-x11-server-Xvfb xorg-x11-xauth xdpyinfo openbox xdotool ImageMagick gnome-screenshot

# Arch Linux
sudo pacman -S --needed cmake extra-cmake-modules qt6-base qt6-declarative qt6-tools qt6-websockets dbus xorg-server-xvfb xorg-xauth xorg-xdpyinfo openbox xdotool imagemagick gnome-screenshot
```

Zig is the primary local build driver. CMake remains as the legacy backend for
Qt/KDE generated code while Star Studio moves native build ownership one
boundary at a time. The executable is copied to `zig-out/bin/starstudio`, and
the inherited astronomy runtime data is copied to `zig-out/share/starstudio`;
CMake intermediates stay under `.zig-cache/`.

Typical local build:

```bash
zig build
```

Run the executable:

```bash
zig build run
```

Common developer tasks:

```bash
zig build test
zig build test-ui
zig build screenshots
zig build format
zig build check
zig build install
zig build legacy-install
zig build native-scout
zig build release
zig build completion-evidence
```

The root `Makefile` is a compatibility layer for familiar commands such as
`make build`, `make test`, and `make install`; those targets delegate to
`zig build`.

The clean-checkout KDE-free proof is separate from normal host development
because developer machines may have KDE Frameworks installed for the legacy
backend:

```bash
zig build clean-kde-free-build
```

Run that gate inside a host or container where `ldconfig -p` reports no
`libKF6` or `libKF5` libraries.

## Testing

For Star Studio product work, use the Star Studio acceptance gate:

```bash
zig build test-ui
```

The gate runs Qt UI tests on an `xcb` display. By default it uses an isolated
Xvfb display so non-headless UI tests do not take focus from the active GNOME
session.

Subsystem tests still matter, especially around astronomy calculations, device
control, capture, focus, guiding, and plate solving. They are not a substitute
for the Star Studio journey gate when changing the product surface.

For development screenshots, use the screenshot capture gate:

```bash
zig build screenshots
```

The gate builds the Star Studio screenshot tests, captures the product shell,
main shell, device details, and simulator surfaces, then writes PNG files under
`.artifacts/starstudio-screenshots/<timestamp>/`. The
`.artifacts/starstudio-screenshots/latest` symlink points at the newest capture.

## CI

Forgejo Actions are the active CI entry point. Workflow files live under
`.forgejo/workflows/`.

The build workflow runs on Ubuntu 26.04, Fedora, and Arch Linux containers. See
[`docs/forgejo-ci.md`](docs/forgejo-ci.md) for the CI topology and local
validation commands.

## License

Star Studio is distributed under the GNU Affero General Public License version 3
or later. The root [`LICENSE`](LICENSE) file is the product license.

The [`LICENSES/`](LICENSES/) directory is not a second product license. It is a
REUSE-style collection of license texts used by inherited source files,
third-party assets, and data files with their own SPDX identifiers.

## Code Style

C++ sources use the repository AStyle configuration:

```bash
zig build format
```

Warnings are treated as errors in CI and should be treated the same way during
local development.

Star Studio is built as C++26 over Qt 6. When a newer compiler reports a warning
in touched code, treat it as a correctness issue and update the code rather than
disabling the warning. Compatibility shims for Qt or standard-library transition
gaps must be narrow, documented in code, and kept out of product logic.

## Planning Workflow

Star Studio uses topic plan documents in `docs/specs/` as the working
replacement for an external issue tracker on multi-step engineering themes.
Each plan should be executable in order and should contain ticket-style IDs,
dependencies, primary changes, acceptance criteria, verification gates, stop
conditions, and a progress log.

When a theme is too broad for one commit, start by creating or updating a
`*-plan.md` document, then land each ticket-sized change against that document.
The progress log in the plan records completed commits and replaces issue
comments for that theme.

## Documentation

Useful entry points:

- [`Tests/README.md`](Tests/README.md): test layout and Star Studio UI gate
- [`docs/indi-vendoring.md`](docs/indi-vendoring.md): vendored INDI test runtime
- [`docs/forgejo-ci.md`](docs/forgejo-ci.md): Forgejo CI
- [`docs/specs/star-studio-self-sufficient-build-plan.md`](docs/specs/star-studio-self-sufficient-build-plan.md):
  sequential KDE removal and repository-owned dependency plan
- [`docs/specs/star-studio-self-sufficient-build-goal.md`](docs/specs/star-studio-self-sufficient-build-goal.md):
  copy-paste `/goal` prompt for running the self-sufficient build plan as a
  long agentic task
- [`README.images`](README.images): image and catalog attribution inherited from
  the upstream astronomy data set

## Attribution

Star Studio stands on the work of the KStars, Ekos, INDI, KDE, Qt, and broader
open astronomy communities. Much of the astronomy data and device-control
infrastructure in this repository comes from that ecosystem.

We keep those foundations visible because they matter. The product work in this
repository focuses on making an astrophotography session easier to understand,
more inclusive, and calmer to operate.
