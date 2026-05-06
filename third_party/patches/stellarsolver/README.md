# StellarSolver Local Patch Notes

Star Studio vendors StellarSolver 2.7 from
`https://github.com/rlancaste/stellarsolver.git`.

The source under `third_party/stellarsolver` carries small inline build-system
and warning-policy patches so it can build as a repository-owned static target:

- honor parent CMake option values with `CMP0077`;
- raise the embedded CMake compatibility floor to avoid legacy-policy
  deprecation warnings in the parent build;
- build a static `stellarsolver` target when embedded with
  `BUILD_SHARED_LIBS=OFF`;
- place the generated version header under `stellarsolver/version.h` so it does
  not collide with KStars' generated `version.h`;
- expose build-tree include directories through an export-safe system include
  boundary;
- use the bundled astrometry qsort fallback on Linux because the imported
  qsort feature-test source no longer contains qsort test entry points;
- avoid declaring or macro-mapping system `qsort_r` while the bundled fallback
  is active;
- check `QFile::open()` before writing the local astrometry cancel file;
- compile the vendored target with `-Werror`, target-local legacy C warning
  exceptions, and target-local C++ exceptions because upstream catches
  `std::bad_alloc`.
- report the forced Qt 6 mode as a status line instead of an upstream warning.

Do not add solver behavior changes here without a focused solver or FITS
regression test.
