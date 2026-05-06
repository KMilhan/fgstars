# QtBase Local Patch Notes

Star Studio pins QtBase 6.11.0 from the official Qt submodule archive:
`https://download.qt.io/archive/qt/6.11/6.11.0/submodules/qtbase-everywhere-src-6.11.0.tar.xz`.

Local patches are applied by `tools/extract_starstudio_qt_sources.sh` after the
official archive is unpacked:

- `0001-initialize-qdatetimeparser-zoneoffset.patch` initializes the local
  `zoneOffset` variable in `QDateTimeParser::scanString()`. GCC 16 reports the
  existing code as `-Wmaybe-uninitialized` under QtBase's own
  `-warnings-are-errors` build.

Do not add QtBase behavior changes here without a focused Star Studio shell,
settings, dialog, or plugin-loading regression test.
