/*
    SPDX-FileCopyrightText: 2026 Star Studio contributors
    SPDX-License-Identifier: AGPL-3.0-or-later
*/

#include "json.hpp"
#include "session.hpp"

#include <csignal>
#include <filesystem>
#include <iostream>
#include <mutex>
#include <string>
#include <unistd.h>

namespace
{
std::filesystem::path detectDefaultDataDir(const std::filesystem::path &exePath)
{
    const std::vector<std::filesystem::path> candidates =
    {
        exePath.parent_path().parent_path() / "share" / "starstudio",
        std::filesystem::current_path() / "zig-out" / "share" / "starstudio",
        std::filesystem::current_path() / "kstars" / "data",
    };
    for (const auto &dir : candidates)
    {
        if (std::filesystem::exists(dir / "OpenNGC.kscat"))
            return dir;
    }
    return candidates.back();
}

std::filesystem::path detectDefaultIndiBinDir(const std::filesystem::path &exePath)
{
    const std::vector<std::filesystem::path> candidates =
    {
        exePath.parent_path(),
        std::filesystem::current_path() / "zig-out" / "bin",
        std::filesystem::current_path() / ".zig-cache" / "cmake-debug" / "submodules" / "indi-runtime" / "install" / "bin",
        std::filesystem::path("/usr/bin"),
    };
    for (const auto &dir : candidates)
    {
        if (std::filesystem::exists(dir / "indiserver"))
            return dir;
    }
    return {};
}
} // namespace

int main(int argc, char *argv[])
{
    ::signal(SIGPIPE, SIG_IGN);

    std::error_code ec;
    const auto exePath = std::filesystem::canonical("/proc/self/exe", ec);

    starstudio::DaemonConfig config;
    config.dataDir = detectDefaultDataDir(exePath);
    config.indiBinDir = detectDefaultIndiBinDir(exePath);
    config.cacheDir = std::filesystem::temp_directory_path() / std::format("starstudio-session-{}", ::getpid());

    for (int i = 1; i < argc; ++i)
    {
        const std::string_view arg(argv[i]);
        if (arg == "--data-dir" && i + 1 < argc)
            config.dataDir = argv[++i];
        else if (arg == "--indi-bin-dir" && i + 1 < argc)
            config.indiBinDir = argv[++i];
        else if (arg == "--cache-dir" && i + 1 < argc)
            config.cacheDir = argv[++i];
        else if (arg == "--indi-port" && i + 1 < argc)
            config.externalIndiPort = std::stoi(argv[++i]);
    }

    starstudio::StudioSession session(std::move(config));
    std::mutex stdoutMutex;

    auto writeLine = [&stdoutMutex](const starstudio::JsonValue & msg)
    {
        std::lock_guard lock(stdoutMutex);
        std::cout << msg.serialize() << '\n' << std::flush;
    };

    session.setNotifyCallback([&writeLine](std::string_view method, const starstudio::JsonValue & params)
    {
        writeLine(starstudio::JsonValue::Object
        {
            {"jsonrpc", "2.0"},
            {"method", std::string(method)},
            {"params", params},
        });
    });

    session.initialize();
    writeLine(starstudio::JsonValue::Object
    {
        {"jsonrpc", "2.0"},
        {"method", "event.stateChanged"},
        {"params", session.stateSnapshotJson()},
    });

    std::string line;
    while (std::getline(std::cin, line))
    {
        if (line.empty())
            continue;

        auto parsed = starstudio::parseJson(line);
        if (!parsed)
        {
            writeLine(starstudio::JsonValue::Object
            {
                {"jsonrpc", "2.0"},
                {"id", nullptr},
                {"error", starstudio::JsonValue::Object{{"code", -32700}, {"message", parsed.error()}}},
            });
            continue;
        }

        const auto *idField = parsed->field("id");
        const starstudio::JsonValue id = idField ? *idField : starstudio::JsonValue(nullptr);
        const std::string method = parsed->stringField("method");
        const auto *paramsField = parsed->field("params");
        const starstudio::JsonValue params = paramsField ? *paramsField : starstudio::JsonValue(starstudio::JsonValue::Object{});

        if (method == "daemon.shutdown")
        {
            writeLine(starstudio::JsonValue::Object
            {
                {"jsonrpc", "2.0"},
                {"id", id},
                {"result", starstudio::JsonValue::Object{{"ok", true}}},
            });
            break;
        }

        auto result = session.handleRpc(method, params);
        writeLine(starstudio::JsonValue::Object
        {
            {"jsonrpc", "2.0"},
            {"id", id},
            {"result", std::move(result)},
        });
    }

    return 0;
}
