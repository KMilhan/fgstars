# libnova Local Patch Notes

Star Studio vendors libnova `v0.16` from
`https://git.code.sf.net/p/libnova/libnova`.

The source under `third_party/libnova` carries small inline build-system
compatibility fixes so it can compile under this repository's warnings-as-errors
policy:

- generate a minimal `config.h` from the Star Studio CMake adapter
- keep C storage-class specifiers in warning-clean order
- add braces where old indentation was ambiguous
- use `fabsl` for long-double absolute-value checks
- mark the unimplemented ecliptic-precession parameters as intentionally unused
- guard `_GNU_SOURCE` against redefinition
- mark unused lunar coefficient tables as intentionally unused

Do not add behavior changes here without a focused libnova regression test.
