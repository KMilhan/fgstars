/*
    SPDX-FileCopyrightText: 2026 Star Studio contributors
    SPDX-License-Identifier: AGPL-3.0-or-later
*/

#include "catalog.hpp"
#include "fits_preview.hpp"
#include "json.hpp"
#include "session.hpp"

#include <chrono>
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
        const auto parsed = starstudio::parseJson(R"({"jsonrpc":"2.0","id":7,"method":"catalog.search","params":{"query":"M42","limit":5}})");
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
        const auto orion = catalog.search("Andromeda", 10);
        expect(!orion.empty() && orion.front().name == "M 31", "catalog search by common name finds M 31");
    }

    // 3. Real vendored CFITSIO FITS -> STF auto-stretched PNG test
    {
        const auto sampleFits = repoRoot / "Tests" / "kstars_ui" / "Kocab.fits";
        const auto outPng = tempDir / "kocab_preview.png";
        const auto metrics = starstudio::renderFitsFileToPng(sampleFits, outPng, 1280);
        expect(metrics.has_value(), "CFITSIO renders real Kocab.fits to stretched 8-bit PNG");
        expect(std::filesystem::exists(outPng) && std::filesystem::file_size(outPng) > 1000, "rendered PNG file is non-empty");
        expect(metrics && metrics->width > 100 && metrics->height > 100, "FITS metrics report real sensor dimensions");
        expect(metrics && metrics->detectedStars > 0, "star estimator detects stars in Kocab.fits");
    }

    // 4. Live INDI simulator integration test (real indiserver + indi_simulator_ccd -> FITS -> PNG)
    {
        const auto indiBin = repoRoot / ".zig-cache" / "cmake-debug" / "submodules" / "indi-runtime" / "install" / "bin";
        if (std::filesystem::exists(indiBin / "indiserver"))
        {
            starstudio::DaemonConfig cfg;
            cfg.dataDir = repoRoot / "kstars" / "data";
            cfg.indiBinDir = indiBin;
            cfg.cacheDir = tempDir / "live-session";

            starstudio::StudioSession session(cfg);
            session.initialize();

            (void)session.handleRpc("devices.connect", starstudio::JsonValue::Object{{"role", "camera"}});

            bool cameraConnected = false;
            for (int i = 0; i < 60; ++i)
            {
                const auto snap = session.stateSnapshotJson();
                if (snap.field("capture")->boolField("previewAllowed").value_or(false))
                {
                    cameraConnected = true;
                    break;
                }
                std::this_thread::sleep_for(std::chrono::milliseconds(100));
            }
            expect(cameraConnected, "live INDI simulator camera connects and becomes capture-ready");

            if (cameraConnected)
            {
                (void)session.handleRpc("capture.preview", starstudio::JsonValue::Object{{"exposureSeconds", 0.5}, {"gain", 25}});

                for (int i = 0; i < 120 && session.frameCount() < 1; ++i)
                    std::this_thread::sleep_for(std::chrono::milliseconds(100));

                expect(session.frameCount() >= 1, "live INDI CCD simulator delivers real FITS BLOB and renders preview PNG");

                if (session.frameCount() >= 1)
                {
                    const auto snap = session.stateSnapshotJson();
                    const auto *frames = snap.field("review")->field("frames")->asArray();
                    const std::string pngPath = (*frames)[0].stringField("previewPath");
                    const std::string frameId = (*frames)[0].stringField("id");
                    expect(std::filesystem::exists(pngPath) && std::filesystem::file_size(pngPath) > 500,
                           "live captured preview PNG exists on disk");

                    // Verify non-destructive triage and Follow Latest switch semantics
                    const auto marked = session.handleRpc("review.mark", starstudio::JsonValue::Object{{"frameId", frameId}, {"triage", "bad"}});
                    expect((*marked.field("review")->field("frames")->asArray())[0].stringField("triage") == "bad",
                           "review.mark updates frame triage to bad");
                }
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
