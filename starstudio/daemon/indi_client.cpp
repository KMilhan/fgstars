/*
    SPDX-FileCopyrightText: 2026 Star Studio contributors
    SPDX-License-Identifier: AGPL-3.0-or-later
*/

#include "indi_client.hpp"

#include <arpa/inet.h>
#include <cerrno>
#include <chrono>
#include <csignal>
#include <cstring>
#include <fcntl.h>
#include <format>
#include <netinet/in.h>
#include <poll.h>
#include <sys/prctl.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#include <zlib.h>

namespace starstudio
{
namespace
{
std::expected<int, std::string> pickEphemeralPort()
{
    const int fd = ::socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0)
        return std::unexpected(std::format("socket() failed: {}", std::strerror(errno)));

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    addr.sin_port = 0;

    if (::bind(fd, reinterpret_cast<sockaddr *>(&addr), sizeof(addr)) < 0)
    {
        const int err = errno;
        ::close(fd);
        return std::unexpected(std::format("bind() failed: {}", std::strerror(err)));
    }

    socklen_t len = sizeof(addr);
    if (::getsockname(fd, reinterpret_cast<sockaddr *>(&addr), &len) < 0)
    {
        const int err = errno;
        ::close(fd);
        return std::unexpected(std::format("getsockname() failed: {}", std::strerror(err)));
    }

    const int port = ntohs(addr.sin_port);
    ::close(fd);
    return port;
}

std::string_view trimWs(std::string_view sv)
{
    while (!sv.empty() && (sv.front() == ' ' || sv.front() == '\t' || sv.front() == '\r' || sv.front() == '\n'))
        sv.remove_prefix(1);
    while (!sv.empty() && (sv.back() == ' ' || sv.back() == '\t' || sv.back() == '\r' || sv.back() == '\n'))
        sv.remove_suffix(1);
    return sv;
}

std::string xmlEscapeAttr(std::string_view text)
{
    std::string out;
    out.reserve(text.size());
    for (const char c : text)
    {
        switch (c)
        {
            case '&':
                out += "&amp;";
                break;
            case '<':
                out += "&lt;";
                break;
            case '>':
                out += "&gt;";
                break;
            case '"':
                out += "&quot;";
                break;
            case '\'':
                out += "&apos;";
                break;
            default:
                out.push_back(c);
                break;
        }
    }
    return out;
}

std::string kindFromVectorTag(std::string_view tag)
{
    if (tag.contains("Switch"))
        return "switch";
    if (tag.contains("Number"))
        return "number";
    if (tag.contains("Text"))
        return "text";
    if (tag.contains("Light"))
        return "light";
    if (tag.contains("BLOB"))
        return "blob";
    return {};
}
} // namespace

IndiClient::~IndiClient()
{
    stop();
}

void IndiClient::setPropertyCallback(PropertyCallback cb)
{
    std::lock_guard lock(m_mutex);
    m_onProperty = std::move(cb);
}

void IndiClient::setBlobCallback(BlobCallback cb)
{
    std::lock_guard lock(m_mutex);
    m_onBlob = std::move(cb);
}

void IndiClient::setDisconnectCallback(DisconnectCallback cb)
{
    std::lock_guard lock(m_mutex);
    m_onDisconnect = std::move(cb);
}

