# Codex Goal: Self-Sufficient Star Studio Build

Use this document as the copy-paste `/goal` prompt for turning the
self-sufficient Star Studio build effort into one super-long-running Codex
task. The authoritative ticket tracker remains
`docs/specs/star-studio-self-sufficient-build-plan.md`.

## Goal Prompt

```text
/goal Make Star Studio self-sufficient according to
docs/specs/star-studio-self-sufficient-build-plan.md.

Carry this as a super-long-running agentic implementation task. Do not treat it
as a one-turn analysis, a roadmap answer, or a packaging-only pass. Work from
the plan ticket by ticket, split oversized tickets into verifiable slices,
update the plan when code evidence changes the next step, and keep the product
runnable after every landed slice.

The final target is a fresh-checkout build where `zig build` produces a
portable Star Studio runtime under `zig-out/`, with `zig-out/bin/starstudio`
launching without KDE Frameworks, missing KStars data dialogs, system INDI
runtime requirements, or system Qt plugin assumptions. Qt remains the UI
toolkit, but Qt source inputs and runtime plugins must become repository-owned
before the goal is complete.

Do not mark this goal complete until every completion-checklist item in this
document is proven by local gates, the plan progress log names the final
completed ticket, and the final commit is pushed to `origin/master`.
```

## Mission Boundary

This goal is about making Star Studio self-sufficient as a product and build
artifact. It includes source ownership, runtime layout, product entry point,
KDE removal, simulator/runtime ownership, and verification.

It is not complete merely because:

- `starstudio` exists as a binary name
- CMake can build the legacy graph through Zig
- a local workstation has the right system packages installed
- `zig-out/bin/starstudio` runs only when `/usr/share/kstars`, KDE Frameworks,
  system INDI drivers, or host Qt plugins happen to be present
- a dependency is downloaded during configure without being tracked as a
  repository-owned input

## Operating Rules

- Treat `docs/specs/star-studio-self-sufficient-build-plan.md` as the issue
  tracker, ordering source, and progress log.
- Work directly on `master` unless the user asks for a different branch
  workflow.
- Prefer one small commit per ticket or clearly validated ticket slice.
- Use gitmoji prefixes in every commit message.
- Push completed commits to `origin/master`.
- Use `$(nproc)` when compiling.
- Keep warnings as errors.
- Prefer C++26 over Qt6 in new or touched product code when it improves
  readability without fighting Qt APIs.
- Run UI tests non-headless when UI behavior changes.
- Preserve the legacy KStars/KDE build only as an explicit legacy path while
  Star Studio becomes independent.
- Avoid broad compatibility layers. If a temporary adapter is needed, record
  its deletion path in the plan.

## Agent Loop

Run this loop for every ticket or slice:

1. Read the active plan section and adjacent code before editing.
2. Reconfirm the dependency, link, runtime-data, and UI-test boundary with
   local evidence.
3. Update the plan first if the next action, dependency, gate, or acceptance
   criteria no longer matches the code.
4. Make the smallest implementation change that advances the ticket.
5. Run the ticket gate and the repository-level lightweight gate.
6. Fix first-shot failures instead of accepting partial evidence.
7. Update the plan progress log when a ticket lands.
8. Commit only the completed slice.
9. Push the completed commit.
10. Leave the next actionable ticket clear in the plan before pausing.

## Subagent Strategy

Use subagents for independent, bounded work that can run in parallel with the
main implementation path. Keep ownership explicit and avoid overlapping write
sets.

Useful recurring roles:

- **Dependency scout:** inspect one dependency's upstream source, license,
  current system resolution, and vendoring risks.
- **Link auditor:** check CMake/Zig target surfaces, `ldd`, generated build
  files, and accidental system library resolution.
- **UI verifier:** run or inspect non-headless Star Studio gates and report
  GNOME HIG regressions.
- **Plan auditor:** compare the current code state with the plan and identify
  stale tickets, missing gates, or unclear stop conditions.

Do not delegate the immediate blocking fix if the main task cannot move until
that answer returns. Do delegate side investigations while continuing local
work on non-overlapping files.

## Resume Protocol

When the goal resumes after interruption, compaction, reboot, or a user status
request:

1. Read `git status --short --branch`.
2. Read the active ticket in
   `docs/specs/star-studio-self-sufficient-build-plan.md`.
3. Check the latest progress-log row and the latest pushed commit.
4. Inspect dirty files before editing them.
5. Verify any dirty or unpushed slice before extending it.
6. Continue from the next incomplete ticket or slice instead of restarting the
   plan.

