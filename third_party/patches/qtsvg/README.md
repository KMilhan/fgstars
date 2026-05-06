# QtSvg Local Patch Notes

Star Studio pins QtSvg 6.11.0 from the official Qt submodule archive:
`https://download.qt.io/archive/qt/6.11/6.11.0/submodules/qtsvg-everywhere-src-6.11.0.tar.xz`.

QtSvg is built into the repository-owned Qt prefix after QtBase. No local patch
is currently required for the 6.11.0 module. The manifest entry stays separate
because Star Studio needs SVG image and icon plugins before it can stop relying
on host Qt plugins.

Do not add QtSvg behavior changes here without a focused icon, symbolic asset,
or image-loading regression test.