std::expected<int, std::string> IndiClient::startManagedSimulators(
    const std::filesystem::path &indiBinDir,
    const std::vector<std::string> &drivers)
{
    stop();

    const auto indiServerPath = indiBinDir / "indiserver";
    if (!std::filesystem::exists(indiServerPath))
        return std::unexpected(std::format("indiserver not found at {}", indiServerPath.string()));

    auto port = pickEphemeralPort();
    if (!port)
        return std::unexpected(port.error());

    std::vector<std::string> argStorage;
    argStorage.push_back(indiServerPath.string());
    argStorage.push_back("-p");
    argStorage.push_back(std::to_string(*port));
    for (const auto &drv : drivers)
    {
        const auto driverPath = indiBinDir / drv;
        if (std::filesystem::exists(driverPath))
            argStorage.push_back(driverPath.string());
        else
            argStorage.push_back(drv);
    }

    std::vector<char *> argv;
    argv.reserve(argStorage.size() + 1);
    for (auto &arg : argStorage)
        argv.push_back(arg.data());
    argv.push_back(nullptr);

    const std::string binDirStr = indiBinDir.string();
    const std::string libDirStr = (indiBinDir.parent_path() / "lib").string();
    const std::string dataDirStr = (indiBinDir.parent_path() / "share" / "indi").string();

    const pid_t pid = ::fork();
    if (pid < 0)
        return std::unexpected(std::format("fork() failed: {}", std::strerror(errno)));

    if (pid == 0)
    {
        ::prctl(PR_SET_PDEATHSIG, SIGTERM);
        const int devNull = ::open("/dev/null", O_RDWR);
        if (devNull >= 0)
        {
            ::dup2(devNull, STDIN_FILENO);
            ::dup2(devNull, STDOUT_FILENO);
            ::dup2(devNull, STDERR_FILENO);
            if (devNull > STDERR_FILENO)
                ::close(devNull);
        }

        const char *oldPath = std::getenv("PATH");
        const std::string newPath = oldPath ? std::format("{}:{}", binDirStr, oldPath) : binDirStr;
        ::setenv("PATH", newPath.c_str(), 1);
        const char *oldLd = std::getenv("LD_LIBRARY_PATH");
        const std::string newLd = oldLd ? std::format("{}:{}", libDirStr, oldLd) : libDirStr;
        ::setenv("LD_LIBRARY_PATH", newLd.c_str(), 1);
        ::setenv("INDIDATA", dataDirStr.c_str(), 1);

        ::execv(indiServerPath.c_str(), argv.data());
        ::_exit(127);
    }

    m_serverPid = pid;
    m_port = *port;

    // Wait briefly until indiserver accepts TCP connections.
    for (int attempt = 0; attempt < 50; ++attempt)
    {
        if (auto conn = connectToServer("127.0.0.1", *port); conn)
            return *port;
        std::this_thread::sleep_for(std::chrono::milliseconds(60));
    }

    stop();
    return std::unexpected(std::format("indiserver started on port {} but did not accept connections", *port));
}

std::expected<void, std::string> IndiClient::connectToServer(std::string_view host, int port)
{
    const int fd = ::socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0)
        return std::unexpected(std::format("socket() failed: {}", std::strerror(errno)));

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(static_cast<uint16_t>(port));
    const std::string hostStr(host);
    if (::inet_pton(AF_INET, hostStr.c_str(), &addr.sin_addr) != 1)
    {
        ::close(fd);
        return std::unexpected(std::format("invalid IPv4 host: {}", host));
    }

    if (::connect(fd, reinterpret_cast<sockaddr *>(&addr), sizeof(addr)) < 0)
    {
        const int err = errno;
        ::close(fd);
        return std::unexpected(std::format("connect({}:{}) failed: {}", host, port, std::strerror(err)));
    }

    m_socketFd = fd;
    m_port = port;
    m_connected.store(true);
    m_running.store(true);
    m_readerThread = std::thread(&IndiClient::readerLoop, this);
    (void)sendGetProperties();
    return {};
}

void IndiClient::stop()
{
    m_running.store(false);
    m_connected.store(false);

    if (m_socketFd >= 0)
    {
        ::shutdown(m_socketFd, SHUT_RDWR);
        ::close(m_socketFd);
        m_socketFd = -1;
    }

    if (m_readerThread.joinable())
        m_readerThread.join();

    if (m_serverPid > 0)
    {
        ::kill(m_serverPid, SIGTERM);
        int status = 0;
        for (int i = 0; i < 20; ++i)
        {
            if (::waitpid(m_serverPid, &status, WNOHANG) == m_serverPid)
            {
                m_serverPid = -1;
                break;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(25));
        }
        if (m_serverPid > 0)
        {
            ::kill(m_serverPid, SIGKILL);
            ::waitpid(m_serverPid, &status, 0);
            m_serverPid = -1;
        }
    }

    std::lock_guard lock(m_mutex);
    m_properties.clear();
}

bool IndiClient::sendRawXml(std::string_view xml)
{
    std::lock_guard lock(m_writeMutex);
    if (m_socketFd < 0 || !m_connected.load())
        return false;

    size_t sent = 0;
    while (sent < xml.size())
    {
        const ssize_t n = ::send(m_socketFd, xml.data() + sent, xml.size() - sent, MSG_NOSIGNAL);
        if (n <= 0)
            return false;
        sent += static_cast<size_t>(n);
    }
    return true;
}

