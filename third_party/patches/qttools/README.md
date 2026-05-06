# QtTools Local Patch Notes

Star Studio pins QtTools 6.11.0 from the official Qt submodule archive:
`https://download.qt.io/archive/qt/6.11/6.11.0/submodules/qttools-everywhere-src-6.11.0.tar.xz`.

No QtTools source is imported or patched in this SSB-10B slice. The manifest
entry records the tool source input for the later repository-owned Qt build and
translation/tooling boundary.

Do not add QtTools behavior changes here without a focused generated-code,
translation, or developer-tooling regression test.
