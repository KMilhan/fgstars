Use $(nproc) when compiling
Run UI tests non-headless mode, as headless mode is currently unstable
For Star Studio UI/UX work, use docs/specs/star-studio-gnome-hig-philosophy.md as the product design source of truth and docs/specs/star-studio-implementation-blueprint.md as the implementation-order source of truth
For Star Studio visual review during development, run `zig build screenshots`; inspect `.artifacts/starstudio-screenshots/latest` for the newest product shell, main shell, device-detail, and simulator PNG captures
Use topic plan documents under `docs/specs/` as the repository's issue-tracker replacement for multi-step work; before starting a broad theme, create or update a sequential `*-plan.md` with ticket-style IDs, dependencies, acceptance criteria, gates, and a progress log
When executing a documented plan, update the plan's progress log as commits land instead of relying on external issue comments
When a documented plan changes while you work, update that plan in the same change: add newly discovered next tasks, delete tasks that are no longer needed, revise dependencies and gates that no longer match the code, and keep the next actionable ticket clear before ending the turn
Use `zig build` as the primary developer build entry point; CMake is the legacy backend for Qt/KDE generated code and should stay behind Zig or Make compatibility targets unless a task explicitly requires direct CMake inspection
For self-sufficient Star Studio build work, keep `zig build clean-kde-free-build` as the clean-checkout proof and run it only inside a host or container without system `libKF6`/`libKF5`
Treat all compiler warnings as errors
When C++26 and Qt6 expose a compiler warning in touched code, fix the code or the type/include boundary that caused it; do not add broad warning suppressions or downgrade the language standard
For this repository, all commits must use gitmoji prefixes regardless of upstream conventions
For this repository, work directly on master by default and push completed changes to origin/master immediately unless the user explicitly asks for a different branch workflow
Prefer C++26 language and standard library features in new or touched C++ code whenever they materially reduce code size, state duplication, or incidental complexity
Prefer standard library value and math types such as std::complex, std::optional, std::expected, std::span, ranges, and related modern declarations over handwritten helper structs or verbose legacy patterns when they make the code shorter and clearer
Use newer C++26 declarations and initialization forms aggressively when they improve readability, but do not force them where they would obscure intent or fight Qt/KDE APIs