bool IndiClient::sendGetProperties(std::string_view device)
{
    if (device.empty())
        return sendRawXml("<getProperties version='1.7'/>\n");
    return sendRawXml(std::format("<getProperties version='1.7' device='{}'/>\n", xmlEscapeAttr(device)));
}

bool IndiClient::sendEnableBlob(std::string_view device, std::string_view prop, std::string_view mode)
{
    if (prop.empty())
        return sendRawXml(std::format("<enableBLOB device='{}'>{}</enableBLOB>\n", xmlEscapeAttr(device), mode));
    return sendRawXml(std::format("<enableBLOB device='{}' name='{}'>{}</enableBLOB>\n",
                                  xmlEscapeAttr(device), xmlEscapeAttr(prop), mode));
}

bool IndiClient::sendSwitch(std::string_view device, std::string_view prop, std::string_view elem, bool on)
{
    return sendRawXml(std::format(
                          "<newSwitchVector device='{}' name='{}'><oneSwitch name='{}'>{}</oneSwitch></newSwitchVector>\n",
                          xmlEscapeAttr(device), xmlEscapeAttr(prop), xmlEscapeAttr(elem), on ? "On" : "Off"));
}

bool IndiClient::sendNumber(std::string_view device, std::string_view prop,
                            const std::vector<std::pair<std::string, double>> &elements)
{
    std::string xml = std::format("<newNumberVector device='{}' name='{}'>",
                                  xmlEscapeAttr(device), xmlEscapeAttr(prop));
    for (const auto &[elem, val] : elements)
        xml += std::format("<oneNumber name='{}'>{:.6f}</oneNumber>", xmlEscapeAttr(elem), val);
    xml += "</newNumberVector>\n";
    return sendRawXml(xml);
}

std::optional<IndiPropertySnapshot> IndiClient::property(std::string_view device, std::string_view name) const
{
    std::lock_guard lock(m_mutex);
    const auto devIt = m_properties.find(std::string(device));
    if (devIt == m_properties.end())
        return std::nullopt;
    const auto propIt = devIt->second.find(std::string(name));
    if (propIt == devIt->second.end())
        return std::nullopt;
    return propIt->second;
}

std::vector<IndiPropertySnapshot> IndiClient::propertiesForDevice(std::string_view device) const
{
    std::lock_guard lock(m_mutex);
    std::vector<IndiPropertySnapshot> out;
    const auto devIt = m_properties.find(std::string(device));
    if (devIt == m_properties.end())
        return out;
    out.reserve(devIt->second.size());
    for (const auto &[_, prop] : devIt->second)
        out.push_back(prop);
    return out;
}

void IndiClient::readerLoop()
{
    std::string buffer;
    buffer.reserve(65536);
    std::vector<char> chunk(32768);

    while (m_running.load())
    {
        pollfd pfd{};
        pfd.fd = m_socketFd;
        pfd.events = POLLIN;
        const int prc = ::poll(&pfd, 1, 200);
        if (prc < 0)
        {
            if (errno == EINTR)
                continue;
            break;
        }
        if (prc == 0)
            continue;

        const ssize_t n = ::recv(m_socketFd, chunk.data(), chunk.size(), 0);
        if (n <= 0)
            break;

        buffer.append(chunk.data(), static_cast<size_t>(n));
        processXmlBuffer(buffer);
    }

    const bool wasRunning = m_running.load();
    m_connected.store(false);
    if (wasRunning)
    {
        DisconnectCallback cb;
        {
            std::lock_guard lock(m_mutex);
            cb = m_onDisconnect;
        }
        if (cb)
            cb("Connection to INDI server closed unexpectedly");
    }
}

