const std = @import("std");

const default_build_dir = ".zig-cache/cmake-debug";

pub fn build(b: *std.Build) void {
    const build_dir = b.option([]const u8, "build-dir", "CMake build directory used by the legacy backend") orelse default_build_dir;
    const build_type = b.option([]const u8, "build-type", "CMake build type") orelse "Debug";
    const generator = b.option([]const u8, "cmake-generator", "CMake generator") orelse "Ninja";
    const cmake_args = b.option([]const u8, "cmake-args", "Additional arguments passed to CMake configure") orelse "";
    const install_args = b.option([]const u8, "install-args", "Additional arguments passed to CMake install") orelse "";
    const ctest_args = b.option([]const u8, "ctest-args", "Additional arguments passed to CTest") orelse "";

    const configure_cmd = b.addSystemCommand(&.{
        "bash", "-lc",
        b.fmt(
            \\cmake -S . -B "{s}" -G"{s}" \
            \\  -DCMAKE_BUILD_TYPE="{s}" \
            \\  -DFIX_WARNINGS=ON \
            \\  -DBUILD_TESTING=ON \
            \\  {s}
        , .{ build_dir, generator, build_type, cmake_args }),
    });

    const cmake_build_cmd = b.addSystemCommand(&.{ "bash", "-lc", b.fmt(
        "cmake --build \"{s}\" --target starstudio -- -j\"$(nproc)\"",
        .{build_dir},
    ) });
    cmake_build_cmd.step.dependOn(&configure_cmd.step);

    const installed_binary = b.addInstallBinFile(b.path(b.fmt("{s}/bin/starstudio", .{build_dir})), "starstudio");
    installed_binary.step.dependOn(&cmake_build_cmd.step);
    b.getInstallStep().dependOn(&installed_binary.step);

    const installed_runtime_data = b.addInstallDirectory(.{
        .source_dir = b.path("kstars/data"),
        .install_dir = .prefix,
        .install_subdir = "share/kstars",
        .exclude_extensions = &.{ ".cmake", ".pl", ".py", ".sh" },
    });
    b.getInstallStep().dependOn(&installed_runtime_data.step);

    const qt_plugin_bundle_cmd = b.addSystemCommand(&.{ "bash", "tools/copy_starstudio_qt_plugins.sh", "zig-out/plugins" });
    qt_plugin_bundle_cmd.step.dependOn(&installed_binary.step);
    qt_plugin_bundle_cmd.step.dependOn(&installed_runtime_data.step);

    const configure_step = b.step("configure", "Configure the legacy CMake backend");
    configure_step.dependOn(&configure_cmd.step);

    const build_step = b.step("starstudio", "Build Star Studio and place the executable in zig-out/bin");
    build_step.dependOn(&installed_binary.step);
    build_step.dependOn(&installed_runtime_data.step);
    build_step.dependOn(&qt_plugin_bundle_cmd.step);
    b.default_step = build_step;

    const install_cmd = b.addSystemCommand(&.{ "bash", "-lc", b.fmt(
        "cmake --install \"{s}\" {s}",
        .{ build_dir, install_args },
    ) });
    install_cmd.step.dependOn(&cmake_build_cmd.step);
    const legacy_install_step = b.step("legacy-install", "Run the legacy CMake install backend");
    legacy_install_step.dependOn(&install_cmd.step);

    const run_cmd = b.addSystemCommand(&.{ "bash", "-lc", b.fmt("QT_PLUGIN_PATH=\"zig-out/plugins${{QT_PLUGIN_PATH:+:${{QT_PLUGIN_PATH}}}}\" \"{s}/starstudio\"", .{b.exe_dir}) });
    run_cmd.step.dependOn(&installed_binary.step);
    run_cmd.step.dependOn(&installed_runtime_data.step);
    run_cmd.step.dependOn(&qt_plugin_bundle_cmd.step);
    if (b.args) |args| {
        run_cmd.addArgs(args);
    }
    const run_step = b.step("run", "Run Star Studio from the Zig install prefix");
    run_step.dependOn(&run_cmd.step);

    const test_cmd = b.addSystemCommand(&.{ "bash", "-lc", b.fmt(
        "ctest --test-dir \"{s}\" --output-on-failure {s}",
        .{ build_dir, ctest_args },
    ) });
    test_cmd.step.dependOn(&cmake_build_cmd.step);
    const test_step = b.step("test", "Run CTest through the legacy backend");
    test_step.dependOn(&test_cmd.step);

    const ui_cmd = b.addSystemCommand(&.{ "bash", "-lc", b.fmt(
        "BUILD_DIR=\"{s}\" scripts/eval_starstudio_acceptance.sh",
        .{build_dir},
    ) });
    ui_cmd.step.dependOn(&cmake_build_cmd.step);
    const ui_step = b.step("test-ui", "Run the non-headless Star Studio UI acceptance gate");
    ui_step.dependOn(&ui_cmd.step);

    const indi_runtime_cmd = b.addSystemCommand(&.{ "bash", "-lc", b.fmt(
        "cmake --build \"{s}\" --target kstars_indi_test_runtime -- -j\"$(nproc)\" && BUILD_DIR=\"{s}\" tools/eval_vendored_indi_runtime.sh",
        .{ build_dir, build_dir },
    ) });
    indi_runtime_cmd.step.dependOn(&configure_cmd.step);
    const indi_runtime_step = b.step("indi-runtime", "Build and verify the vendored INDI simulator runtime");
    indi_runtime_step.dependOn(&indi_runtime_cmd.step);

    const dependency_surface_cmd = b.addSystemCommand(&.{ "bash", "-lc", b.fmt(
        "BUILD_DIR=\"{s}\" tools/eval_vendored_dependency_surface.sh",
        .{build_dir},
    ) });
    dependency_surface_cmd.step.dependOn(&configure_cmd.step);

    const astro_deps_cmd = b.addSystemCommand(&.{ "bash", "-lc", b.fmt(
        "cmake --build \"{s}\" --target kstars_vendored_erfa kstars_vendored_nova kstars_vendored_cfitsio kstars_vendored_wcslib kstars_vendored_libxisf kstars_vendored_libraw kstars_vendored_gsl kstars_vendored_stellarsolver kstars_vendored_opencv -- -j\"$(nproc)\" && BUILD_DIR=\"{s}\" tools/eval_vendored_dependency_surface.sh",
        .{ build_dir, build_dir },
    ) });
    astro_deps_cmd.step.dependOn(&configure_cmd.step);
    const astro_deps_step = b.step("astro-deps", "Build and verify vendored astronomy/image dependency inputs");
    astro_deps_step.dependOn(&astro_deps_cmd.step);

    const format_step = b.step("format", "Format C++ sources with the repository AStyle config");
    format_step.dependOn(&b.addSystemCommand(&.{ "bash", "tools/run_astyle.sh" }).step);

    const format_check_step = b.step("format-check", "Check formatting without modifying files");
    format_check_step.dependOn(&b.addSystemCommand(&.{ "bash", "tools/run_astyle.sh", "--check" }).step);

    const qt_source_manifest_cmd = b.addSystemCommand(&.{ "bash", "tools/eval_qt_source_manifest.sh" });
    const qt_source_manifest_step = b.step("qt-source-manifest", "Verify pinned Qt source archive records");
    qt_source_manifest_step.dependOn(&qt_source_manifest_cmd.step);
    const qt_archive_cache_step = b.step("qt-archive-cache", "Verify repository-owned Qt source archives and checksums");
    qt_archive_cache_step.dependOn(&qt_source_manifest_cmd.step);
    const qt_source_tree_cmd = b.addSystemCommand(&.{ "bash", "tools/extract_starstudio_qt_sources.sh", ".zig-cache/qt-src" });
    qt_source_tree_cmd.step.dependOn(&qt_source_manifest_cmd.step);
    const qt_source_tree_step = b.step("qt-source-tree", "Extract repository-owned Qt source archives into the Zig cache");
    qt_source_tree_step.dependOn(&qt_source_tree_cmd.step);
    const qt_prefix_cmd = b.addSystemCommand(&.{ "bash", "tools/build_starstudio_qt_prefix.sh", ".zig-cache/qt-build", ".zig-cache/qt-prefix", ".zig-cache/qt-src" });
    qt_prefix_cmd.step.dependOn(&qt_source_tree_cmd.step);
    const qt_prefix_step = b.step("qt-prefix", "Build an opt-in Qt prefix from repository-owned source archives");
    qt_prefix_step.dependOn(&qt_prefix_cmd.step);
    const qt_prefix_plugin_copy_cmd = b.addSystemCommand(&.{
        "bash", "-lc",
        "QT_PLUGIN_SOURCE_DIR=\".zig-cache/qt-prefix/plugins\" tools/copy_starstudio_qt_plugins.sh zig-out/plugins",
    });
    qt_prefix_plugin_copy_cmd.step.dependOn(&qt_prefix_cmd.step);
    const qt_prefix_smoke_cmd = b.addSystemCommand(&.{ "bash", "tools/eval_starstudio_qt_prefix_smoke.sh", ".zig-cache/qt-prefix", ".zig-cache/starstudio-qt-prefix-smoke" });
    qt_prefix_smoke_cmd.step.dependOn(&qt_prefix_cmd.step);
    const qt_prefix_smoke_step = b.step("qt-prefix-smoke", "Build and run Star Studio product code against the repository-owned Qt prefix");
    qt_prefix_smoke_step.dependOn(&qt_prefix_smoke_cmd.step);
    const qt_prefix_product_cmd = b.addSystemCommand(&.{
        "bash",
        "tools/build_starstudio_qt_prefix_product.sh",
        ".zig-cache/qt-prefix",
        ".zig-cache/starstudio-product",
        "zig-out/bin/starstudio",
    });
    qt_prefix_product_cmd.step.dependOn(&qt_prefix_cmd.step);
    qt_prefix_product_cmd.step.dependOn(&qt_prefix_plugin_copy_cmd.step);
    qt_prefix_product_cmd.step.dependOn(&installed_runtime_data.step);
    const qt_prefix_product_step = b.step("qt-prefix-product", "Build the Star Studio executable against the repository-owned Qt prefix");
    qt_prefix_product_step.dependOn(&qt_prefix_product_cmd.step);
    const qt_prefix_plugin_bundle_cmd = b.addSystemCommand(&.{
        "bash", "-lc",
        "QT_PLUGIN_SOURCE_DIR=\".zig-cache/qt-prefix/plugins\" tools/eval_starstudio_qt_runtime_surface.sh --fail-on-missing-bundle",
    });
    qt_prefix_plugin_bundle_cmd.step.dependOn(&qt_prefix_product_cmd.step);
    const qt_prefix_runtime_bundle_step = b.step("qt-prefix-runtime-bundle", "Bundle Star Studio Qt plugins from the repository-owned Qt prefix");
    qt_prefix_runtime_bundle_step.dependOn(&qt_prefix_plugin_bundle_cmd.step);

    const check_step = b.step("check", "Run lightweight repository validation checks");
    check_step.dependOn(&b.addSystemCommand(&.{ "git", "diff", "--check" }).step);
    check_step.dependOn(&dependency_surface_cmd.step);
    check_step.dependOn(&qt_source_manifest_cmd.step);
    check_step.dependOn(&b.addSystemCommand(&.{ "bash", "scripts/eval_ci_topology.sh" }).step);
    check_step.dependOn(&b.addSystemCommand(&.{ "bash", "tools/eval_qt6_only.sh" }).step);
    check_step.dependOn(&b.addSystemCommand(&.{
        "bash", "-lc",
        \\PYTHONDONTWRITEBYTECODE=1 python3 -m py_compile \
        \\  scripts/ci_matrix.py \
        \\  scripts/ci_merge_junit.py \
        \\  scripts/eval_star_studio_hig.py \
        \\  scripts/check_ui_accessibility.py
    }).step);

    const native_scout_step = b.step("native-scout", "Report the Qt/KDE generated-code boundary for a native Zig Star Studio build");
    native_scout_step.dependOn(&b.addSystemCommand(&.{ "bash", "scripts/eval_zig_native_scout.sh" }).step);

    const runtime_contract_cmd = b.addSystemCommand(&.{ "bash", "tools/eval_starstudio_runtime_contract.sh" });
    runtime_contract_cmd.step.dependOn(&installed_binary.step);
    runtime_contract_cmd.step.dependOn(&installed_runtime_data.step);
    const runtime_contract_step = b.step("runtime-contract", "Verify the current Star Studio runtime contract baseline");
    runtime_contract_step.dependOn(&runtime_contract_cmd.step);

    const qt_runtime_surface_cmd = b.addSystemCommand(&.{ "bash", "tools/eval_starstudio_qt_runtime_surface.sh" });
    qt_runtime_surface_cmd.step.dependOn(&installed_binary.step);
    qt_runtime_surface_cmd.step.dependOn(&installed_runtime_data.step);
    const qt_runtime_surface_step = b.step("qt-runtime-surface", "Report the current Star Studio Qt runtime and plugin surface");
    qt_runtime_surface_step.dependOn(&qt_runtime_surface_cmd.step);

    const qt_runtime_bundle_cmd = b.addSystemCommand(&.{ "bash", "tools/eval_starstudio_qt_runtime_surface.sh", "--fail-on-missing-bundle" });
    qt_runtime_bundle_cmd.step.dependOn(&qt_plugin_bundle_cmd.step);
    const qt_runtime_bundle_step = b.step("qt-runtime-bundle", "Verify the bundled Star Studio Qt runtime plugins");
    qt_runtime_bundle_step.dependOn(&qt_runtime_bundle_cmd.step);

    const kde_free_step = b.step("check-kde-free", "Fail if the current Star Studio target surface uses KDE Frameworks");
    kde_free_step.dependOn(&b.addSystemCommand(&.{ "bash", "tools/eval_kde_free_studio.sh", "--fail-on-violation" }).step);

    const clean_step = b.step("clean", "Remove Zig and CMake build outputs");
    clean_step.dependOn(&b.addSystemCommand(&.{ "bash", "-lc", b.fmt(
        "rm -rf \"{s}\" .zig-cache zig-out",
        .{build_dir},
    ) }).step);
}
