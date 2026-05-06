# Codex Goal: Self-Sufficient Star Studio Build

Use this document as the `/goal` prompt for a super-long-running Codex task.
The authoritative execution plan is
`docs/specs/star-studio-self-sufficient-build-plan.md`.

## Goal Prompt

```text
/goal Make Star Studio self-sufficient according to
docs/specs/star-studio-self-sufficient-build-plan.md.

Carry this as a super-long-running agentic implementation task, not as a
one-turn analysis. Work ticket by ticket from the plan, split large tickets
into verifiable slices when needed, keep the product runnable after each
completed slice, and update the plan as the code reveals better next steps.

The final target is a fresh-checkout build where `zig build` produces a
portable Star Studio runtime under `zig-out/`, with `zig-out/bin/starstudio`
launching without KDE Frameworks, missing KStars data dialogs, system INDI
runtime requirements, or system Qt plugin assumptions. Qt remains the UI
toolkit, but Qt source inputs and runtime plugins must become repository-owned
before the goal is complete.

Do not mark this goal complete until every completion-checklist item below is
proven by local gates and the final commit is pushed to `origin/master`.
```

## Operating Rules

- Treat `docs/specs/star-studio-self-sufficient-build-plan.md` as the issue
  tracker and implementation order.
- Keep working directly on `master` unless the user asks for a different branch
  workflow.
- Prefer small commits that complete one ticket or one clear slice of a ticket.
- Commit messages must use gitmoji prefixes.
- Push completed commits to `origin/master`.
- Do not weaken warnings-as-errors, C++26, Qt6-only validation, or non-headless
  UI testing to make progress.
- Preserve the legacy KStars/KDE build only as an explicit legacy path while
  Star Studio becomes independent.
- Do not add broad compatibility layers unless a plan ticket explicitly needs
  a temporary adapter and the adapter has a deletion path.

## Required Work Loop

For each ticket or slice:

1. Read the current plan section and the surrounding code before editing.
2. Reconfirm the current dependency/link/runtime boundary with local evidence.
3. Update the plan first if the next action, dependency, gate, or acceptance
   criteria no longer matches the code.
4. Make the smallest implementation change that advances the ticket.
5. Run the ticket gate and the repository-level lightweight gate.
6. Update the plan progress log when a ticket lands.
7. Commit and push the completed change.
8. Leave the next actionable ticket clear in the plan before stopping.

## Resume Protocol

When the task resumes after interruption or compaction:

1. Read `git status --short --branch`.
2. Read the current ticket in
   `docs/specs/star-studio-self-sufficient-build-plan.md`.
3. Check the latest progress-log row and the latest pushed commit.
4. Verify any dirty or unpushed slice before extending it.
5. Continue from the next incomplete ticket or slice instead of restarting the
   plan.

## Milestone Order

1. **Baseline and measurement:** finish SSB-00 and SSB-01 so the current
   runtime contract and KDE-free violations are measurable.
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
8. **Portable bundle:** complete SSB-12 so copied `zig-out/` runs on the
   supported Linux targets without KDE Frameworks or external runtime data.

## Gates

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
ldd zig-out/bin/starstudio
```

Use non-headless UI execution. Do not replace UI gates with headless-only
results.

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

## Completion Checklist

The `/goal` is complete only when:

- `zig build` succeeds from a clean checkout without system KDE Frameworks
- `zig build check-kde-free` fails on any KDE include or `KF6::` link in the
  Star Studio target
- `zig build test-ui` passes with non-headless UI execution
- `zig build release` produces the portable `zig-out/` layout
- `zig-out/bin/starstudio` launches without missing data, plugin, or driver
  dialogs
- `ldd zig-out/bin/starstudio` shows no KDE Frameworks
- required INDI runtime and simulator sources are repository-owned
- required astronomy, image, and Qt source inputs are repository-owned
- Star Studio-visible settings, dialogs, notifications, translations, file IO,
  and network IO are Qt/Star-Studio-owned rather than KDE-owned
- the plan progress log records the completed tickets and final commit
