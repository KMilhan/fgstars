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
| `catalog.search` | `{ "query": string, "limit"?: int }` | `{ "items": CatalogEntry[] }` |
| `session.selectTarget` | `{ "name": string, "longName"?: string, "type"?: string, "raDeg": number, "decDeg": number, "magnitude"?: number }` | Updated `SessionState` |
| `mount.slew` | `{}` (uses selected target) or `{ "raDeg": number, "decDeg": number }` | Updated `SessionState` |
| `mount.setParked` | `{ "parked": bool }` | Updated `SessionState` |
| `capture.preview` | `{ "exposureSeconds": number, "gain"?: int }` | Updated `SessionState` (frame arrives asynchronously via `event.stateChanged`) |
| `capture.abort` | `{}` | Updated `SessionState` |
| `review.select` | `{ "index": int }` | Updated `SessionState` |
| `review.setFollowLatest` | `{ "followLatest": bool }` | Updated `SessionState` |
| `review.mark` | `{ "frameId": string, "triage": "good" \| "bad" \| "none" }` | Updated `SessionState` |

## Notifications (Daemon -> UI)

- `event.stateChanged`: full `SessionState` payload whenever device, mount,
  capture, or review state changes.
- `event.toast`: `{ "message": string, "priority": "normal" | "high" }` for
  proportional transient feedback (e.g. new frame arrived while reviewing
  history, or non-destructive triage mark updated).
