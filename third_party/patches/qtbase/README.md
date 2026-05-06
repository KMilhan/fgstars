# QtBase Local Patch Notes

Star Studio pins QtBase 6.11.0 from the official Qt submodule archive:
`https://download.qt.io/archive/qt/6.11/6.11.0/submodules/qtbase-everywhere-src-6.11.0.tar.xz`.

No QtBase source is imported or patched in this SSB-10B slice. The manifest
entry records the source input that SSB-10D will use when Star Studio starts
building Qt from repository-owned sources.

Do not add QtBase behavior changes here without a focused Star Studio shell,
settings, dialog, or plugin-loading regression test.
