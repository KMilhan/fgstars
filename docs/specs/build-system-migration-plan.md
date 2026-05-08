# Build System Migration Plan

## Status

Deprecated.

This document used to describe a full CMake-to-Zig-native rewrite, including
moving `KStarsLib` and astronomy dependencies into Zig. That is no longer the
preferred direction.

The active plan is
[`Star Studio Upstream Boundary Plan`](star-studio-upstream-boundary-plan.md).
It keeps KStars and Ekos close to upstream while Star Studio moves into a
separate product surface.

## Why This Plan Is Retired

Replacing the entire KStars build system would make upstream tracking harder
before it improves the Star Studio user experience. The highest-risk UI
regressions come from product changes landing inside legacy KStars and Ekos
surfaces, not from CMake itself.

The build system should therefore support these boundaries:

- upstream-tracked KStars and Ekos code stays easy to compare and merge
- legacy KStars tests remain present for tracking, but leave the default Star
  Studio product gate
- Star Studio development happens in owned product code and opt-in experiments
- any `libqt6zig` work starts as a parallel shell, not as a replacement for the
  default release path

## Superseded Goals

The following goals are intentionally abandoned:

- rewrite `KStarsLib` in Zig
- migrate StellarSolver or astronomy dependencies to Zig
- remove CMake as a prerequisite for upstream-tracked KStars code
- replace `zig-out/bin/starstudio` with a `libqt6zig` binary before the product
  boundary is proven
- treat `moc` and `uic` removal as the primary milestone

## Remaining Useful Parts

`zig build` remains the primary developer entry point. It may continue to wrap
or orchestrate CMake where that is the least risky way to keep upstream code
buildable.

Future build work should be judged by whether it protects the Star Studio
product boundary and keeps upstream tracking cheap, not by whether it removes
CMake globally.
