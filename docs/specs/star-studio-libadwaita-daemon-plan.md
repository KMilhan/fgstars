# Star Studio Libadwaita Shell & Headless Daemon Plan

## Status

Completed (`LD-01` through `LD-07` landed and verified on `master`).

Supersedes the C++/Qt mock shell (`kstars/starstudio/`) and the exploratory
manual-binding prototype (`starstudio-zig/`).

## Decision Summary

Star Studio moves to a strict two-process architecture:

1. **Native GNOME HIG UI (`starstudio/ui/`, binary `zig-out/bin/starstudio`)**:
   - Written in Zig (0.17+) using `addTranslateC` over `<adwaita.h>` /
     `<gtk/gtk.h>` / `<gio/gio.h>` (GTK 4 + Libadwaita 1.x).
   - Declarative `GtkBuilder` `.ui` templates compiled into a GResource bundle
     via `glib-compile-resources`.
   - Zero Qt, zero KDE Frameworks, zero direct KStars/Ekos/FITS/INDI object
     ownership.
2. **Independent Headless Backend Daemon (`starstudio/daemon/`, binary `zig-out/bin/starstudio-daemon`)**:
   - Written in C++26 with zero Qt/KDE GUI dependencies.
   - Directly supervises and talks to the repository-owned INDI runtime
     (`indiserver` + simulator/real INDI drivers) over the INDI TCP/XML
     protocol.
   - Reads and auto-stretches real FITS frames using vendored CFITSIO
     (`third_party/cfitsio`) + zlib (`third_party/libxisf/zlib`), writing real
     stretched 8-bit PNG previews plus frame statistics/metadata for the UI.
   - Serves real astronomical catalog search over `kstars/data/` catalogs.
   - Communicates with `starstudio` over versioned NDJSON JSON-RPC 2.0 on
     stdin/stdout (managed via `GSubprocess`) and optional Unix domain socket.

## Ownership Boundaries

| Path | Owner | Role |
| --- | --- | --- |
| `starstudio/protocol/` | Star Studio | Versioned IPC contract (`starstudio.ipc.v1`) |
| `starstudio/daemon/` | Star Studio | Headless C++26 engine daemon (INDI, CFITSIO, PNG STF preview, catalog search) |
| `starstudio/ui/` | Star Studio | Native Zig + GTK4 + Libadwaita shell + GtkBuilder `.ui` + GResource |
| `kstars/`, `Tests/` | Upstream-tracked | Keep close to `upstream/master`; no Star Studio UI hacks |
| `build.zig` | Star Studio | Primary Zig 0.17+ developer build, test, screenshot, and check driver |

## Tickets

| ID | Goal | Dependencies | Acceptance | Gate |
| --- | --- | --- | --- | --- |
| LD-01 | Immediate cutover: remove C++/Qt mock shell, remove broken `workspacesession` legacy test drift, and migrate `build.zig` to Zig 0.17+ | none | Old `kstars/starstudio/` mock UI, `Tests/starstudio/`, and `starstudio-zig/` prototype are removed; `Tests/kstars_ui` builds cleanly with `-DFGSTARS_ENABLE_LEGACY_KSTARS_TESTS=ON`; `zig build` targets Zig 0.17+ cleanly | `cmake` configure + legacy UI test build + `zig build check` |
| LD-02 | Implement headless `starstudio-daemon` with real INDI TCP/XML client, vendored CFITSIO FITS→STF PNG previewer, and real catalog search | LD-01 | `starstudio-daemon` compiles with C++26 `-Wall -Wextra -Werror`, passes unit tests (catalog search, FITS stretch PNG generation, protocol framing), and captures a real FITS→PNG preview from vendored `indiserver` + `indi_simulator_ccd` | `zig build test-daemon` |
| LD-03 | Implement native Zig + Libadwaita + GtkBuilder `.ui` shell (`starstudio`) connected live to `starstudio-daemon` | LD-02 | Uses `AdwApplicationWindow`, `AdwOverlaySplitView`, `AdwToolbarView`, `AdwHeaderBar`, `AdwToastOverlay`, `AdwBanner`, `AdwStatusPage`, unified `AdwPreferencesPage` sidebar (`AdwExpanderRow` per device), `AdwDialog` Target Finder, real `GtkPicture` preview, and Frame Review controls (`Follow Latest` switch, `Left`/`Right` navigation, `Good`/`Bad` triage, capture wait state) driven by live daemon JSON-RPC over `GSubprocess` | `zig build` + live launch self-check |
| LD-04 | Replace string-grep HIG script with real runtime geometry/HIG audit and virtual compositor screenshot gate | LD-03 | `scripts/eval_star_studio_hig.py` validates real rendered geometry (no clipped widgets, workspace area ratio >= 60%, zero GTK/Adw critical warnings, live daemon round-trip with real stretched preview PNG); `scripts/capture_starstudio_screenshots.sh` works under `kwin_wayland --virtual` or `xvfb-run` and updates `.artifacts/starstudio-screenshots/latest/` | `zig build test` + `zig build screenshots` + visual PNG review |
| LD-05 | Add real mount slew/center & StellarSolver plate-solve RPC actions in `starstudio-daemon` | LD-04 | `mount.slew`, `mount.center`, and `solver.solve` drive real INDI telescope/CCD simulators and vendored StellarSolver (`sep` + `astrometry.net` + Meeus J2000↔JNow precession) with live progress/diagnostics in the Libadwaita shell | daemon + UI integration test |
| LD-06 | Add sequence execution, guider RMS/drift telemetry, and non-destructive frame triage persistence | LD-05 | Multi-frame sequence capture updates frame history in real time with real SEP drift/HFR metrics, waiting states, clickable unseen pill, zoom OSD, and `session-triage.json` persistence | end-to-end simulator sequence test + screenshots |
| LD-07 | Retire dead Qt-mock scripts and align GTK4 UI accessibility check, AStyle, `Makefile`, and `README.md` | LD-06 | Legacy Qt-mock/Zig-prototype scripts removed; `check_ui_accessibility.py` validates GTK4 `<interface>` files; `run_astyle.sh --check` passes on all daemon C++ files; `README.md` and `Makefile` match `build.zig` | `zig build check` + `run_astyle.sh --check` + `zig build test` |