void IndiClient::processXmlBuffer(std::string &buffer)
{
    size_t pos = 0;
    while (pos < buffer.size())
    {
        const size_t open = buffer.find('<', pos);
        if (open == std::string::npos)
        {
            buffer.clear();
            return;
        }
        if (open > pos)
            pos = open;

        const size_t openEnd = buffer.find('>', open);
        if (openEnd == std::string::npos)
            break;

        const std::string_view openTag(buffer.data() + open + 1, openEnd - open - 1);
        if (openTag.empty() || openTag.front() == '?' || openTag.front() == '!' || openTag.front() == '/')
        {
            pos = openEnd + 1;
            continue;
        }

        const bool selfClosing = !openTag.empty() && openTag.back() == '/';
        size_t nameEnd = 0;
        while (nameEnd < openTag.size() && openTag[nameEnd] != ' ' && openTag[nameEnd] != '\t' &&
                openTag[nameEnd] != '\r' && openTag[nameEnd] != '\n' && openTag[nameEnd] != '/')
        {
            ++nameEnd;
        }
        const std::string_view tagName = openTag.substr(0, nameEnd);
        const std::string_view attrs = openTag.substr(nameEnd);

        if (selfClosing)
        {
            pos = openEnd + 1;
            continue;
        }

        const std::string closeToken = std::format("</{}>", tagName);
        const size_t closePos = buffer.find(closeToken, openEnd + 1);
        if (closePos == std::string::npos)
            break;

        const std::string_view body(buffer.data() + openEnd + 1, closePos - (openEnd + 1));
        if (tagName.ends_with("Vector"))
            handleVectorBlock(tagName, attrs, body);

        pos = closePos + closeToken.size();
    }

    if (pos > 0)
        buffer.erase(0, pos);
}

std::string IndiClient::extractAttr(std::string_view attrs, std::string_view key)
{
    size_t pos = 0;
    while (pos < attrs.size())
    {
        const size_t found = attrs.find(key, pos);
        if (found == std::string_view::npos)
            return {};
        const bool boundaryBefore = (found == 0 || attrs[found - 1] == ' ' || attrs[found - 1] == '\t' ||
                                     attrs[found - 1] == '\n' || attrs[found - 1] == '\r');
        size_t eq = found + key.size();
        while (eq < attrs.size() && (attrs[eq] == ' ' || attrs[eq] == '\t'))
            ++eq;
        if (!boundaryBefore || eq >= attrs.size() || attrs[eq] != '=')
        {
            pos = found + key.size();
            continue;
        }
        ++eq;
        while (eq < attrs.size() && (attrs[eq] == ' ' || attrs[eq] == '\t'))
            ++eq;
        if (eq >= attrs.size() || (attrs[eq] != '\'' && attrs[eq] != '"'))
            return {};
        const char quote = attrs[eq++];
        const size_t endQuote = attrs.find(quote, eq);
        if (endQuote == std::string_view::npos)
            return {};
        return std::string(attrs.substr(eq, endQuote - eq));
    }
    return {};
}

std::vector<uint8_t> IndiClient::decodeBase64(std::string_view text)
{
    static constexpr int8_t kTable[256] =
    {
        -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1,
        -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1,
        -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, 62, -1, -1, -1, 63,
        52, 53, 54, 55, 56, 57, 58, 59, 60, 61, -1, -1, -1, -1, -1, -1,
        -1, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14,
        15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, -1, -1, -1, -1, -1,
        -1, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40,
        41, 42, 43, 44, 45, 46, 47, 48, 49, 50, 51, -1, -1, -1, -1, -1,
        -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1,
        -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1,
        -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1,
        -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1,
        -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1,
        -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1,
        -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1,
        -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1,
    };

    std::vector<uint8_t> out;
    out.reserve((text.size() * 3) / 4);
    uint32_t acc = 0;
    int bits = -8;
    for (const unsigned char ch : text)
    {
        if (ch == '=')
            break;
        const int8_t val = kTable[ch];
        if (val < 0)
            continue;
        acc = (acc << 6) | static_cast<uint32_t>(val);
        bits += 6;
        if (bits >= 0)
        {
            out.push_back(static_cast<uint8_t>((acc >> bits) & 0xFF));
            bits -= 8;
        }
    }
    return out;
}

