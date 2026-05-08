const std = @import("std");

const default_build_dir = ".zig-cache/cmake-debug";

pub fn build(b: *std.Build) void {
    const target = b.standardTargetOptions(.{});
    const optimize = b.standardOptimizeOption(.{});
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

    const installed_runtime_data = b.addInstallDirectory(.{
        .source_dir = b.path("kstars/data"),
        .install_dir = .prefix,
        .install_subdir = "share/starstudio",
        .exclude_extensions = &.{ ".cmake", ".pl", ".py", ".sh" },
    });
    const installed_qt_conf = b.addInstallBinFile(b.path("tools/starstudio-qt.conf"), "qt.conf");
    b.getInstallStep().dependOn(&installed_runtime_data.step);

    const configure_step = b.step("configure", "Configure the legacy CMake backend");
    configure_step.dependOn(&configure_cmd.step);

    const install_cmd = b.addSystemCommand(&.{ "bash", "-lc", b.fmt(
        "cmake --install \"{s}\" {s}",
        .{ build_dir, install_args },
    ) });
    install_cmd.step.dependOn(&cmake_build_cmd.step);
    const legacy_install_step = b.step("legacy-install", "Run the legacy CMake install backend");
    legacy_install_step.dependOn(&install_cmd.step);

    const run_cmd = b.addSystemCommand(&.{ "bash", "-lc", b.fmt(
        "QT_PLUGIN_PATH=\"zig-out/plugins${{QT_PLUGIN_PATH:+:${{QT_PLUGIN_PATH}}}}\" " ++
            "LD_LIBRARY_PATH=\".zig-cache/qt-prefix/lib${{LD_LIBRARY_PATH:+:${{LD_LIBRARY_PATH}}}}\" " ++
            "\"{s}/starstudio\"",
        .{b.exe_dir},
    ) });
    run_cmd.step.dependOn(&installed_runtime_data.step);
    if (b.args) |args| {
        run_cmd.addArgs(args);
    }
    const run_step = b.step("run", "Run Star Studio from the Zig install prefix");
    run_step.dependOn(&run_cmd.step);

    const ui_cmd = b.addSystemCommand(&.{ "bash", "-lc", b.fmt(
        "BUILD_DIR=\"{s}\" scripts/eval_starstudio_acceptance.sh",
        .{build_dir},
    ) });
    const ui_step = b.step("test-ui", "Run the non-headless Star Studio UI acceptance gate");
    ui_step.dependOn(&ui_cmd.step);
    const test_step = b.step("test", "Run the default Star Studio product acceptance gate");
    test_step.dependOn(&ui_cmd.step);

    const screenshots_cmd = b.addSystemCommand(&.{ "bash", "scripts/capture_starstudio_screenshots.sh" });
    const screenshots_step = b.step("screenshots", "Capture Star Studio development screenshots");
    screenshots_step.dependOn(&screenshots_cmd.step);

    const indi_runtime_cmd = b.addSystemCommand(&.{ "bash", "tools/build_starstudio_indi_runtime.sh", build_dir });
    const indi_runtime_step = b.step("indi-runtime", "Build and verify the vendored INDI simulator runtime");
    indi_runtime_step.dependOn(&indi_runtime_cmd.step);
    const indi_runtime_bundle_cmd = b.addSystemCommand(&.{ "bash", "tools/copy_starstudio_indi_runtime.sh", ".zig-cache/cmake-debug/submodules/indi-runtime/install", "zig-out" });
    indi_runtime_bundle_cmd.step.dependOn(&indi_runtime_cmd.step);

    const dependency_surface_cmd = b.addSystemCommand(&.{ "bash", "-lc", b.fmt(
        "BUILD_DIR=\"{s}\" tools/eval_vendored_dependency_surface.sh",
        .{build_dir},
    ) });
    dependency_surface_cmd.step.dependOn(&configure_cmd.step);

    const astro_deps_cmd = b.addSystemCommand(&.{ "bash", "-lc", b.fmt(
        "cmake --build \"{s}\" --target kstars_vendored_eigen kstars_vendored_erfa kstars_vendored_nova kstars_vendored_cfitsio kstars_vendored_wcslib kstars_vendored_libxisf kstars_vendored_libraw kstars_vendored_gsl kstars_vendored_stellarsolver kstars_vendored_opencv kstars_vendored_fftw3 kstars_vendored_zlib -- -j\"$(nproc)\" && BUILD_DIR=\"{s}\" tools/eval_vendored_dependency_surface.sh",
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
    indi_runtime_cmd.step.dependOn(&qt_prefix_cmd.step);

    const legacy_test_build_cmd = b.addSystemCommand(&.{ "bash", "-lc", b.fmt(
        "cmake --build \"{s}\" -- -j\"$(nproc)\"",
        .{build_dir},
    ) });
    legacy_test_build_cmd.step.dependOn(&configure_cmd.step);
    legacy_test_build_cmd.step.dependOn(&qt_prefix_cmd.step);
    const legacy_test_cmd = b.addSystemCommand(&.{ "bash", "-lc", b.fmt(
        "ctest --test-dir \"{s}\" --output-on-failure {s}",
        .{ build_dir, ctest_args },
    ) });
    legacy_test_cmd.step.dependOn(&legacy_test_build_cmd.step);
    const legacy_test_step = b.step("test-legacy", "Run the opt-in upstream-tracked KStars CTest suite");
    legacy_test_step.dependOn(&legacy_test_cmd.step);

    const process_boundary_contract_build_cmd = b.addSystemCommand(&.{ "bash", "-lc", b.fmt(
        "cmake --build \"{s}\" --target test_starstudio_product -- -j\"$(nproc)\"",
        .{build_dir},
    ) });
    process_boundary_contract_build_cmd.step.dependOn(&configure_cmd.step);
    const process_boundary_contract_cmd = b.addSystemCommand(&.{ "bash", "-lc", b.fmt(
        "ctest --test-dir \"{s}\" --output-on-failure -R 'StarStudioProcessBoundaryContract'",
        .{build_dir},
    ) });
    process_boundary_contract_cmd.step.dependOn(&process_boundary_contract_build_cmd.step);
    const process_boundary_contract_step = b.step("process-boundary-contract", "Verify the Star Studio process-boundary state contract");
    process_boundary_contract_step.dependOn(&process_boundary_contract_cmd.step);

    const starstudio_zig_module = b.createModule(.{
        .root_source_file = b.path("starstudio-zig/main.zig"),
        .target = target,
        .optimize = optimize,
        .link_libc = true,
    });
    inline for (&.{ "gtk-4", "gio-2.0", "gobject-2.0", "glib-2.0" }) |gtk_library| {
        starstudio_zig_module.linkSystemLibrary(gtk_library, .{});
    }
    const starstudio_zig_exe = b.addExecutable(.{
        .name = "starstudio-zig",
        .root_module = starstudio_zig_module,
    });
    const install_starstudio_zig = b.addInstallArtifact(starstudio_zig_exe, .{
        .dest_sub_path = "starstudio-zig",
    });
    const starstudio_zig_skeleton_cmd = b.addSystemCommand(&.{
        "bash",
        "tools/eval_starstudio_zig_shell_skeleton.sh",
        "zig-out/bin/starstudio-zig",
        "zig-out/bin/starstudio",
    });
    starstudio_zig_skeleton_cmd.step.dependOn(&install_starstudio_zig.step);
    const starstudio_zig_boundary_cmd = b.addSystemCommand(&.{
        "bash",
        "tools/eval_starstudio_zig_boundary.sh",
        ".",
    });
    const starstudio_zig_step = b.step("starstudio-zig", "Build the opt-in Star Studio Zig shell");
    starstudio_zig_step.dependOn(&starstudio_zig_skeleton_cmd.step);
    starstudio_zig_step.dependOn(&starstudio_zig_boundary_cmd.step);
    const starstudio_zig_boundary_step = b.step("starstudio-zig-boundary", "Verify the opt-in Zig shell stays behind the process-boundary contract");
    starstudio_zig_boundary_step.dependOn(&starstudio_zig_boundary_cmd.step);
    const starstudio_zig_launch_cmd = b.addSystemCommand(&.{
        "bash",
        "tools/eval_starstudio_zig_shell_launch.sh",
        "zig-out/bin/starstudio-zig",
    });
    starstudio_zig_launch_cmd.step.dependOn(&install_starstudio_zig.step);
    const starstudio_zig_launch_step = b.step("starstudio-zig-launch-smoke", "Launch the opt-in Star Studio Zig shell briefly");
    starstudio_zig_launch_step.dependOn(&starstudio_zig_launch_cmd.step);
    const starstudio_zig_screenshots_cmd = b.addSystemCommand(&.{
        "bash",
        "tools/capture_starstudio_zig_screenshots.sh",
        "zig-out/bin/starstudio-zig",
    });
    starstudio_zig_screenshots_cmd.step.dependOn(&install_starstudio_zig.step);
    const starstudio_zig_screenshots_step = b.step("starstudio-zig-screenshots", "Capture opt-in Zig shell screenshots under a Zig-owned artifact root");
    starstudio_zig_screenshots_step.dependOn(&starstudio_zig_screenshots_cmd.step);
    const side_by_side_evidence_cmd = b.addSystemCommand(&.{
        "bash",
        "tools/capture_starstudio_side_by_side_evidence.sh",
        "zig-out/bin/starstudio-zig",
    });
    side_by_side_evidence_cmd.step.dependOn(&install_starstudio_zig.step);
    const side_by_side_evidence_step = b.step("starstudio-side-by-side-evidence", "Capture C++ and Zig Star Studio evidence with one review pointer");
    side_by_side_evidence_step.dependOn(&side_by_side_evidence_cmd.step);

    const qt_prefix_step = b.step("qt-prefix", "Build an opt-in Qt prefix from repository-owned source archives");
    qt_prefix_step.dependOn(&qt_prefix_cmd.step);
    const qt_prefix_config_cmd = b.addSystemCommand(&.{ "bash", "tools/eval_starstudio_qt_prefix_config.sh", ".zig-cache/qt-build/qtbase/config.summary" });
    qt_prefix_config_cmd.step.dependOn(&qt_prefix_cmd.step);
    const qt_prefix_config_step = b.step("qt-prefix-config", "Verify the repository-owned Qt prefix avoids host image/text/runtime libraries");
    qt_prefix_config_step.dependOn(&qt_prefix_config_cmd.step);
    const qt_prefix_plugin_copy_cmd = b.addSystemCommand(&.{
        "bash", "-lc",
        "QT_PLUGIN_SOURCE_DIR=\".zig-cache/qt-prefix/plugins\" tools/copy_starstudio_qt_plugins.sh zig-out/plugins",
    });
    qt_prefix_plugin_copy_cmd.step.dependOn(&qt_prefix_cmd.step);
    const qt_runtime_lib_copy_cmd = b.addSystemCommand(&.{ "bash", "tools/copy_starstudio_qt_runtime_libs.sh", ".zig-cache/qt-prefix/lib", "zig-out/lib" });
    qt_runtime_lib_copy_cmd.step.dependOn(&qt_prefix_cmd.step);
    const qt_font_bundle_cmd = b.addSystemCommand(&.{ "bash", "tools/copy_starstudio_qt_fonts.sh", "third_party/adwaita-fonts", "zig-out/lib/fonts" });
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
    const zig_native_product_module = b.createModule(.{
        .target = target,
        .optimize = optimize,
        .link_libc = true,
        .link_libcpp = true,
    });
    zig_native_product_module.addCSourceFiles(.{
        .root = b.path("kstars/starstudio"),
        .files = &.{
            "assets.cpp",
            "astro.cpp",
            "capture.cpp",
            "devices.cpp",
            "feedback.cpp",
            "main.cpp",
            "runtime.cpp",
            "settings.cpp",
            "shellwindow.cpp",
            "style.cpp",
            "translation.cpp",
            "workspace.cpp",
        },
        .flags = &.{
            "-std=c++26",
            "-fPIC",
            "-Wall",
            "-Wextra",
            "-Werror",
        },
        .language = .cpp,
    });
    zig_native_product_module.addIncludePath(b.path("kstars"));
    inline for (&.{
        ".zig-cache/qt-prefix/include",
        ".zig-cache/qt-prefix/include/QtCore",
        ".zig-cache/qt-prefix/include/QtGui",
        ".zig-cache/qt-prefix/include/QtWidgets",
        ".zig-cache/qt-prefix/include/QtDBus",
    }) |qt_include| {
        zig_native_product_module.addSystemIncludePath(b.path(qt_include));
    }
    zig_native_product_module.addLibraryPath(b.path(".zig-cache/qt-prefix/lib"));
    zig_native_product_module.addRPathSpecial("$ORIGIN/../lib");
    inline for (&.{ "Qt6Widgets", "Qt6Gui", "Qt6Core", "Qt6DBus" }) |qt_library| {
        zig_native_product_module.linkSystemLibrary(qt_library, .{
            .use_pkg_config = .no,
            .search_strategy = .paths_first,
        });
    }
    const zig_native_product_exe = b.addExecutable(.{
        .name = "starstudio",
        .root_module = zig_native_product_module,
    });
    zig_native_product_exe.each_lib_rpath = false;
    zig_native_product_exe.step.dependOn(&qt_prefix_cmd.step);
    const install_zig_native_product = b.addInstallArtifact(zig_native_product_exe, .{
        .dest_sub_path = "starstudio",
    });
    const zig_native_product_audit_cmd = b.addSystemCommand(&.{
        "bash",
        "tools/eval_starstudio_zig_native_product.sh",
        "zig-out/bin/starstudio",
    });
    zig_native_product_audit_cmd.step.dependOn(&qt_runtime_lib_copy_cmd.step);
    zig_native_product_audit_cmd.step.dependOn(&qt_font_bundle_cmd.step);
    zig_native_product_audit_cmd.step.dependOn(&qt_prefix_plugin_copy_cmd.step);
    zig_native_product_audit_cmd.step.dependOn(&install_zig_native_product.step);
    zig_native_product_audit_cmd.step.dependOn(&installed_qt_conf.step);
    zig_native_product_audit_cmd.step.dependOn(&installed_runtime_data.step);
    const zig_native_product_step = b.step("zig-native-product", "Build the Star Studio product graph with Zig Compile steps");
    zig_native_product_step.dependOn(&zig_native_product_audit_cmd.step);
    const build_step = b.step("starstudio", "Build Star Studio and place the executable in zig-out/bin");
    build_step.dependOn(&zig_native_product_audit_cmd.step);
    b.default_step = build_step;
    b.getInstallStep().dependOn(&zig_native_product_audit_cmd.step);
    run_cmd.step.dependOn(&zig_native_product_audit_cmd.step);
    const qt_prefix_plugin_bundle_cmd = b.addSystemCommand(&.{
        "bash", "-lc",
        "QT_PLUGIN_SOURCE_DIR=\".zig-cache/qt-prefix/plugins\" tools/eval_starstudio_qt_runtime_surface.sh --fail-on-missing-bundle",
    });
    qt_prefix_plugin_bundle_cmd.step.dependOn(&zig_native_product_audit_cmd.step);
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
    runtime_contract_cmd.step.dependOn(&zig_native_product_audit_cmd.step);
    const runtime_contract_step = b.step("runtime-contract", "Verify the current Star Studio runtime contract baseline");
    runtime_contract_step.dependOn(&runtime_contract_cmd.step);

    const qt_runtime_surface_cmd = b.addSystemCommand(&.{ "bash", "tools/eval_starstudio_qt_runtime_surface.sh" });
    qt_runtime_surface_cmd.step.dependOn(&zig_native_product_audit_cmd.step);
    const qt_runtime_surface_step = b.step("qt-runtime-surface", "Report the current Star Studio Qt runtime and plugin surface");
    qt_runtime_surface_step.dependOn(&qt_runtime_surface_cmd.step);

    const qt_runtime_bundle_cmd = b.addSystemCommand(&.{ "bash", "tools/eval_starstudio_qt_runtime_surface.sh", "--fail-on-missing-bundle" });
    qt_runtime_bundle_cmd.step.dependOn(&zig_native_product_audit_cmd.step);
    const qt_runtime_bundle_step = b.step("qt-runtime-bundle", "Verify the bundled Star Studio Qt runtime plugins");
    qt_runtime_bundle_step.dependOn(&qt_runtime_bundle_cmd.step);

    const kde_free_step = b.step("check-kde-free", "Fail if the current Star Studio target surface uses KDE Frameworks");
    kde_free_step.dependOn(&b.addSystemCommand(&.{ "bash", "tools/eval_kde_free_studio.sh", "--fail-on-violation" }).step);

    const release_runtime_surface_cmd = b.addSystemCommand(&.{ "bash", "tools/eval_starstudio_release_runtime_surface.sh" });
    release_runtime_surface_cmd.step.dependOn(&zig_native_product_audit_cmd.step);
    release_runtime_surface_cmd.step.dependOn(&qt_runtime_surface_cmd.step);
    release_runtime_surface_cmd.step.dependOn(&indi_runtime_bundle_cmd.step);
    const release_runtime_surface_step = b.step("release-runtime-surface", "Audit dynamic links in the portable Star Studio bundle");
    release_runtime_surface_step.dependOn(&release_runtime_surface_cmd.step);

    const release_step = b.step("release", "Build and verify the portable Star Studio bundle under zig-out");
    release_step.dependOn(&zig_native_product_audit_cmd.step);
    release_step.dependOn(&runtime_contract_cmd.step);
    release_step.dependOn(&qt_prefix_config_cmd.step);
    release_step.dependOn(&qt_runtime_surface_cmd.step);
    release_step.dependOn(&indi_runtime_bundle_cmd.step);
    release_step.dependOn(&release_runtime_surface_cmd.step);
    release_step.dependOn(kde_free_step);

    const clean_kde_free_build_cmd = b.addSystemCommand(&.{ "bash", "tools/eval_starstudio_clean_kde_free_build.sh" });
    const clean_kde_free_build_step = b.step("clean-kde-free-build", "Build Star Studio from a clean checkout on a KDE-free host");
    clean_kde_free_build_step.dependOn(&clean_kde_free_build_cmd.step);

    const completion_evidence_cmd = b.addSystemCommand(&.{ "bash", "tools/eval_starstudio_completion_evidence.sh" });
    completion_evidence_cmd.step.dependOn(release_step);
    const completion_evidence_step = b.step("completion-evidence", "Run the final Star Studio self-sufficient build evidence gate");
    completion_evidence_step.dependOn(&completion_evidence_cmd.step);
    completion_evidence_step.dependOn(check_step);
    completion_evidence_step.dependOn(native_scout_step);
    completion_evidence_step.dependOn(ui_step);

    const clean_step = b.step("clean", "Remove Zig and CMake build outputs");
    clean_step.dependOn(&b.addSystemCommand(&.{ "bash", "-lc", b.fmt(
        "rm -rf \"{s}\" .zig-cache zig-out",
        .{build_dir},
    ) }).step);
}