## Next Actionable Ticket

- All tickets (`LD-01`–`LD-07`) in this plan are complete. Future work should open a new sequential topic plan under `docs/specs/` (e.g., autofocus V-curve / polar alignment assistant / live sky map framing).

## Progress Log

| ID | Commit | Notes |
| --- | --- | --- |
| LD-01 | `38cff3e965` | Removed legacy Qt mock shell (`kstars/starstudio/`, `Tests/starstudio/`), old `starstudio-zig/` prototype, and broken `workspacesession` test drift; restored upstream Ekos UI tests and verified `-DFGSTARS_ENABLE_LEGACY_KSTARS_TESTS=ON` build. |
| LD-02 | `16899e30f4` | Implemented headless C++26 `starstudio-daemon` (`starstudio.ipc.v1`) with vendored CFITSIO/zlib FITS→STF PNG previewer, `OpenNGC.kscat` SQLite search, and real INDI TCP/XML simulator supervisor (`zig build test-daemon` 15/15 pass). |
| LD-03 | `96694d0204` | Implemented native Zig 0.17+ + GTK4/Libadwaita (`addTranslateC(<adwaita.h>)`, `GtkBuilder` `.ui`, GResource) shell wired live to `starstudio-daemon` over `GSubprocess` NDJSON with zero Qt/KDE linkage (`ldd` verified) and zero SafeAllocator leaks. |
| LD-04 | `872d8f1882` | Replaced string-grep HIG script with real live geometry/clipping/structured-GLib-warning/FITS-capture audit and `kwin_wayland --virtual` / `xvfb-run` screenshot gate (`zig build check`, `zig build test`, `zig build screenshots` 100/100 pass; PNGs visually verified). |
| LD-05 / LD-06 (daemon) | `26c83cbdf9` | Embedded vendored StellarSolver `sep` + `astrometry.net` C core (zero Qt/KDE) in `build.zig`; solved real `Kocab.fits` against index `5007` in 0.65 s (9.88" err, 250 SEP stars); added Meeus J2000↔JNow precession, closed-loop `mount.center`, `solver.solve`, multi-frame `sequence.*` with dither/settle waits, live SEP drift + `guiding.*` RMS telemetry, and non-destructive `session-triage.json` persistence (`zig build test-daemon` 28/28 pass); retired 28 dead Qt-mock/prototype scripts. |
| LD-05 / LD-06 (UI) | `463b146e66` | Wired `Go To`/`Center`/`Solve`, `Sequence` expander (`Start`/`Pause`/`Stop`, frame count, dither cadence), `Guiding` row, clickable `+N new` pill, triage tally, Loupe-style zoom/Fit OSD pill, keyboard shortcuts, and primary menu (`Shortcuts`/`About`) in native Libadwaita (`zig build test-ui` 100/100 pass across 5 live compositor PNGs, 471 widgets, 0 clipped, 0 GLib warnings). |
| LD-07 | HEAD | Extended `scripts/check_ui_accessibility.py` for GTK4 `<interface>` `.ui` files, wired it into `zig build check`, aligned `Makefile` and `README.md` with the native Libadwaita + C++26 daemon architecture, and verified AStyle clean. |
