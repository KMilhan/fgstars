# OpenCV Local Patch Notes

Star Studio vendors OpenCV 4.13.0 from
`https://github.com/opencv/opencv.git`.

The source under `third_party/opencv` is behaviorally unmodified. Star Studio
carries build-system-only local patches:

- `cmake/OpenCVMinDepVersions.cmake` raises the minimum CMake policy baseline to
  3.10 so current CMake releases do not emit deprecation warnings.
- `CMakeLists.txt` sets CMP0146 and CMP0148 to `NEW` because Star Studio disables
  CUDA and Python bindings for the vendored OpenCV build.

Star Studio's parent CMake configures OpenCV as a repository-owned static module
set with non-free algorithms, apps, tests, examples, language bindings, and
broad codec or multimedia integrations disabled.

Do not add OpenCV behavior changes here without a focused FITS, debayer, focus,
or stacking regression test.
