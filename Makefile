# SPDX-FileCopyrightText: 2026 Star Studio contributors
# SPDX-License-Identifier: AGPL-3.0-or-later

BUILD_DIR ?= .zig-cache/cmake-debug
BUILD_TYPE ?= Debug
CMAKE_GENERATOR ?= Ninja
CMAKE_ARGS ?=
INSTALL_ARGS ?=
CTEST_ARGS ?=
ZIG ?= zig
ZIG_ARGS ?=
ZIG_LEGACY_ARGS ?= -Dbuild-dir="$(BUILD_DIR)" -Dbuild-type="$(BUILD_TYPE)" -Dcmake-generator="$(CMAKE_GENERATOR)" -Dcmake-args="$(CMAKE_ARGS)" -Dinstall-args="$(INSTALL_ARGS)" -Dctest-args="$(CTEST_ARGS)"

.PHONY: help deps configure build install legacy-install run test test-ui screenshots release completion-evidence clean-kde-free-build format format-check check native-scout qt-runtime-bundle clean

help:
	@printf '%s\n' 'Star Studio developer targets:'
	@printf '%s\n' '  make deps          Install build dependencies for this distribution'
	@printf '%s\n' '  make configure     Configure the legacy CMake backend through Zig'
	@printf '%s\n' '  make build         Build the starstudio executable with Zig Compile'
	@printf '%s\n' '  make install       Copy the executable into the Zig install prefix'
	@printf '%s\n' '  make legacy-install Run the legacy CMake install backend'
	@printf '%s\n' '  make run           Run starstudio from the Zig install prefix'
	@printf '%s\n' '  make test          Run CTest from the build tree'
	@printf '%s\n' '  make test-ui       Run the Star Studio non-headless UI acceptance gate'
	@printf '%s\n' '  make screenshots   Capture Star Studio development screenshots'
	@printf '%s\n' '  make release       Build and verify the portable Star Studio bundle'
	@printf '%s\n' '  make completion-evidence Run the final Star Studio evidence gate'
	@printf '%s\n' '  make clean-kde-free-build Run the clean-checkout KDE-free build gate'
	@printf '%s\n' '  make format        Format C++ sources with the repository AStyle config'
	@printf '%s\n' '  make format-check  Check formatting without modifying files'
	@printf '%s\n' '  make check         Run lightweight repository validation checks'
	@printf '%s\n' '  make native-scout  Report the native Zig migration boundary'
	@printf '%s\n' '  make qt-runtime-bundle Verify the bundled Qt runtime plugins'
	@printf '%s\n' '  make clean         Remove Zig and CMake build outputs'

deps:
	bash scripts/ci_prepare_build_deps.sh

configure:
	$(ZIG) build configure $(ZIG_LEGACY_ARGS)

build:
	$(ZIG) build starstudio $(ZIG_ARGS)

install:
	$(ZIG) build install $(ZIG_ARGS)

legacy-install:
	$(ZIG) build legacy-install $(ZIG_LEGACY_ARGS)

run:
	$(ZIG) build run $(ZIG_ARGS)

test:
	$(ZIG) build test $(ZIG_LEGACY_ARGS)

test-ui:
	$(ZIG) build test-ui $(ZIG_LEGACY_ARGS)

screenshots:
	$(ZIG) build screenshots

release:
	$(ZIG) build release $(ZIG_ARGS)

completion-evidence:
	$(ZIG) build completion-evidence $(ZIG_LEGACY_ARGS)

clean-kde-free-build:
	$(ZIG) build clean-kde-free-build $(ZIG_LEGACY_ARGS)

format:
	$(ZIG) build format

format-check:
	$(ZIG) build format-check

check:
	$(ZIG) build check

native-scout:
	$(ZIG) build native-scout

qt-runtime-bundle:
	$(ZIG) build qt-runtime-bundle $(ZIG_ARGS)

clean:
	$(ZIG) build clean $(ZIG_LEGACY_ARGS)
