Star Studio local LibRaw build adjustments:

- build the upstream `Makefile.dist` static library source set directly from
  CMake because the LibRaw tag does not ship a maintained CMake project;
- keep the legacy `LibRaw_FOUND`, `LibRaw_INCLUDE_DIR`, and `LibRaw_LIBRARIES`
  contract while resolving headers and objects from `third_party/libraw`;
- expose LibRaw headers as a system include for downstream KStars targets so
  upstream declaration-style warnings stay inside the third-party boundary;
- compile the vendored target with `-Werror` and target-local warning
  exceptions for upstream legacy table and decoder patterns;
- undefine the inherited `ZERO` macro before LibRaw's local helper macro is
  declared;
- make `libraw_memmgr::realloc` update the allocation tracker before C
  `realloc` may invalidate the old pointer, while restoring the old pointer on
  allocation failure;
- replace the TIFF date `sprintf` with size-bound `snprintf`;
- normalize indentation in the Sony preview TIFF branch so warning-as-error
  builds do not fail on misleading indentation.
