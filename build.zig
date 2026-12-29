const std = @import("std");

const default_build_dir = ".zig-cache/cmake-debug";

const zlib_sources = [_][]const u8{
    "adler32.c",
    "compress.c",
    "crc32.c",
    "deflate.c",
    "gzclose.c",
    "gzlib.c",
    "gzread.c",
    "gzwrite.c",
    "infback.c",
    "inffast.c",
    "inflate.c",
    "inftrees.c",
    "trees.c",
    "uncompr.c",
    "zutil.c",
};

const cfitsio_sources = [_][]const u8{
    "buffers.c",
    "cfileio.c",
    "checksum.c",
    "drvrfile.c",
    "drvrmem.c",
    "drvrnet.c",
    "editcol.c",
    "edithdu.c",
    "eval_f.c",
    "eval_l.c",
    "eval_y.c",
    "fits_hcompress.c",
    "fits_hdecompress.c",
    "fitscore.c",
    "getcol.c",
    "getcolb.c",
    "getcold.c",
    "getcole.c",
    "getcoli.c",
    "getcolj.c",
    "getcolk.c",
    "getcoll.c",
    "getcols.c",
    "getcolsb.c",
    "getcolui.c",
    "getcoluj.c",
    "getcoluk.c",
    "getkey.c",
    "group.c",
    "grparser.c",
    "histo.c",
    "imcompress.c",
    "iraffits.c",
    "modkey.c",
    "pliocomp.c",
    "putcol.c",
    "putcolb.c",
    "putcold.c",
    "putcole.c",
    "putcoli.c",
    "putcolj.c",
    "putcolk.c",
    "putcoll.c",
    "putcols.c",
    "putcolsb.c",
    "putcolu.c",
    "putcolui.c",
    "putcoluj.c",
    "putcoluk.c",
    "putkey.c",
    "quantize.c",
    "region.c",
    "ricecomp.c",
    "scalnull.c",
    "simplerng.c",
    "swapproc.c",
    "wcssub.c",
    "wcsutil.c",
    "zcompress.c",
    "zuncompress.c",
};

const sep_sources = [_][]const u8{
    "analyse.cpp",
    "aperture.cpp",
    "background.cpp",
    "convolve.cpp",
    "deblend.cpp",
    "extract.cpp",
    "lutz.cpp",
    "util.cpp",
};

const astrometry_sources = [_][]const u8{
    "qfits-an/anqfits.c",
    "qfits-an/qfits_card.c",
    "qfits-an/qfits_convert.c",
    "qfits-an/qfits_error.c",
    "qfits-an/qfits_header.c",
    "qfits-an/qfits_image.c",
    "qfits-an/qfits_table.c",
    "qfits-an/qfits_time.c",
    "qfits-an/qfits_tools.c",
    "qfits-an/qfits_byteswap.c",
    "qfits-an/qfits_memory.c",
    "qfits-an/qfits_rw.c",
    "qfits-an/qfits_float.c",
    "libkd/kdint_ddd.c",
    "libkd/kdint_fff.c",
    "libkd/kdint_ddu.c",
    "libkd/kdint_duu.c",
    "libkd/kdint_dds.c",
    "libkd/kdint_dss.c",
    "libkd/kdtree.c",
    "libkd/kdtree_dim.c",
    "libkd/kdtree_mem.c",
    "libkd/kdtree_fits_io.c",
    "util/starutil.c",
    "util/mathutil.c",
    "util/bl-sort.c",
    "util/bl.c",
    "util/healpix.c",
    "util/permutedsort.c",
    "util/ioutils.c",
    "util/os-features.c",
    "util/errors.c",
    "util/tic.c",
    "util/log.c",
    "util/datalog.c",
    "util/sip-utils.c",
    "util/fit-wcs.c",
    "util/sip.c",
    "util/gslutils.c",
    "util/fitsioutils.c",
    "util/fitstable.c",
    "util/fitsbin.c",
    "util/fitsfile.c",
    "util/index.c",
    "util/codekd.c",
    "util/starkd.c",
    "util/starxy.c",
    "util/quadfile.c",
    "blind/engine.c",
    "blind/blind.c",
    "blind/solver.c",
    "blind/quad-utils.c",
    "blind/matchobj.c",
    "blind/tweak2.c",
    "blind/verify.c",
};

