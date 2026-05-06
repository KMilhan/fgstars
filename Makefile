# SPDX-FileCopyrightText: 2026 Star Studio contributors
# SPDX-License-Identifier: AGPL-3.0-or-later

BUILD_DIR ?= cmake-build-debug
BUILD_TYPE ?= Debug
CMAKE_GENERATOR ?= Ninja
CMAKE_ARGS ?=
INSTALL_ARGS ?=
CTEST_ARGS ?=
NPROC ?= $(shell nproc)

.PHONY: help deps configure build install run test test-ui format format-check check clean

help:
	@printf '%s\n' 'Star Studio developer targets:'
	@printf '%s\n' '  make deps          Install build dependencies for this distribution'
	@printf '%s\n' '  make configure     Configure the local CMake build tree'
	@printf '%s\n' '  make build         Build the starstudio executable'
	@printf '%s\n' '  make install       Install the configured build'
	@printf '%s\n' '  make run           Run starstudio from the build tree'
	@printf '%s\n' '  make test          Run CTest from the build tree'
	@printf '%s\n' '  make test-ui       Run the Star Studio non-headless UI acceptance gate'
	@printf '%s\n' '  make format        Format C++ sources with the repository AStyle config'
	@printf '%s\n' '  make format-check  Check formatting without modifying files'
	@printf '%s\n' '  make check         Run lightweight repository validation checks'
	@printf '%s\n' '  make clean         Remove the local build tree'

deps:
	bash scripts/ci_prepare_build_deps.sh

configure:
	cmake -S . -B "$(BUILD_DIR)" -G"$(CMAKE_GENERATOR)" \
		-DCMAKE_BUILD_TYPE="$(BUILD_TYPE)" \
		-DFIX_WARNINGS=ON \
		-DBUILD_TESTING=ON \
		$(CMAKE_ARGS)

build: configure
	cmake --build "$(BUILD_DIR)" --target starstudio -- -j"$(NPROC)"

install: build
	cmake --install "$(BUILD_DIR)" $(INSTALL_ARGS)

run: build
	"$(BUILD_DIR)/bin/starstudio"

test: build
	ctest --test-dir "$(BUILD_DIR)" --output-on-failure $(CTEST_ARGS)

test-ui: build
	BUILD_DIR="$(BUILD_DIR)" scripts/eval_starstudio_acceptance.sh

format:
	bash tools/run_astyle.sh

format-check:
	bash tools/run_astyle.sh --check

check:
	git diff --check
	bash scripts/eval_ci_topology.sh
	bash tools/eval_qt6_only.sh
	PYTHONDONTWRITEBYTECODE=1 python3 -m py_compile \
		scripts/ci_matrix.py \
		scripts/ci_merge_junit.py \
		scripts/eval_star_studio_hig.py \
		scripts/check_ui_accessibility.py

clean:
	cmake -E rm -rf "$(BUILD_DIR)"
