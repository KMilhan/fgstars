/*
    SPDX-FileCopyrightText: 2026 Star Studio contributors
    SPDX-License-Identifier: AGPL-3.0-or-later
*/

#include "catalog.hpp"
#include "fits_preview.hpp"
#include "json.hpp"
#include "plate_solver.hpp"
#include "session.hpp"

#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <thread>
#include <unistd.h>

namespace
{
int g_failures = 0;

void expect(bool cond, std::string_view label)
{
    if (!cond)
    {
        std::cerr << "FAIL: " << label << '\n';
        ++g_failures;
    }
    else
    {
        std::cout << "PASS: " << label << '\n';
    }
}
} // namespace

int main(int argc, char *argv[])
{
    const std::filesystem::path repoRoot = argc > 1 ? std::filesystem::path(argv[1]) : std::filesystem::current_path();
    const std::filesystem::path tempDir = std::filesystem::temp_directory_path() /
                                          std::format("starstudio-daemon-test-{}", ::getpid());
    std::filesystem::create_directories(tempDir);

    // 1. JSON round-trip test
    {
        const auto parsed = starstudio::parseJson(
                                R"({"jsonrpc":"2.0","id":7,"method":"catalog.search","params":{"query":"M42","limit":5}})");
        expect(parsed.has_value(), "json parser parses valid RPC envelope");
        expect(parsed && parsed->stringField("method") == "catalog.search", "json extracts method");
        expect(parsed && parsed->field("params")->stringField("query") == "M42", "json extracts nested query");
    }

    // 2. Real OpenNGC.kscat catalog search test
    {
        starstudio::CatalogStore catalog;
        const auto opened = catalog.open(repoRoot / "kstars" / "data" / "OpenNGC.kscat");
        expect(opened.has_value(), "catalog opens real OpenNGC.kscat SQLite database");
        const auto m42 = catalog.search("m42", 10);
        expect(!m42.empty() && m42.front().name == "M 42", "catalog search normalizes 'm42' -> 'M 42'");
        expect(!m42.empty() && m42.front().typeLabel == "Nebula", "catalog classifies M 42 as Nebula");
        const auto andromeda = catalog.search("Andromeda", 10);
        expect(!andromeda.empty() && andromeda.front().name == "M 31", "catalog search by common name finds M 31");
    }

    // 3. Real vendored CFITSIO + SEP + Astrometry.net plate solve on Kocab.fits
    const auto sampleFits = repoRoot / "Tests" / "kstars_ui" / "Kocab.fits";
    {
        const auto outPng = tempDir / "kocab_preview.png";
        const auto metrics = starstudio::renderFitsFileToPng(sampleFits, outPng, 1280);
        expect(metrics.has_value(), "CFITSIO renders real Kocab.fits to stretched 8-bit PNG");
        expect(std::filesystem::exists(outPng) && std::filesystem::file_size(outPng) > 1000,
               "rendered PNG file is non-empty");
        expect(metrics && metrics->width > 100 && metrics->height > 100, "FITS metrics report real sensor dimensions");
        expect(metrics && metrics->detectedStars > 10, "vendored SEP extracts stars from Kocab.fits");

        if (metrics)
        {
            const auto solved = starstudio::solvePlateFromMetrics(*metrics);
            expect(solved.has_value(), "vendored StellarSolver plate-solves Kocab.fits");
            if (solved)
            {
                const double sepArcsec = starstudio::angularSeparationArcsec(
                                             solved->raDeg, solved->decDeg, 222.672, 74.159);
                std::cout << "INFO: Kocab solve mode=" << solved->solverMode
                          << " ra=" << solved->raDeg << " dec=" << solved->decDeg
                          << " scale=" << solved->pixelScaleArcsec << "\"/px err=" << sepArcsec
                          << "\" (" << solved->summary << ")\n";
                expect(sepArcsec < 600.0, "solved Kocab.fits coordinates agree with reference RA/Dec");
                expect(solved->pixelScaleArcsec > 4.0 && solved->pixelScaleArcsec < 10.0,
                       "solved Kocab.fits pixel scale matches ZWO ASI6200MM fixture");
            }

            auto shifted = metrics->stars;
            for (auto &s : shifted)
            {
                s.x += 2.5;
                s.y -= 1.5;
            }
            const auto drift = starstudio::measureStarCentroidDrift(metrics->stars, shifted, 2.0);
            expect(drift.valid && std::abs(drift.dxPx - 2.5) < 0.05 && std::abs(drift.dyPx + 1.5) < 0.05,
                   "SEP centroid drift estimator recovers sub-pixel (dx, dy) shift");

            const auto jnow = starstudio::j2000ToJNow(148.888, 69.065);
            const auto back = starstudio::jNowToJ2000(jnow.raDeg, jnow.decDeg);
            expect(starstudio::angularSeparationArcsec(148.888, 69.065, back.raDeg, back.decDeg) < 1.0,
                   "J2000 <-> JNow precession round-trip stays within 1 arcsec");
        }
    }

    // 4. Live INDI integration: mount.center, solver.solve, multi-frame sequence, guiding, triage persistence
    {
        const auto indiBin = repoRoot / ".zig-cache" / "cmake-debug" / "submodules" / "indi-runtime" / "install" / "bin";
        const auto sessionCache = tempDir / "live-session";
        if (std::filesystem::exists(indiBin / "indiserver"))
        {
            starstudio::DaemonConfig cfg;
            cfg.dataDir = repoRoot / "kstars" / "data";
            cfg.indiBinDir = indiBin;
            cfg.cacheDir = sessionCache;

            std::string frame1Id;
            std::string frame2Id;
            std::string frame1Fits;

            {
                starstudio::StudioSession session(cfg);
                session.initialize();

                // 4a. Test solver.solve RPC directly on real Kocab.fits
                const auto solveSnap = session.handleRpc("solver.solve", starstudio::JsonValue::Object
                {
                    {"fitsPath", sampleFits.string()},
                });
                const auto *alignObj = solveSnap.field("alignment");
                expect(alignObj && alignObj->boolField("hasSolution").value_or(false),
                       "solver.solve RPC produces WCS solution for Kocab.fits");

                // 4b. Connect all simulators (camera, mount, focuser, filter wheel, guiding, site)
                (void)session.handleRpc("devices.connect", starstudio::JsonValue::Object{{"role", "all"}});

                bool ready = false;
                for (int i = 0; i < 80; ++i)
                {
                    const auto snap = session.stateSnapshotJson();
                    const bool camOk = snap.field("capture")->boolField("previewAllowed").value_or(false);
                    const int connN = static_cast<int>(snap.intField("connectedDeviceCount").value_or(0));
                    if (camOk && connN >= 5)
                    {
                        ready = true;
                        break;
                    }
                    std::this_thread::sleep_for(std::chrono::milliseconds(100));
                }
                expect(ready, "live INDI simulators connect and become capture-ready");

                if (ready)
                {
                    // 4c. Select M 81 (Dec +69 deg -> quick slew from +90 deg) and run closed-loop mount.center
                    (void)session.handleRpc("session.selectTarget", starstudio::JsonValue::Object
                    {
                        {"name", "M 81"},
                        {"longName", "Bode's Galaxy"},
                        {"typeLabel", "Galaxy"},
                        {"raDeg", 148.888},
                        {"decDeg", 69.065},
                        {"magnitude", 6.9},
                    });
                    (void)session.handleRpc("mount.center", starstudio::JsonValue::Object
                    {
                        {"exposureSeconds", 0.5},
                        {"toleranceArcsec", 60.0},
                    });

                    bool centered = false;
                    for (int i = 0; i < 180; ++i)
                    {
                        const auto snap = session.stateSnapshotJson();
                        const std::string st = snap.field("alignment")->stringField("state");
                        if (st == "centered")
                        {
                            centered = true;
                            break;
                        }
                        if (st == "failed")
                            break;
                        std::this_thread::sleep_for(std::chrono::milliseconds(100));
                    }
                    if (!centered)
                    {
                        const auto diagSnap = session.stateSnapshotJson();
                        std::cerr << "DETAIL: mount.center alignment=" << diagSnap.field("alignment")->serialize()
                                  << " mount=" << diagSnap.field("devices")->serialize() << '\n';
                    }
                    expect(centered, "mount.center completes slew -> capture -> SEP solve -> verify loop");
                    expect(session.frameCount() >= 1, "mount.center captures and stores real FITS->PNG frame");

                    // 4d. Run multi-frame sequence (3 frames, dither every 2) while inspecting history
                    (void)session.handleRpc("guiding.start", starstudio::JsonValue::Object{});
                    (void)session.handleRpc("sequence.start", starstudio::JsonValue::Object
                    {
                        {"frameCount", 3},
                        {"exposureSeconds", 0.4},
                        {"gain", 25},
                        {"ditherEvery", 2},
                    });

                    bool steppedBack = false;
                    bool seqDone = false;
                    for (int i = 0; i < 200; ++i)
                    {
                        const auto snap = session.stateSnapshotJson();
                        const auto *seqObj = snap.field("sequence");
                        const int completed = static_cast<int>(seqObj->intField("completedFrames").value_or(0));
                        if (!steppedBack && completed >= 1 && session.frameCount() >= 2)
                        {
                            (void)session.handleRpc("review.select", starstudio::JsonValue::Object{{"index", 0}});
                            steppedBack = true;
                        }
                        const std::string st = seqObj->stringField("state");
                        if (st == "completed")
                        {
                            seqDone = true;
                            break;
                        }
                        if (st == "failed")
                            break;
                        std::this_thread::sleep_for(std::chrono::milliseconds(100));
                    }
                    expect(seqDone, "sequence.start completes 3-frame sequence with dither and guiding settle");

                    const auto snap = session.stateSnapshotJson();
                    const auto *rev = snap.field("review");
                    const auto *frames = rev->field("frames")->asArray();
                    expect(frames && frames->size() >= 4, "sequence appends all captured frames to history");
                    expect(rev->intField("selectedIndex").value_or(-1) == 0,
                           "incoming sequence frames do not steal selected historical frame");
                    expect(!rev->boolField("followLatest").value_or(true),
                           "Follow Latest stays off while reviewing earlier frame");
                    expect(rev->intField("unseenLatestCount").value_or(0) >= 1,
                           "unseenLatestCount tracks newly arrived frames during history review");

                    const auto *guidingObj = snap.field("guiding");
                    expect(guidingObj && guidingObj->boolField("active").value_or(false) &&
                           guidingObj->numberField("rmsTotalArcsec").value_or(0.0) > 0.0,
                           "guiding telemetry reports live active RMS");

                    if (frames && frames->size() >= 2)
                    {
                        frame1Id = (*frames)[0].stringField("id");
                        frame2Id = (*frames)[1].stringField("id");
                        frame1Fits = (*frames)[0].stringField("fitsPath");
                        (void)session.handleRpc("review.mark", starstudio::JsonValue::Object
                        {
                            {"frameId", frame1Id}, {"triage", "bad"},
                        });
                        const auto marked = session.handleRpc("review.mark", starstudio::JsonValue::Object
                        {
                            {"frameId", frame2Id}, {"triage", "good"},
                        });
                        expect(marked.field("review")->intField("badCount").value_or(0) == 1 &&
                               marked.field("review")->intField("goodCount").value_or(0) == 1,
                               "review.mark tracks non-destructive goodCount and badCount");
                        expect(std::filesystem::exists(frame1Fits),
                               "marking a frame Bad never deletes its FITS file");
                    }
                }
            }

            // 4e. Verify session-triage.json persists across daemon restart
            if (!frame1Id.empty())
            {
                expect(std::filesystem::exists(sessionCache / "session-triage.json"),
                       "session-triage.json sidecar persisted to cacheDir");
                starstudio::StudioSession reloaded(cfg);
                reloaded.initialize();
                const auto snap = reloaded.stateSnapshotJson();
                const auto *frames = snap.field("review")->field("frames")->asArray();
                bool restoredBad = false;
                bool restoredGood = false;
                if (frames)
                {
                    for (const auto &f : *frames)
                    {
                        if (f.stringField("id") == frame1Id && f.stringField("triage") == "bad")
                            restoredBad = true;
                        if (f.stringField("id") == frame2Id && f.stringField("triage") == "good")
                            restoredGood = true;
                    }
                }
                expect(restoredBad && restoredGood,
                       "restarted daemon reloads non-destructive triage marks from session-triage.json");
            }
        }
        else
        {
            std::cout << "SKIP: live INDI test (vendored indiserver not yet built at " << indiBin.string() << ")\n";
        }
    }

    std::error_code ec;
    std::filesystem::remove_all(tempDir, ec);

    std::cout << (g_failures == 0 ? "ALL DAEMON TESTS PASSED\n" : "DAEMON TESTS FAILED\n");
    return g_failures == 0 ? 0 : 1;
}