std::expected<std::vector<uint8_t>, std::string> IndiClient::inflateZlib(const std::vector<uint8_t> &input)
{
    z_stream zs{};
    if (inflateInit(&zs) != Z_OK)
        return std::unexpected("inflateInit failed");

    zs.next_in = const_cast<Bytef *>(reinterpret_cast<const Bytef *>(input.data()));
    zs.avail_in = static_cast<uInt>(input.size());

    std::vector<uint8_t> out;
    std::vector<uint8_t> chunk(65536);
    int ret = Z_OK;
    while (ret == Z_OK)
    {
        zs.next_out = chunk.data();
        zs.avail_out = static_cast<uInt>(chunk.size());
        ret = inflate(&zs, 0);
        const size_t produced = chunk.size() - zs.avail_out;
        out.insert(out.end(), chunk.begin(), chunk.begin() + static_cast<ptrdiff_t>(produced));
    }
    inflateEnd(&zs);
    if (ret != Z_STREAM_END)
        return std::unexpected(std::format("zlib inflate failed: {}", ret));
    return out;
}

void IndiClient::handleVectorBlock(std::string_view tagName, std::string_view openAttrs, std::string_view body)
{
    const std::string device = extractAttr(openAttrs, "device");
    const std::string propName = extractAttr(openAttrs, "name");
    const std::string state = extractAttr(openAttrs, "state");
    const std::string kind = kindFromVectorTag(tagName);
    if (device.empty() || propName.empty() || kind.empty())
        return;

    if (tagName == "setBLOBVector")
    {
        size_t p = 0;
        while (p < body.size())
        {
            const size_t start = body.find("<oneBLOB", p);
            if (start == std::string_view::npos)
                break;
            const size_t openEnd = body.find('>', start);
            if (openEnd == std::string_view::npos)
                break;
            const size_t close = body.find("</oneBLOB>", openEnd + 1);
            if (close == std::string_view::npos)
                break;

            const std::string_view bAttrs = body.substr(start + 8, openEnd - (start + 8));
            const std::string_view bData = body.substr(openEnd + 1, close - (openEnd + 1));

            IndiBlobPayload payload;
            payload.device = device;
            payload.property = propName;
            payload.element = extractAttr(bAttrs, "name");
            payload.format = extractAttr(bAttrs, "format");
            payload.bytes = decodeBase64(bData);

            if (payload.format.ends_with(".z"))
            {
                if (auto inflated = inflateZlib(payload.bytes); inflated)
                {
                    payload.bytes = std::move(*inflated);
                    payload.format.resize(payload.format.size() - 2);
                }
            }

            BlobCallback blobCb;
            {
                std::lock_guard lock(m_mutex);
                blobCb = m_onBlob;
            }
            if (blobCb && !payload.bytes.empty())
                blobCb(std::move(payload));

            p = close + 10;
        }
        return;
    }

    IndiPropertySnapshot snapshot;
    PropertyCallback propCb;
    {
        std::lock_guard lock(m_mutex);
        auto &stored = m_properties[device][propName];
        stored.device = device;
        stored.name = propName;
        stored.kind = kind;
        if (!state.empty())
            stored.state = state;

        size_t p = 0;
        while (p < body.size())
        {
            const size_t start = body.find('<', p);
            if (start == std::string_view::npos)
                break;
            const size_t openEnd = body.find('>', start);
            if (openEnd == std::string_view::npos)
                break;
            const std::string_view elemTag = body.substr(start + 1, openEnd - start - 1);
            if (elemTag.empty() || elemTag.front() == '/')
            {
                p = openEnd + 1;
                continue;
            }
            size_t nameEnd = 0;
            while (nameEnd < elemTag.size() && elemTag[nameEnd] != ' ' && elemTag[nameEnd] != '\t' && elemTag[nameEnd] != '/')
                ++nameEnd;
            const std::string_view subTag = elemTag.substr(0, nameEnd);
            const std::string elemName = extractAttr(elemTag.substr(nameEnd), "name");
            const std::string closeSub = std::format("</{}>", subTag);
            const size_t closePos = body.find(closeSub, openEnd + 1);
            if (closePos == std::string_view::npos)
            {
                p = openEnd + 1;
                continue;
            }
            if (!elemName.empty())
            {
                const std::string_view val = trimWs(body.substr(openEnd + 1, closePos - (openEnd + 1)));
                stored.values[elemName] = std::string(val);
            }
            p = closePos + closeSub.size();
        }
        snapshot = stored;
        propCb = m_onProperty;
    }

    if (propCb)
        propCb(snapshot);
}

} // namespace starstudio
