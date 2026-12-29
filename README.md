# Star Studio

Star Studio is a calm, image-first desktop workspace for astrophotography built
with **GTK 4 + Libadwaita** (Zig 0.17+) and an independent **headless C++26
backend daemon** (`starstudio-daemon`).

Its goal is to help people connect equipment, search OpenNGC targets, slew and
plate-solve/center, execute multi-frame sequences with guiding telemetry, and
triage captured FITS frames without forcing them to assemble the workflow from
low-level astronomy modules.

## Architecture

Star Studio uses a strict two-process architecture with **zero Qt and zero KDE
runtime dependencies** in the product binaries:

1. **Native GNOME HIG Shell (`starstudio/ui/` → `zig-out/bin/starstudio`)**:
   - Written in Zig 0.17+ with `addTranslateC` over `<adwaita.h>`, `<gtk/gtk.h>`,
     and `<gio/gio.h>`.
   - Declarative `GtkBuilder` `.ui` templates compiled into a GResource bundle
     via `glib-compile-resources`.
   - `AdwApplicationWindow` + `AdwOverlaySplitView` + `AdwHeaderBar` +
     `AdwToastOverlay` + `AdwBanner` + `AdwStatusPage` + `AdwPreferencesPage`
     (`AdwExpanderRow` per device) + `AdwDialog` Target Finder.
2. **Headless C++26 Daemon (`starstudio/daemon/` → `zig-out/bin/starstudio-daemon`)**:
   - Directly supervises and speaks INDI TCP/XML to the vendored INDI runtime
     (`indiserver` + simulator/real drivers).
   - Decodes FITS images with vendored CFITSIO + zlib, stretches previews with
     MAD/MTF STF into 8-bit PNGs, extracts stars/HFR and frame-to-frame drift
     with vendored StellarSolver **SEP**, and solves plates in-process with
     vendored **Astrometry.net** (and Meeus J2000 ↔ JNow precession).
   - Queries `kstars/data/OpenNGC.kscat` (SQLite3) and persists non-destructive
     frame triage marks (`session-triage.json`).
   - Talks to `starstudio` over versioned NDJSON JSON-RPC 2.0
     ([`starstudio/protocol/starstudio-ipc-v1.md`](starstudio/protocol/starstudio-ipc-v1.md)).

## Design Direction

- Design source of truth:
  [`docs/specs/star-studio-gnome-hig-philosophy.md`](docs/specs/star-studio-gnome-hig-philosophy.md)
- Active architecture & ticket plan:
  [`docs/specs/star-studio-libadwaita-daemon-plan.md`](docs/specs/star-studio-libadwaita-daemon-plan.md)

## Building

Star Studio uses `zig build` (Zig 0.17+) as the primary developer entry point.
The inherited upstream KStars/Ekos CMake tree stays untouched behind legacy
targets (`zig build configure`, `zig build test-legacy`).

### Native Star Studio dependencies

```bash
# Ubuntu / Debian
sudo apt-get install libgtk-4-dev libadwaita-1-dev libsqlite3-dev libgsl-dev libglib2.0-dev-bin pkg-config

# Fedora
sudo dnf install gtk4-devel libadwaita-devel sqlite-devel gsl-devel glib2-devel pkgconf-pkg-config

# Arch Linux
sudo pacman -S --needed gtk4 libadwaita sqlite gsl glib2 pkgconf zig
```

Build the native Libadwaita shell and headless C++26 daemon:

```bash
zig build
```

Build the vendored INDI simulator runtime (once per clean checkout):

```bash
zig build indi-runtime
```

Run Star Studio:

```bash
zig build run
```

## Testing & Visual Review

```bash
zig build test-daemon   # C++26 daemon unit, SEP/Astrometry plate-solve, live INDI center & sequence tests
zig build test-ui       # Live virtual compositor geometry/clipping/HIG audit + zero-Qt/KDE check
zig build test          # Runs both test-daemon and test-ui
zig build screenshots   # Captures 5 live Libadwaita screenshots to .artifacts/starstudio-screenshots/latest/
zig build check         # Git diff check, Forgejo CI topology, Qt6-only legacy guard, Python compile check
zig build format        # Format C++ sources with repository .astylerc
```

Non-headless UI tests and screenshot captures automatically run under
`kwin_wayland --virtual` (Wayland native) with an `xvfb-run` fallback.

## Code Style & Compiler Policy

- C++26 with `-Wall -Wextra -Werror` on all Star Studio daemon code.
- Format C++ sources with `zig build format` (`.astylerc`).
- Keep `starstudio` and `starstudio-daemon` free of Qt and KDE linkage.

## License

Star Studio is distributed under the GNU Affero General Public License version 3
or later. See [`LICENSE`](LICENSE) and [`LICENSES/`](LICENSES/).

## Attribution

Star Studio stands on the work of the GNOME/GTK/Libadwaita, KStars, Ekos, INDI,
StellarSolver, Astrometry.net, SEP, CFITSIO, and OpenNGC communities.
