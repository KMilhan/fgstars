# Star Studio IPC Protocol (`starstudio.ipc.v1`)

Transport: Newline-delimited JSON-RPC 2.0 (NDJSON) over `stdin`/`stdout`
between `starstudio` (Zig + GTK4/Libadwaita UI) and `starstudio-daemon`
(headless C++26 engine).

## Requests (UI -> Daemon)

| Method | Params | Result |
| --- | --- | --- |
| `session.getState` | `{}` | Full `SessionState` snapshot |
| `devices.connect` | `{ "role"?: string }` | Updated `SessionState` |
| `devices.disconnect` | `{ "role"?: string }` | Updated `SessionState` |
| `devices.setCamera` | `{ "coolerEnabled"?: bool, "targetTempC"?: number, "gain"?: int }` | Updated `SessionState` |
| `devices.setFocuser` | `{ "position": int }` | Updated `SessionState` |
| `devices.setFilterWheel` | `{ "slot": int }` | Updated `SessionState` |
| `catalog.search` | `{ "query": string, "limit"?: int }` | `{ "items": CatalogEntry[] }` |
| `session.selectTarget` | `{ "name": string, "longName"?: string, "typeLabel"?: string, "raDeg": number, "decDeg": number, "magnitude"?: number }` | Updated `SessionState` |
| `mount.slew` | `{}` (uses selected target) or `{ "raDeg": number, "decDeg": number }` | Updated `SessionState` |
| `mount.center` | `{ "exposureSeconds"?: number, "toleranceArcsec"?: number, "raDeg"?: number, "decDeg"?: number }` | Updated `SessionState` (runs closed-loop slew → capture → plate solve → sync → recenter asynchronously) |
| `mount.setParked` | `{ "parked": bool }` | Updated `SessionState` |
| `solver.solve` | `{ "fitsPath"?: string, "raDeg"?: number, "decDeg"?: number }` | Updated `SessionState` (runs vendored SEP + Astrometry.net solver) |
| `capture.preview` | `{ "exposureSeconds": number, "gain"?: int }` | Updated `SessionState` (frame arrives asynchronously via `event.stateChanged`) |
| `capture.abort` | `{}` | Updated `SessionState` |
| `sequence.start` | `{ "frameCount": int, "exposureSeconds": number, "gain"?: int, "filterSlot"?: int, "ditherEvery"?: int }` | Updated `SessionState` (runs multi-frame capture + dither/settle waits asynchronously) |
| `sequence.pause` | `{}` | Updated `SessionState` |
| `sequence.resume` | `{}` | Updated `SessionState` |
| `sequence.stop` | `{}` | Updated `SessionState` |
| `guiding.start` | `{}` | Updated `SessionState` |
| `guiding.stop` | `{}` | Updated `SessionState` |
| `review.select` | `{ "index": int }` | Updated `SessionState` |
| `review.setFollowLatest` | `{ "followLatest": bool }` | Updated `SessionState` |
| `review.mark` | `{ "frameId": string, "triage": "good" \| "bad" \| "none" }` | Updated `SessionState` (persisted non-destructively to `session-triage.json`) |

## Notifications (Daemon -> UI)

- `event.stateChanged`: full `SessionState` payload whenever device, mount,
  alignment/solver, capture, sequence, guiding, or review state changes.
- `event.toast`: `{ "message": string, "priority": "normal" | "high" }` for
  proportional transient feedback (e.g. new frame arrived while reviewing
  history, centering completed, or non-destructive triage mark updated).