If dirty files are unrelated to the current slice, leave them untouched. If
they affect the current slice, work with them instead of reverting them.

## Milestone Order

1. **Baseline and measurement:** finish SSB-00 and SSB-01 so runtime and
   KDE-free violations are measurable.
2. **First Star Studio boundary:** finish SSB-02 and SSB-02A so `starstudio`
   stops being a rebranded `KStarsLib` executable.
3. **KDE surface removal:** complete SSB-03 through SSB-06 only for code
   reachable from the Star Studio target.
4. **Core split:** complete SSB-07 and remove temporary adapters introduced
   during the first product-boundary extraction.
5. **Repository-owned runtime:** complete SSB-08 and SSB-09 for INDI,
   simulators, astronomy libraries, and image-processing dependencies.
6. **Repository-owned Qt:** complete SSB-10 with the minimal Qt modules and
   plugins required by Star Studio.
7. **Zig-owned product graph:** complete SSB-11 so Zig owns the default
   product graph instead of wrapping CMake target discovery.
8. **Portable bundle:** complete SSB-12 so copied `zig-out/` runs on supported
   Linux targets without KDE Frameworks or external runtime data.

## Default Gates

Run these after every completed ticket unless the plan names a stricter gate:

```bash
zig build
zig build check
zig build native-scout
```

Run this for user-facing shell, device, image-workspace, runtime-data, or
bundle changes:

```bash
zig build test-ui
```

Run these when the relevant steps exist:

```bash
zig build check-kde-free
zig build release
zig build completion-evidence
zig build clean-kde-free-build
ldd zig-out/bin/starstudio
```

Use non-headless UI execution. Do not replace UI gates with headless-only
results.

## Evidence Requirements

Each landed ticket should leave evidence in one or more of these forms:

- updated plan progress-log row
- committed verifier or regression test
- `zig build` or target-specific gate output summarized in the final response
- `ldd` or build-system evidence proving a removed runtime dependency
- launch-smoke evidence proving no missing-data or KStars-branded setup dialog
- screenshot or non-headless UI result when the user-facing surface changed

For code changes, explain the changed code line by line in the completion
message when practical. For large mechanical dependency imports, explain the
integration code and any local patches line by line instead of enumerating
every imported upstream file.

## Tracking Requirements

Keep the plan document current while working:

- add newly discovered required tasks
- delete tasks that are no longer needed
- split tickets that become too large to validate clearly
- revise dependencies when the code shows a safer order
- revise gates when a gate no longer proves the user journey
- append progress-log rows when commits land
- record stop-condition decisions in the plan before pausing

## Stop Conditions

Pause and update the plan before continuing if:

- a ticket appears to require weakening warnings-as-errors or language/runtime
  validation
- a change makes Star Studio require a system KDE Framework again
- a vendored dependency makes default builds impractically slow without cache or
  artifact strategy
- a license obligation changes distribution requirements
- a UI gate stops representing the Star Studio user journey
- a temporary adapter starts becoming a permanent compatibility layer
- `zig build` can no longer produce a runnable `zig-out/bin/starstudio`
- the active checkout has unrelated dirty changes that would make an atomic
  commit ambiguous

## Completion Checklist

Durable per-task verification items live in
[`Star Studio Stable Verification Checklist`](star-studio-stable-verification-checklist.md).
Keep that checklist current while completing this goal; this section remains
the final whole-goal completion bar.

The `/goal` is complete only when:

- `zig build` succeeds from a clean checkout without system KDE Frameworks
- `zig build clean-kde-free-build` passes inside a host or container where
  `ldconfig -p` reports no `libKF6` or `libKF5` libraries
- `zig build check-kde-free` fails on any KDE include or `KF6::` link in the
  Star Studio target
- `zig build test-ui` passes with non-headless UI execution
- `zig build release` produces the portable `zig-out/` layout
- `zig build completion-evidence` passes the final release, KDE-free,
  native-scout, check, non-headless UI, `ldd`, and launch-smoke evidence gate
- `zig-out/bin/starstudio` launches without missing data, plugin, or driver
  dialogs
- `ldd zig-out/bin/starstudio` shows no KDE Frameworks
- required INDI runtime and simulator sources are repository-owned
- required astronomy, image, and Qt source inputs are repository-owned
- Star Studio-visible settings, dialogs, notifications, translations, file IO,
  and network IO are Qt/Star-Studio-owned rather than KDE-owned
- the default Zig product graph no longer depends on the legacy full
  KStars/KDE product target
- the plan progress log records the completed tickets and final commit
- the final state has been pushed to `origin/master`
