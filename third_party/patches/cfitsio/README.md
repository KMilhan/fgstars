# CFITSIO local patches

Star Studio vendors CFITSIO 4.6.4 from the upstream HEASARC repository.

The source tree keeps small inline build-integration patches so the vendored
target can participate in the repository warnings-as-errors build:

- Fortran wrapper sources are removed from the CMake target because Star Studio
  does not use the Fortran API and the wrappers require a Fortran ABI selection
  that is not part of the C/C++ build.
- The vendored target defines the Linux little-endian byte-order macros used by
  the bundled decompressor and disables bzip2 support explicitly.
- `putcol.c` fixes a transposed `calloc` call reported by modern GCC.
- `histo.c` removes an unused local parser-status pointer.
- `drvrnet.c` keeps curl-only locals inside the `CFITSIO_HAVE_CURL` block so
  the repository can build CFITSIO with `USE_CURL=OFF` and `-Werror`.
