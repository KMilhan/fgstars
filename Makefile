# SPDX-FileCopyrightText: 2026 Star Studio contributors
# SPDX-License-Identifier: AGPL-3.0-or-later

BUILD_DIR ?= .zig-cache/cmake-debug
BUILD_TYPE ?= Debug
CMAKE_GENERATOR ?= Ninja
CMAKE_ARGS ?=
CTEST_ARGS ?=
ZIG ?= zig
ZIG_ARGS ?=
ZIG_LEGACY_ARGS ?= -Dbuild-dir="$(BUILD_DIR)" -Dbuild-type="$(BUILD_TYPE)" -Dcmake-generator="$(CMAKE_GENERATOR)" -Dcmake-args="$(CMAKE_ARGS)" -Dctest-args="$(CTEST_ARGS)"

.PHONY: help deps build install run test test-daemon test-ui screenshots indi-runtime configure test-legacy format format-check check clean

help:
	@printf '%s\n' 'Star Studio developer targets:'
	@printf '%s\n' '  make build         Build native Libadwaita starstudio shell and C++26 daemon'
	@printf '%s\n' '  make run           Run starstudio from zig-out/bin'
	@printf '%s\n' '  make test          Run daemon and live UI acceptance tests'
	@printf '%s\n' '  make test-daemon   Run headless C++26 daemon unit and INDI integration tests'
	@printf '%s\n' '  make test-ui       Run live virtual-compositor geometry and HIG acceptance gate'
	@printf '%s\n' '  make screenshots   Capture Libadwaita development screenshots'
	@printf '%s\n' '  make indi-runtime  Build the vendored INDI simulator runtime'
	@printf '%s\n' '  make format        Format C++ sources with repository AStyle config'
	@printf '%s\n' '  make format-check  Check C++ formatting without modifying files'
	@printf '%s\n' '  make check         Run repository validation, CI topology, and accessibility checks'
	@printf '%s\n' '  make configure     Configure the legacy KStars CMake backend'
	@printf '%s\n' '  make test-legacy   Run the opt-in upstream-tracked KStars CTest suite'
	@printf '%s\n' '  make clean         Remove Zig and CMake build outputs'

deps:
	bash scripts/ci_prepare_build_deps.sh

build:
	$(ZIG) build starstudio $(ZIG_ARGS)

install:
	$(ZIG) build install $(ZIG_ARGS)

run:
	$(ZIG) build run $(ZIG_ARGS)

test:
	$(ZIG) build test $(ZIG_ARGS)

test-daemon:
	$(ZIG) build test-daemon $(ZIG_ARGS)

test-ui:
	$(ZIG) build test-ui $(ZIG_ARGS)

screenshots:
	$(ZIG) build screenshots $(ZIG_ARGS)

indi-runtime:
	$(ZIG) build indi-runtime $(ZIG_LEGACY_ARGS)

configure:
	$(ZIG) build configure $(ZIG_LEGACY_ARGS)

test-legacy:
	$(ZIG) build test-legacy $(ZIG_LEGACY_ARGS)

format:
	$(ZIG) build format

format-check:
	$(ZIG) build format-check

check:
	$(ZIG) build check

clean:
	$(ZIG) build clean $(ZIG_LEGACY_ARGS)
