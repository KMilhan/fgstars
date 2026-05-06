# GSL Local Patch Notes

Star Studio vendors GNU Scientific Library 2.8 from the official release
archive at `https://ftp.gnu.org/gnu/gsl/gsl-2.8.tar.gz`.

The source under `third_party/gsl` is behaviorally unmodified. Star Studio
builds it through a parent CMake `ExternalProject` wrapper so the legacy KStars
and StellarSolver CMake code can keep consuming `GSL::gsl`, `GSL::gslcblas`,
`GSL_INCLUDE_DIRS`, and `GSL_LIBRARIES`.

The wrapper configures a static GSL build with warnings treated as errors and
exports only repository-owned include and archive paths to the rest of Star
Studio.

Do not add GSL behavior changes here without a focused focus-fitting,
statistics, FITS, or plate-solving regression test.
