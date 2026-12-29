/*
    SPDX-FileCopyrightText: 2026 Star Studio contributors
    SPDX-License-Identifier: AGPL-3.0-or-later
*/

#pragma once

#include <atomic>
#include <cstdint>
#include <expected>
#include <filesystem>
#include <functional>
#include <map>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

namespace starstudio
{

struct IndiPropertySnapshot
{
    std::string device;
    std::string name;
    std::string kind; // "switch", "number", "text", "light", "blob"
    std::string state; // "Idle", "Ok", "Busy", "Alert"
    std::map<std::string, std::string> values;
};

struct IndiBlobPayload
{
    std::string device;
    std::string property;
    std::string element;
    std::string format;
    std::vector<uint8_t> bytes;
};

class IndiClient
{
    public:
        using PropertyCallback = std::function<void(const IndiPropertySnapshot &)>;
        using BlobCallback = std::function < void(IndiBlobPayload &&) >;
        using DisconnectCallback = std::function<void(const std::string &reason)>;

        IndiClient() = default;
        ~IndiClient();

        IndiClient(const IndiClient &) = delete;
        IndiClient &operator=(const IndiClient &) = delete;

        void setPropertyCallback(PropertyCallback cb);
        void setBlobCallback(BlobCallback cb);
        void setDisconnectCallback(DisconnectCallback cb);

        [[nodiscard]] std::expected<int, std::string> startManagedSimulators(
            const std::filesystem::path &indiBinDir,
            const std::vector<std::string> &drivers);

        [[nodiscard]] std::expected<void, std::string> connectToServer(std::string_view host, int port);
        void stop();

        [[nodiscard]] bool isServerConnected() const
        {
            return m_connected.load();
        }
        [[nodiscard]] int serverPort() const
        {
            return m_port;
        }

        [[nodiscard]] bool sendRawXml(std::string_view xml);
        [[nodiscard]] bool sendGetProperties(std::string_view device = {});
        [[nodiscard]] bool sendEnableBlob(std::string_view device, std::string_view prop = {}, std::string_view mode = "Also");
        [[nodiscard]] bool sendSwitch(std::string_view device, std::string_view prop, std::string_view elem, bool on);
        [[nodiscard]] bool sendNumber(std::string_view device, std::string_view prop,
                                      const std::vector<std::pair<std::string, double>> &elements);

        [[nodiscard]] std::optional<IndiPropertySnapshot> property(std::string_view device, std::string_view name) const;
        [[nodiscard]] std::vector<IndiPropertySnapshot> propertiesForDevice(std::string_view device) const;

    private:
        void readerLoop();
        void processXmlBuffer(std::string &buffer);
        void handleVectorBlock(std::string_view tagName, std::string_view openAttrs, std::string_view body);
        static std::string extractAttr(std::string_view attrs, std::string_view key);
        static std::vector<uint8_t> decodeBase64(std::string_view text);
        static std::expected<std::vector<uint8_t>, std::string> inflateZlib(const std::vector<uint8_t> &input);

        mutable std::mutex m_mutex;
        std::mutex m_writeMutex;
        std::map<std::string, std::map<std::string, IndiPropertySnapshot>> m_properties;

        PropertyCallback m_onProperty;
        BlobCallback m_onBlob;
        DisconnectCallback m_onDisconnect;

        int m_socketFd = -1;
        int m_port = 0;
        int m_serverPid = -1;
        std::atomic<bool> m_running{false};
        std::atomic<bool> m_connected{false};
        std::thread m_readerThread;
};

} // namespace starstudio
