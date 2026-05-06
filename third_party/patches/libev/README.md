# Star Studio libev Patches

The vendored libev source is built with compiler warnings treated as errors.

- `ev.c`: defines `ev_default_loop_ptr` without the public `EV_API_DECL`
  declaration macro so GCC 16 does not reject the definition as an initialized
  `extern` variable.
