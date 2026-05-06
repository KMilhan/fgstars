# QtWayland Local Patch Notes

Star Studio pins QtWayland 6.11.0 from the official Qt submodule archive:
`https://download.qt.io/archive/qt/6.11/6.11.0/submodules/qtwayland-everywhere-src-6.11.0.tar.xz`.

No QtWayland source is imported or patched in this SSB-10B slice. The manifest
entry keeps the GNOME Wayland runtime path explicit while the first portable
bundle still reports XCB as the strict product plugin.

Do not add QtWayland behavior changes here without a focused Wayland launch or
non-headless UI regression test.
