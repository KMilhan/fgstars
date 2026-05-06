# QtSvg Local Patch Notes

Star Studio pins QtSvg 6.11.0 from the official Qt submodule archive:
`https://download.qt.io/archive/qt/6.11/6.11.0/submodules/qtsvg-everywhere-src-6.11.0.tar.xz`.

No QtSvg source is imported or patched in this SSB-10B slice. The manifest
entry exists because the Star Studio bundle needs SVG image and icon support
before it can stop relying on host Qt plugins.

Do not add QtSvg behavior changes here without a focused icon, symbolic asset,
or image-loading regression test.
