Star Studio local LibXISF build adjustments:

- make Zstandard support an explicit option so vendored builds do not
  accidentally link the host `libzstd`;
- make upstream tests opt in when LibXISF is embedded as a subdirectory.
