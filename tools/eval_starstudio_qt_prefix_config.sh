#!/usr/bin/env bash
set -euo pipefail

summary=${1:-.zig-cache/qt-build/qtbase/config.summary}

printf 'qt_prefix_config_summary=%s\n' "$summary"

if [[ ! -f "$summary" ]]; then
    printf 'missing_qt_prefix_config_summary=%s\n' "$summary" >&2
    exit 1
fi

require_summary_line() {
    local key=$1
    local pattern=$2

    if ! grep -Eq "$pattern" "$summary"; then
        printf 'qt_prefix_config_regression=%s\n' "$key" >&2
        printf 'expected_pattern=%s\n' "$pattern" >&2
        exit 1
    fi

    printf 'qt_prefix_config_%s=ok\n' "$key"
}

require_summary_line zlib '^  Using system zlib \.+ no$'
require_summary_line doubleconversion '^    Using system DoubleConversion \.+ no$'
require_summary_line glib '^  GLib \.+ no$'
require_summary_line icu '^  ICU \.+ no$'
require_summary_line libb2 '^  Using system libb2 \.+ no$'
require_summary_line zstd '^  Zstandard support \.+ no$'
require_summary_line pcre2 '^    Using system PCRE2 \.+ no$'
require_summary_line freetype '^    Using system FreeType \.+ no$'
require_summary_line harfbuzz '^    Using system HarfBuzz \.+ no$'
require_summary_line libjpeg '^      Using system libjpeg \.+ no$'
require_summary_line libmd4c '^      Using system libmd4c \.+ no$'
require_summary_line libpng '^      Using system libpng \.+ no$'
require_summary_line sqlite '^    Using system provided SQLite \.+ no$'
require_summary_line gtk3 '^  GTK[+] \.+ no$'
require_summary_line cups '^  CUPS \.+ no$'
require_summary_line liburing '^  liburing \.+ no$'

printf 'qt_prefix_config_status=pass\n'