const daemon_core_sources = [_][]const u8{
    "catalog.cpp",
    "fits_preview.cpp",
    "indi_client.cpp",
    "plate_solver.cpp",
    "session.cpp",
};

fn addPkgConfigIncludes(b: *std.Build, tc: *std.Build.Step.TranslateC, pkgs: []const []const u8) void {
    var argv: std.ArrayList([]const u8) = .empty;
    argv.appendSlice(b.allocator, &.{ "pkg-config", "--cflags-only-I" }) catch @panic("OOM");
    argv.appendSlice(b.allocator, pkgs) catch @panic("OOM");
    const cflags = b.run(argv.items);
    var it = std.mem.tokenizeAny(u8, cflags, " \t\r\n");
    while (it.next()) |flag| {
        if (std.mem.startsWith(u8, flag, "-I")) {
            tc.addSystemIncludePath(.{ .cwd_relative = flag[2..] });
        }
    }
}

pub fn build(b: *std.Build) void {
    const target = b.standardTargetOptions(.{});
    const optimize = b.standardOptimizeOption(.{});
    const build_dir = b.option([]const u8, "build-dir", "CMake build directory used by the legacy backend") orelse default_build_dir;
    const build_type = b.option([]const u8, "build-type", "CMake build type") orelse "Debug";
    const generator = b.option([]const u8, "cmake-generator", "CMake generator") orelse "Ninja";
    const cmake_args = b.option([]const u8, "cmake-args", "Additional arguments passed to CMake configure") orelse "";
    const ctest_args = b.option([]const u8, "ctest-args", "Additional arguments passed to CTest") orelse "";

    // --- 1. Vendored zlib & CFITSIO for starstudio-daemon (zero Qt/KDE) ---
    const zlib_mod = b.createModule(.{
        .target = target,
        .optimize = optimize,
        .link_libc = true,
    });
    zlib_mod.addIncludePath(b.path("third_party/libxisf/zlib"));
    zlib_mod.addCSourceFiles(.{
        .root = b.path("third_party/libxisf/zlib"),
        .files = &zlib_sources,
        .flags = &.{ "-fPIC", "-DHAVE_UNISTD_H=1", "-D_LARGEFILE64_SOURCE=1" },
    });
    const zlib_lib = b.addLibrary(.{
        .name = "starstudio_zlib",
        .linkage = .static,
        .root_module = zlib_mod,
    });

    const cfitsio_mod = b.createModule(.{
        .target = target,
        .optimize = optimize,
        .link_libc = true,
    });
    cfitsio_mod.addIncludePath(b.path("third_party/cfitsio"));
    cfitsio_mod.addIncludePath(b.path("third_party/libxisf/zlib"));
    cfitsio_mod.addCSourceFiles(.{
        .root = b.path("third_party/cfitsio"),
        .files = &cfitsio_sources,
        .flags = &.{
            "-fPIC",
            "-D_FILE_OFFSET_BITS=64",
            "-DHAVE_UNISTD_H=1",
            "-DHAVE_FTRUNCATE=1",
            "-DHAVE_BZIP2=0",
            "-DNOALLIGN=0",
        },
    });
    cfitsio_mod.linkLibrary(zlib_lib);
    const cfitsio_lib = b.addLibrary(.{
        .name = "starstudio_cfitsio",
        .linkage = .static,
        .root_module = cfitsio_mod,
    });

    // --- 1b. Vendored StellarSolver SEP + Astrometry.net C core (zero Qt) ---
    const sep_mod = b.createModule(.{
        .target = target,
        .optimize = optimize,
        .link_libc = true,
        .link_libcpp = true,
    });
    sep_mod.addIncludePath(b.path("third_party/stellarsolver/stellarsolver/sep"));
    sep_mod.addCSourceFiles(.{
        .root = b.path("third_party/stellarsolver/stellarsolver/sep"),
        .files = &sep_sources,
        .flags = &.{ "-std=c++17", "-fPIC", "-O2", "-fno-sanitize=undefined" },
        .language = .cpp,
    });
    const sep_lib = b.addLibrary(.{
        .name = "starstudio_sep",
        .linkage = .static,
        .root_module = sep_mod,
    });

    const astrometry_mod = b.createModule(.{
        .target = target,
        .optimize = optimize,
        .link_libc = true,
    });
    astrometry_mod.addIncludePath(b.path("starstudio/daemon/astrometry_shim"));
    astrometry_mod.addIncludePath(b.path("third_party/stellarsolver/stellarsolver/astrometry"));
    astrometry_mod.addIncludePath(b.path("third_party/stellarsolver/stellarsolver/astrometry/include"));
    astrometry_mod.addIncludePath(b.path("third_party/stellarsolver/stellarsolver/astrometry/include/astrometry"));
    astrometry_mod.addIncludePath(b.path("third_party/stellarsolver/stellarsolver/astrometry/qfits-an"));
    astrometry_mod.addIncludePath(b.path("third_party/stellarsolver/stellarsolver/astrometry/libkd"));
    astrometry_mod.addIncludePath(b.path("third_party/stellarsolver/stellarsolver/astrometry/util"));
    astrometry_mod.addIncludePath(b.path("third_party/stellarsolver/stellarsolver/astrometry/blind"));
    astrometry_mod.addCSourceFiles(.{
        .root = b.path("third_party/stellarsolver/stellarsolver/astrometry"),
        .files = &astrometry_sources,
        .flags = &.{
            "-fPIC",
            "-O2",
            "-fno-sanitize=undefined",
            "-D_GNU_SOURCE",
            "-D_FILE_OFFSET_BITS=64",
            "-DHAVE_NETPBM=0",
        },
    });
    astrometry_mod.linkSystemLibrary("gsl", .{});
    astrometry_mod.linkSystemLibrary("gslcblas", .{});
    astrometry_mod.linkSystemLibrary("m", .{});
    const astrometry_lib = b.addLibrary(.{
        .name = "starstudio_astrometry",
        .linkage = .static,
        .root_module = astrometry_mod,
    });

    // --- 2. Headless C++26 starstudio-daemon ---
    const daemon_cpp_flags = &[_][]const u8{
        "-std=c++26",
        "-fPIC",
        "-Wall",
        "-Wextra",
        "-Werror",
    };

    const daemon_mod = b.createModule(.{
        .target = target,
        .optimize = optimize,
        .link_libc = true,
        .link_libcpp = true,
    });
    daemon_mod.addIncludePath(b.path("starstudio/daemon"));
    daemon_mod.addIncludePath(b.path("starstudio/daemon/astrometry_shim"));
    daemon_mod.addIncludePath(b.path("third_party/cfitsio"));
    daemon_mod.addIncludePath(b.path("third_party/libxisf/zlib"));
    daemon_mod.addIncludePath(b.path("third_party/stellarsolver/stellarsolver/sep"));
    daemon_mod.addIncludePath(b.path("third_party/stellarsolver/stellarsolver/astrometry/include"));
    daemon_mod.addIncludePath(b.path("third_party/stellarsolver/stellarsolver/astrometry/include/astrometry"));
    daemon_mod.addCSourceFiles(.{
        .root = b.path("starstudio/daemon"),
        .files = &(daemon_core_sources ++ [_][]const u8{"main.cpp"}),
        .flags = daemon_cpp_flags,
        .language = .cpp,
    });
    daemon_mod.linkLibrary(cfitsio_lib);
    daemon_mod.linkLibrary(zlib_lib);
    daemon_mod.linkLibrary(sep_lib);
    daemon_mod.linkLibrary(astrometry_lib);
    daemon_mod.linkSystemLibrary("sqlite3", .{});
    daemon_mod.linkSystemLibrary("gsl", .{});
    daemon_mod.linkSystemLibrary("gslcblas", .{});
    daemon_mod.linkSystemLibrary("m", .{});

    const daemon_exe = b.addExecutable(.{
        .name = "starstudio-daemon",
        .root_module = daemon_mod,
    });
    const install_daemon = b.addInstallArtifact(daemon_exe, .{
        .dest_sub_path = "starstudio-daemon",
    });

    // Daemon test binary
    const daemon_test_mod = b.createModule(.{
        .target = target,
        .optimize = optimize,
        .link_libc = true,
        .link_libcpp = true,
    });
    daemon_test_mod.addIncludePath(b.path("starstudio/daemon"));
    daemon_test_mod.addIncludePath(b.path("starstudio/daemon/astrometry_shim"));
    daemon_test_mod.addIncludePath(b.path("third_party/cfitsio"));
    daemon_test_mod.addIncludePath(b.path("third_party/libxisf/zlib"));
    daemon_test_mod.addIncludePath(b.path("third_party/stellarsolver/stellarsolver/sep"));
    daemon_test_mod.addIncludePath(b.path("third_party/stellarsolver/stellarsolver/astrometry/include"));
    daemon_test_mod.addIncludePath(b.path("third_party/stellarsolver/stellarsolver/astrometry/include/astrometry"));
    daemon_test_mod.addCSourceFiles(.{
        .root = b.path("starstudio/daemon"),
        .files = &(daemon_core_sources ++ [_][]const u8{"test_daemon.cpp"}),
        .flags = daemon_cpp_flags,
        .language = .cpp,
    });
    daemon_test_mod.linkLibrary(cfitsio_lib);
    daemon_test_mod.linkLibrary(zlib_lib);
    daemon_test_mod.linkLibrary(sep_lib);
    daemon_test_mod.linkLibrary(astrometry_lib);
    daemon_test_mod.linkSystemLibrary("sqlite3", .{});
    daemon_test_mod.linkSystemLibrary("gsl", .{});
    daemon_test_mod.linkSystemLibrary("gslcblas", .{});
    daemon_test_mod.linkSystemLibrary("m", .{});

    const daemon_test_exe = b.addExecutable(.{
        .name = "test-starstudio-daemon",
        .root_module = daemon_test_mod,
    });
    const run_daemon_test = b.addRunArtifact(daemon_test_exe);
    run_daemon_test.addArg(".");
    const test_daemon_step = b.step("test-daemon", "Build and run headless starstudio-daemon unit & live INDI tests");
    test_daemon_step.dependOn(&run_daemon_test.step);

    // --- 3. Native Zig + GTK4 + Libadwaita Star Studio UI ---
    const gres_cmd = b.addSystemCommand(&.{
        "glib-compile-resources",
        "--sourcedir=starstudio/ui/resources",
        "--c-name=starstudio",
        "--manual-register",
        "--generate-source",
        "--target",
    });
    const gres_c = gres_cmd.addOutputFileArg("starstudio_resources.c");
    gres_cmd.addFileArg(b.path("starstudio/ui/resources/starstudio.gresource.xml"));
    gres_cmd.addFileInput(b.path("starstudio/ui/resources/window.ui"));
    gres_cmd.addFileInput(b.path("starstudio/ui/resources/target_dialog.ui"));
    gres_cmd.addFileInput(b.path("starstudio/ui/resources/style.css"));

    const translate_adw = b.addTranslateC(.{
        .root_source_file = b.path("starstudio/ui/c_imports.h"),
        .target = target,
        .optimize = optimize,
    });

    const ui_mod = b.createModule(.{
        .root_source_file = b.path("starstudio/ui/main.zig"),
        .target = target,
        .optimize = optimize,
        .link_libc = true,
    });
    addPkgConfigIncludes(b, translate_adw, &.{ "libadwaita-1", "gtk4", "gio-2.0" });
    ui_mod.addImport("adw", translate_adw.createModule());
    ui_mod.addCSourceFile(.{
        .file = gres_c,
        .flags = &.{"-fPIC"},
    });
    inline for (&.{ "adwaita-1", "gtk-4", "gio-2.0", "gobject-2.0", "glib-2.0", "graphene-1.0" }) |lib| {
        ui_mod.linkSystemLibrary(lib, .{});
    }

    const ui_exe = b.addExecutable(.{
        .name = "starstudio",
        .root_module = ui_mod,
    });
    const install_ui = b.addInstallArtifact(ui_exe, .{
        .dest_sub_path = "starstudio",
    });

    const installed_catalog = b.addInstallFileWithDir(
        b.path("kstars/data/OpenNGC.kscat"),
        .{ .custom = "share/starstudio" },
        "OpenNGC.kscat",
    );

    const starstudio_step = b.step("starstudio", "Build native Libadwaita Star Studio shell and headless daemon");
    starstudio_step.dependOn(&install_daemon.step);
    starstudio_step.dependOn(&install_ui.step);
    starstudio_step.dependOn(&installed_catalog.step);
    b.default_step = starstudio_step;
    b.getInstallStep().dependOn(starstudio_step);

    // --- 4. Run, Acceptance Test & Screenshot Gates ---
    const run_cmd = b.addRunArtifact(ui_exe);
    run_cmd.step.dependOn(starstudio_step);
    run_cmd.addPassthruArgs();
    const run_step = b.step("run", "Run the native Libadwaita Star Studio shell");
    run_step.dependOn(&run_cmd.step);

    const ui_acceptance_cmd = b.addSystemCommand(&.{ "bash", "scripts/eval_starstudio_acceptance.sh" });
    ui_acceptance_cmd.step.dependOn(starstudio_step);
    const test_ui_step = b.step("test-ui", "Run the live Libadwaita UI + geometry/HIG acceptance gate");
    test_ui_step.dependOn(&ui_acceptance_cmd.step);

    const test_step = b.step("test", "Run daemon tests and the Libadwaita UI acceptance gate");
    test_step.dependOn(test_daemon_step);
    test_step.dependOn(test_ui_step);

    const screenshots_cmd = b.addSystemCommand(&.{ "bash", "scripts/capture_starstudio_screenshots.sh" });
    screenshots_cmd.step.dependOn(starstudio_step);
    const screenshots_step = b.step("screenshots", "Capture Libadwaita Star Studio development screenshots");
    screenshots_step.dependOn(&screenshots_cmd.step);

    // --- 5. Legacy CMake / Upstream-Tracking & Repo Checks ---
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
    const configure_step = b.step("configure", "Configure the legacy KStars CMake backend");
    configure_step.dependOn(&configure_cmd.step);

    const indi_runtime_cmd = b.addSystemCommand(&.{ "bash", "tools/build_starstudio_indi_runtime.sh", build_dir });
    const indi_runtime_step = b.step("indi-runtime", "Build and verify the vendored INDI simulator runtime");
    indi_runtime_step.dependOn(&indi_runtime_cmd.step);

    const legacy_test_build_cmd = b.addSystemCommand(&.{ "bash", "-lc", b.fmt(
        "cmake --build \"{s}\" -- -j\"$(nproc)\"",
        .{build_dir},
    ) });
    legacy_test_build_cmd.step.dependOn(&configure_cmd.step);
    const legacy_test_cmd = b.addSystemCommand(&.{ "bash", "-lc", b.fmt(
        "ctest --test-dir \"{s}\" --output-on-failure {s}",
        .{ build_dir, ctest_args },
    ) });
    legacy_test_cmd.step.dependOn(&legacy_test_build_cmd.step);
    const legacy_test_step = b.step("test-legacy", "Run the opt-in upstream-tracked KStars CTest suite");
    legacy_test_step.dependOn(&legacy_test_cmd.step);

    const format_step = b.step("format", "Format C++ sources with the repository AStyle config");
    format_step.dependOn(&b.addSystemCommand(&.{ "bash", "tools/run_astyle.sh" }).step);

    const format_check_step = b.step("format-check", "Check formatting without modifying files");
    format_check_step.dependOn(&b.addSystemCommand(&.{ "bash", "tools/run_astyle.sh", "--check" }).step);

    const check_step = b.step("check", "Run repository validation checks");
    check_step.dependOn(&b.addSystemCommand(&.{ "git", "diff", "--check" }).step);
    check_step.dependOn(&b.addSystemCommand(&.{ "bash", "scripts/eval_ci_topology.sh" }).step);
    check_step.dependOn(&b.addSystemCommand(&.{ "bash", "tools/eval_qt6_only.sh" }).step);
    check_step.dependOn(&b.addSystemCommand(&.{
        "python3",
        "scripts/check_ui_accessibility.py",
        "starstudio/ui/resources/window.ui",
        "starstudio/ui/resources/target_dialog.ui",
    }).step);
    check_step.dependOn(&b.addSystemCommand(&.{
        "bash", "-lc",
        \\PYTHONDONTWRITEBYTECODE=1 python3 -m py_compile \
        \\  scripts/ci_matrix.py \
        \\  scripts/ci_merge_junit.py \
        \\  scripts/eval_star_studio_hig.py \
        \\  scripts/check_ui_accessibility.py
    }).step);

    const clean_step = b.step("clean", "Remove Zig and CMake build outputs");
    clean_step.dependOn(&b.addSystemCommand(&.{ "bash", "-lc", b.fmt(
        "rm -rf \"{s}\" .zig-cache zig-out",
        .{build_dir},
    ) }).step);
}
