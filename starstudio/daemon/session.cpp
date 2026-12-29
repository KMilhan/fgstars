/*
    SPDX-FileCopyrightText: 2026 Star Studio contributors
    SPDX-License-Identifier: AGPL-3.0-or-later
*/

#include "session.hpp"

#include "fits_preview.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <format>
#include <fstream>
#include <thread>

namespace starstudio
{
namespace
{
double parseDoubleOr(const std::string &s, double fallback)
{
    try
    {
        return std::stod(s);
    }
    catch (...)
    {
        return fallback;
    }
}

JsonValue serializeDevice(const SessionDevice &dev)
{
    JsonValue::Array diagArr;
    for (const auto &d : dev.diagnostics)
    {
        diagArr.push_back(JsonValue::Object{
            {"label", d.label},
            {"value", d.value},
            {"changedFromDefault", d.changedFromDefault},
        });
    }
    return JsonValue::Object{
        {"role", dev.role},
        {"displayName", dev.displayName},
        {"indiDeviceName", dev.indiDeviceName},
        {"iconName", dev.iconName},
        {"connectionState", dev.connectionState},
        {"sessionState", dev.sessionState},
        {"statusSummary", dev.statusSummary},
        {"blockingReason", dev.blockingReason},
        {"lastKnownState", dev.lastKnownState},
        {"captureReady", dev.captureReady},
        {"diagnostics", std::move(diagArr)},
    };
}

JsonValue serializeFrame(const ReviewFrame &f)
{
    return JsonValue::Object{
        {"id", f.id},
        {"sequenceNumber", f.sequenceNumber},
        {"targetName", f.targetName},
        {"previewPath", f.previewPath},
        {"fitsPath", f.fitsPath},
        {"exposureSeconds", f.exposureSeconds},
        {"gain", f.gain},
        {"sensorTempC", f.sensorTempC},
        {"hasSensorTemp", f.hasSensorTemp},
        {"width", f.width},
        {"height", f.height},
        {"detectedStars", f.detectedStars},
        {"estimatedHfrPx", f.estimatedHfrPx},
        {"medianAdu", f.medianAdu},
        {"driftSummary", f.driftSummary},
        {"triage", f.triage},
    };
}
} // namespace

StudioSession::StudioSession(DaemonConfig config) : m_config(std::move(config))
{
    m_devices = {
        SessionDevice{
            .role = "camera",
            .displayName = "Camera",
            .indiDeviceName = "CCD Simulator",
            .iconName = "camera-photo-symbolic",
            .connectionState = "desired",
            .sessionState = "normal",
            .statusSummary = "Not connected",
            .blockingReason = {},
            .lastKnownState = {},
            .captureReady = false,
            .diagnostics = {},
        },
        SessionDevice{
            .role = "mount",
            .displayName = "Mount",
            .indiDeviceName = "Telescope Simulator",
            .iconName = "compass-symbolic",
            .connectionState = "desired",
            .sessionState = "normal",
            .statusSummary = "Not connected",
            .blockingReason = {},
            .lastKnownState = {},
            .captureReady = false,
            .diagnostics = {},
        },
        SessionDevice{
            .role = "focuser",
            .displayName = "Focuser",
            .indiDeviceName = "Focuser Simulator",
            .iconName = "zoom-in-symbolic",
            .connectionState = "desired",
            .sessionState = "normal",
            .statusSummary = "Not connected",
            .blockingReason = {},
            .lastKnownState = {},
            .captureReady = false,
            .diagnostics = {},
        },
        SessionDevice{
            .role = "filter-wheel",
            .displayName = "Filter Wheel",
            .indiDeviceName = "Filter Simulator",
            .iconName = "color-select-symbolic",
            .connectionState = "desired",
            .sessionState = "normal",
            .statusSummary = "Not connected",
            .blockingReason = {},
            .lastKnownState = {},
            .captureReady = false,
            .diagnostics = {},
        },
        SessionDevice{
            .role = "site",
            .displayName = "Site",
            .indiDeviceName = "GPS Simulator",
            .iconName = "find-location-symbolic",
            .connectionState = "desired",
            .sessionState = "normal",
            .statusSummary = "Saved coordinates (37.5° N, 127.0° E)",
            .blockingReason = {},
            .lastKnownState = {},
            .captureReady = false,
            .diagnostics = {
                {"Source", "Saved user location", false},
                {"Coordinates", "37.5° N, 127.0° E", false},
            },
        },
    };
}

StudioSession::~StudioSession()
{
    m_indi.stop();
}

void StudioSession::setNotifyCallback(NotifyCallback cb)
{
    std::lock_guard lock(m_mutex);
    m_notify = std::move(cb);
}

bool StudioSession::hasLiveIndiBinaries() const
{
    return !m_config.indiBinDir.empty() && std::filesystem::exists(m_config.indiBinDir / "indiserver");
}

int StudioSession::frameCount() const
{
    std::lock_guard lock(m_mutex);
    return static_cast<int>(m_frames.size());
}

void StudioSession::initialize()
{
    std::error_code ec;
    if (!m_config.cacheDir.empty())
        std::filesystem::create_directories(m_config.cacheDir, ec);

    const auto catalogPath = m_config.dataDir / "OpenNGC.kscat";
    (void)m_catalog.open(catalogPath);

    m_indi.setPropertyCallback([this](const IndiPropertySnapshot &prop) { onIndiProperty(prop); });
    m_indi.setBlobCallback([this](IndiBlobPayload &&blob) { onIndiBlob(std::move(blob)); });
    m_indi.setDisconnectCallback([this](const std::string &reason) { onIndiDisconnect(reason); });
}

SessionDevice *StudioSession::findDeviceLocked(std::string_view role)
{
    for (auto &dev : m_devices)
    {
        if (dev.role == role)
            return &dev;
    }
    return nullptr;
}

SessionDevice *StudioSession::findDeviceByIndiNameLocked(std::string_view indiName)
{
    for (auto &dev : m_devices)
    {
        if (dev.indiDeviceName == indiName)
            return &dev;
    }
    return nullptr;
}

void StudioSession::updateCameraDiagnosticsLocked(SessionDevice &camera)
{
    camera.diagnostics = {
        {"Sensor cooling", m_coolerEnabled ? std::format("Target {:.1f} °C (live {:.1f} °C)", m_targetTempC, m_liveTempC) : "Cooling off", m_coolerEnabled},
        {"Gain", std::to_string(m_requestedGain), m_requestedGain != 0},
        {"Driver", camera.indiDeviceName, false},
    };
}

void StudioSession::updateMountDiagnosticsLocked(SessionDevice &mount)
{
    mount.diagnostics = {
        {"Position", std::format("{} / {}", m_mountRaText, m_mountDecText), false},
        {"State", m_mountParked ? "Parked" : (m_mountTracking ? "Tracking sidereal" : "Idle"), false},
        {"Driver", mount.indiDeviceName, false},
    };
}

void StudioSession::ensureIndiRunningLocked()
{
    if (m_indi.isServerConnected())
        return;

    if (m_config.externalIndiPort.has_value())
    {
        if (auto res = m_indi.connectToServer("127.0.0.1", *m_config.externalIndiPort); res)
        {
            m_indiStarted = true;
            m_indiPort = *m_config.externalIndiPort;
            m_bannerText.clear();
        }
        else
        {
            m_bannerText = res.error();
        }
        return;
    }

    if (!hasLiveIndiBinaries())
    {
        m_bannerText = "INDI runtime not found in bundle; run `zig build indi-runtime` to enable live simulators.";
        return;
    }

    const std::vector<std::string> drivers = {
        "indi_simulator_ccd",
        "indi_simulator_telescope",
        "indi_simulator_focus",
        "indi_simulator_wheel",
        "indi_simulator_gps",
    };

    if (auto port = m_indi.startManagedSimulators(m_config.indiBinDir, drivers); port)
    {
        m_indiStarted = true;
        m_indiPort = *port;
        m_bannerText.clear();
    }
    else
    {
        m_bannerText = port.error();
    }
}

void StudioSession::connectRoleLocked(std::string_view role)
{
    auto *dev = findDeviceLocked(role);
    if (!dev)
        return;

    ensureIndiRunningLocked();
    if (!m_indi.isServerConnected())
    {
        dev->connectionState = "problem";
        dev->blockingReason = m_bannerText.empty() ? "Device service is unavailable." : m_bannerText;
        dev->statusSummary = "Needs attention";
        return;
    }

    dev->connectionState = "connecting";
    dev->sessionState = "normal";
    dev->blockingReason.clear();
    dev->statusSummary = "Connecting…";

    (void)m_indi.sendGetProperties(dev->indiDeviceName);
    (void)m_indi.sendSwitch(dev->indiDeviceName, "CONNECTION", "CONNECT", true);
    if (dev->role == "camera")
    {
        (void)m_indi.sendEnableBlob(dev->indiDeviceName, "CCD1", "Also");
        updateCameraDiagnosticsLocked(*dev);
    }
    else if (dev->role == "mount")
    {
        updateMountDiagnosticsLocked(*dev);
    }
}

void StudioSession::disconnectRoleLocked(std::string_view role)
{
    auto *dev = findDeviceLocked(role);
    if (!dev)
        return;

    if (m_indi.isServerConnected())
        (void)m_indi.sendSwitch(dev->indiDeviceName, "CONNECTION", "DISCONNECT", true);

    dev->connectionState = "desired";
    dev->sessionState = "normal";
    dev->blockingReason.clear();
    dev->captureReady = false;
    dev->statusSummary = "Disconnected";

    if (dev->role == "camera")
    {
        m_captureState = "waiting-for-camera";
        m_captureStatusText = "Connect your camera to capture a preview.";
        m_waitReason.clear();
    }
}

void StudioSession::onIndiProperty(const IndiPropertySnapshot &prop)
{
    bool changed = false;
    {
        std::lock_guard lock(m_mutex);
        auto *dev = findDeviceByIndiNameLocked(prop.device);
        if (!dev)
            return;

        if (prop.name == "CONNECTION")
        {
            const auto it = prop.values.find("CONNECT");
            const bool isConnected = (it != prop.values.end() && it->second == "On");
            if (isConnected)
            {
                if (dev->connectionState != "connected")
                {
                    dev->connectionState = "connected";
                    dev->sessionState = "normal";
                    dev->blockingReason.clear();
                    changed = true;
                    if (dev->role == "camera")
                    {
                        dev->captureReady = true;
                        dev->statusSummary = std::format("Ready · {:.1f} °C · Gain {}", m_liveTempC, m_requestedGain);
                        (void)m_indi.sendEnableBlob(dev->indiDeviceName, "CCD1", "Also");
                        // Configure default simulated optics (120 mm f/7.5 APO, matched to Focuser Simulator default 50000)
                        // so CCD Simulator renders real plate-solvable starfields instead of dividing by focal length 0.
                        (void)m_indi.sendNumber(dev->indiDeviceName, "SCOPE_INFO", {
                            {"FOCAL_LENGTH", 900.0},
                            {"APERTURE", 120.0},
                        });
                        (void)m_indi.sendNumber(dev->indiDeviceName, "SIM_FOCUSING", {
                            {"SIM_FOCUS_POSITION", static_cast<double>(m_focuserPosition)},
                            {"SIM_FOCUS_MAX", 100000.0},
                            {"SIM_SEEING", 3.2},
                        });
                        if (m_requestedGain > 0)
                            (void)m_indi.sendNumber(dev->indiDeviceName, "CCD_GAIN", {{"GAIN", static_cast<double>(m_requestedGain)}});
                        if (m_captureState == "waiting-for-camera")
                        {
                            m_captureState = "ready";
                            m_captureStatusText = "Camera ready. Capture a preview frame.";
                        }
                        updateCameraDiagnosticsLocked(*dev);
                    }
                    else if (dev->role == "mount")
                    {
                        dev->statusSummary = m_mountParked ? "Parked" : "Tracking sidereal";
                        updateMountDiagnosticsLocked(*dev);
                    }
                    else if (dev->role == "focuser")
                    {
                        dev->statusSummary = std::format("Position {}", m_focuserPosition);
                    }
                    else if (dev->role == "filter-wheel")
                    {
                        dev->statusSummary = "Filter slot 1 (Luminance)";
                    }
                    else if (dev->role == "site")
                    {
                        dev->statusSummary = "Live GPS fix";
                    }
                }
            }
            else if (dev->connectionState == "connected")
            {
                dev->connectionState = "desired";
                dev->captureReady = false;
                dev->statusSummary = "Not connected";
                if (dev->role == "camera")
                {
                    m_captureState = "waiting-for-camera";
                    m_captureStatusText = "Connect your camera to capture a preview.";
                }
                changed = true;
            }
        }
        else if (dev->role == "camera" && prop.name == "CCD_TEMPERATURE")
        {
            if (const auto it = prop.values.find("CCD_TEMPERATURE_VALUE"); it != prop.values.end())
            {
                m_liveTempC = parseDoubleOr(it->second, m_liveTempC);
                if (dev->connectionState == "connected")
                    dev->statusSummary = std::format("Ready · {:.1f} °C · Gain {}", m_liveTempC, m_requestedGain);
                updateCameraDiagnosticsLocked(*dev);
                changed = true;
            }
        }
        else if (dev->role == "camera" && prop.name == "CCD_GAIN")
        {
            if (const auto it = prop.values.find("GAIN"); it != prop.values.end())
            {
                m_requestedGain = static_cast<int>(std::round(parseDoubleOr(it->second, m_requestedGain)));
                updateCameraDiagnosticsLocked(*dev);
                changed = true;
            }
        }
        else if (dev->role == "camera" && prop.name == "CCD_EXPOSURE")
        {
            if (prop.state == "Busy")
            {
                const auto it = prop.values.find("CCD_EXPOSURE_VALUE");
                const double rem = it != prop.values.end() ? parseDoubleOr(it->second, 0.0) : 0.0;
                m_captureState = "running";
                m_waitReason = std::format("Exposing ({:.1f} s remaining)", rem);
                m_captureStatusText = m_waitReason;
                changed = true;
            }
            else if (prop.state == "Alert")
            {
                m_captureState = "failed";
                m_waitReason.clear();
                m_captureStatusText = "Camera exposure reported an error; previous frames remain visible.";
                changed = true;
            }
        }
        else if (dev->role == "mount" && prop.name == "EQUATORIAL_EOD_COORD")
        {
            const auto raIt = prop.values.find("RA");
            const auto decIt = prop.values.find("DEC");
            if (raIt != prop.values.end() && decIt != prop.values.end())
            {
                const double raHours = parseDoubleOr(raIt->second, 0.0);
                const double decDeg = parseDoubleOr(decIt->second, 0.0);
                m_mountRaText = CatalogStore::formatRa(raHours * 15.0);
                m_mountDecText = CatalogStore::formatDec(decDeg);
                if (dev->connectionState == "connected")
                {
                    if (prop.state == "Busy")
                        dev->statusSummary = std::format("Slewing · {} {}", m_mountRaText, m_mountDecText);
                    else
                        dev->statusSummary = m_mountParked ? "Parked" : std::format("Tracking · {} {}", m_mountRaText, m_mountDecText);
                }
                updateMountDiagnosticsLocked(*dev);
                changed = true;
            }
        }
        else if (dev->role == "mount" && prop.name == "TELESCOPE_PARK")
        {
            if (const auto it = prop.values.find("PARK"); it != prop.values.end())
            {
                m_mountParked = (it->second == "On");
                if (dev->connectionState == "connected")
                    dev->statusSummary = m_mountParked ? "Parked" : std::format("Tracking · {} {}", m_mountRaText, m_mountDecText);
                updateMountDiagnosticsLocked(*dev);
                changed = true;
            }
        }
        else if (dev->role == "focuser" && prop.name == "ABS_FOCUS_POSITION")
        {
            if (const auto it = prop.values.find("FOCUS_ABSOLUTE_POSITION"); it != prop.values.end())
            {
                m_focuserPosition = static_cast<int>(std::round(parseDoubleOr(it->second, m_focuserPosition)));
                if (dev->connectionState == "connected")
                    dev->statusSummary = std::format("Position {}", m_focuserPosition);
                dev->diagnostics = {
                    {"Position", std::to_string(m_focuserPosition), false},
                    {"Driver", dev->indiDeviceName, false},
                };
                changed = true;
            }
        }
        else if (dev->role == "filter-wheel" && prop.name == "FILTER_SLOT")
        {
            if (const auto it = prop.values.find("FILTER_SLOT_VALUE"); it != prop.values.end())
            {
                const int slot = static_cast<int>(std::round(parseDoubleOr(it->second, 1.0)));
                if (dev->connectionState == "connected")
                    dev->statusSummary = std::format("Slot {}", slot);
                dev->diagnostics = {
                    {"Active slot", std::to_string(slot), false},
                    {"Driver", dev->indiDeviceName, false},
                };
                changed = true;
            }
        }
        else if (dev->role == "site" && prop.name == "GEOGRAPHIC_COORD")
        {
            const auto latIt = prop.values.find("LAT");
            const auto lonIt = prop.values.find("LONG");
            if (latIt != prop.values.end() && lonIt != prop.values.end())
            {
                const double lat = parseDoubleOr(latIt->second, 0.0);
                const double lon = parseDoubleOr(lonIt->second, 0.0);
                dev->statusSummary = std::format("Live location ({:.2f}°, {:.2f}°)", lat, lon);
                dev->diagnostics = {
                    {"Source", "Live GPS receiver", true},
                    {"Coordinates", std::format("{:.4f}°, {:.4f}°", lat, lon), false},
                };
                changed = true;
            }
        }
    }

    if (changed)
        emitStateChanged();
}

void StudioSession::onIndiBlob(IndiBlobPayload &&blob)
{
    int seq = 0;
    std::filesystem::path fitsPath;
    std::filesystem::path pngPath;
    std::string targetName;
    double fallbackExposure = 0.0;
    int fallbackGain = 0;

    {
        std::lock_guard lock(m_mutex);
        seq = m_nextFrameSeq++;
        fitsPath = m_config.cacheDir / std::format("frame-{:04d}.fits", seq);
        pngPath = m_config.cacheDir / std::format("frame-{:04d}.png", seq);
        targetName = m_selectedTarget ? m_selectedTarget->name : "Preview";
        fallbackExposure = m_requestedExposure;
        fallbackGain = m_requestedGain;
    }

    {
        std::ofstream out(fitsPath, std::ios::binary | std::ios::trunc);
        if (out)
            out.write(reinterpret_cast<const char *>(blob.bytes.data()), static_cast<std::streamsize>(blob.bytes.size()));
    }

    auto metrics = renderFitsBufferToPng(blob.bytes, pngPath, 1600);
    if (!metrics)
    {
        {
            std::lock_guard lock(m_mutex);
            m_captureState = "failed";
            m_waitReason.clear();
            m_captureStatusText = std::format("Preview decode failed: {}", metrics.error());
        }
        emitStateChanged();
        return;
    }

    bool notifyUnseen = false;
    int totalFrames = 0;
    {
        std::lock_guard lock(m_mutex);
        ReviewFrame frame;
        frame.id = std::format("frame-{:04d}", seq);
        frame.sequenceNumber = seq;
        frame.targetName = !metrics->objectName.empty() ? metrics->objectName : targetName;
        frame.previewPath = pngPath.string();
        frame.fitsPath = fitsPath.string();
        frame.exposureSeconds = metrics->exposureSeconds > 0.0 ? metrics->exposureSeconds : fallbackExposure;
        frame.gain = metrics->hasGain ? metrics->gain : fallbackGain;
        frame.sensorTempC = metrics->hasSensorTemp ? metrics->sensorTempC : m_liveTempC;
        frame.hasSensorTemp = metrics->hasSensorTemp;
        frame.width = metrics->width;
        frame.height = metrics->height;
        frame.detectedStars = metrics->detectedStars;
        frame.estimatedHfrPx = metrics->estimatedHfrPx;
        frame.medianAdu = metrics->medianAdu;
        frame.driftSummary = metrics->detectedStars > 0
                             ? std::format("{} stars · HFR {:.2f} px · Median {:.0f} ADU",
                                           metrics->detectedStars, metrics->estimatedHfrPx, metrics->medianAdu)
                             : std::format("No stars detected · Median {:.0f} ADU", metrics->medianAdu);

        m_frames.push_back(std::move(frame));
        totalFrames = static_cast<int>(m_frames.size());

        if (m_followLatest || m_selectedFrameIndex < 0)
        {
            m_selectedFrameIndex = totalFrames - 1;
            m_unseenLatestCount = 0;
        }
        else
        {
            ++m_unseenLatestCount;
            notifyUnseen = true;
        }

        m_captureState = "completed";
        m_waitReason.clear();
        m_captureStatusText = std::format("Captured frame {} ({}×{} · {:.1f} s)",
                                          totalFrames, metrics->width, metrics->height,
                                          m_frames.back().exposureSeconds);
    }

    emitStateChanged();
    if (notifyUnseen)
        emitToast(std::format("New frame {} arrived while inspecting history", totalFrames), "normal");
}

void StudioSession::onIndiDisconnect(const std::string &reason)
{
    {
        std::lock_guard lock(m_mutex);
        // Shared server loss is shown as session uncertainty while preserving last-known device states & frames.
        m_bannerText = reason;
        for (auto &dev : m_devices)
        {
            if (dev.connectionState == "connected" || dev.connectionState == "connecting")
            {
                dev.lastKnownState = dev.statusSummary;
                dev.sessionState = "uncertain";
                dev.statusSummary = "Session interrupted (last state preserved)";
            }
        }
        m_waitReason.clear();
    }
    emitStateChanged();
}

void StudioSession::emitStateChanged()
{
    NotifyCallback cb;
    JsonValue snap;
    {
        std::lock_guard lock(m_mutex);
        cb = m_notify;
    }
    if (!cb)
        return;
    snap = stateSnapshotJson();
    cb("event.stateChanged", snap);
}

void StudioSession::emitToast(std::string_view message, std::string_view priority)
{
    NotifyCallback cb;
    {
        std::lock_guard lock(m_mutex);
        cb = m_notify;
    }
    if (!cb)
        return;
    cb("event.toast", JsonValue::Object{
        {"message", std::string(message)},
        {"priority", std::string(priority)},
    });
}

JsonValue StudioSession::handleRpc(std::string_view method, const JsonValue &params)
{
    if (method == "session.getState")
        return stateSnapshotJson();

    if (method == "catalog.search")
    {
        const std::string query = params.stringField("query");
        const int limit = static_cast<int>(params.intField("limit").value_or(25));
        const auto items = m_catalog.search(query, limit);
        JsonValue::Array arr;
        arr.reserve(items.size());
        for (const auto &item : items)
        {
            arr.push_back(JsonValue::Object{
                {"name", item.name},
                {"longName", item.longName},
                {"catalogId", item.catalogId},
                {"typeLabel", item.typeLabel},
                {"raDeg", item.raDeg},
                {"decDeg", item.decDeg},
                {"magnitude", item.magnitude},
                {"raText", item.raText},
                {"decText", item.decText},
            });
        }
        return JsonValue::Object{{"items", std::move(arr)}};
    }

    if (method == "devices.connect")
    {
        const std::string role = params.stringField("role");
        {
            std::lock_guard lock(m_mutex);
            if (role.empty() || role == "all")
            {
                for (const auto &dev : m_devices)
                    connectRoleLocked(dev.role);
            }
            else
            {
                connectRoleLocked(role);
            }
        }
        return stateSnapshotJson();
    }

    if (method == "devices.disconnect")
    {
        const std::string role = params.stringField("role");
        {
            std::lock_guard lock(m_mutex);
            if (role.empty() || role == "all")
            {
                for (const auto &dev : m_devices)
                    disconnectRoleLocked(dev.role);
            }
            else
            {
                disconnectRoleLocked(role);
            }
        }
        return stateSnapshotJson();
    }

    if (method == "devices.setCamera")
    {
        {
            std::lock_guard lock(m_mutex);
            if (const auto cooler = params.boolField("coolerEnabled"))
                m_coolerEnabled = *cooler;
            if (const auto temp = params.numberField("targetTempC"))
                m_targetTempC = std::clamp(*temp, -40.0, 20.0);
            if (const auto gain = params.intField("gain"))
                m_requestedGain = static_cast<int>(std::clamp<int64_t>(*gain, 0, 500));

            if (auto *cam = findDeviceLocked("camera"))
            {
                if (cam->connectionState == "connected" && m_indi.isServerConnected())
                {
                    if (m_coolerEnabled)
                        (void)m_indi.sendNumber(cam->indiDeviceName, "CCD_TEMPERATURE", {{"CCD_TEMPERATURE_VALUE", m_targetTempC}});
                    (void)m_indi.sendNumber(cam->indiDeviceName, "CCD_GAIN", {{"GAIN", static_cast<double>(m_requestedGain)}});
                }
                updateCameraDiagnosticsLocked(*cam);
            }
        }
        return stateSnapshotJson();
    }

    if (method == "devices.setFocuser")
    {
        {
            std::lock_guard lock(m_mutex);
            if (const auto pos = params.intField("position"))
            {
                m_focuserPosition = static_cast<int>(std::clamp<int64_t>(*pos, 0, 100000));
                if (auto *foc = findDeviceLocked("focuser"); foc && foc->connectionState == "connected" && m_indi.isServerConnected())
                    (void)m_indi.sendNumber(foc->indiDeviceName, "ABS_FOCUS_POSITION", {{"FOCUS_ABSOLUTE_POSITION", static_cast<double>(m_focuserPosition)}});
            }
        }
        return stateSnapshotJson();
    }

    if (method == "session.selectTarget")
    {
        std::string selectedName;
        {
            std::lock_guard lock(m_mutex);
            SelectedTarget target;
            target.name = params.stringField("name");
            target.longName = params.stringField("longName");
            target.typeLabel = params.stringField("typeLabel", "Deep-Sky Object");
            target.raDeg = params.numberField("raDeg").value_or(0.0);
            target.decDeg = params.numberField("decDeg").value_or(0.0);
            target.magnitude = params.numberField("magnitude").value_or(99.0);
            target.raText = CatalogStore::formatRa(target.raDeg);
            target.decText = CatalogStore::formatDec(target.decDeg);
            selectedName = target.name;
            m_selectedTarget = std::move(target);
        }
        if (!selectedName.empty())
            emitToast(std::format("Selected target {}", selectedName));
        return stateSnapshotJson();
    }

    if (method == "mount.slew")
    {
        std::string toastMsg;
        {
            std::lock_guard lock(m_mutex);
            auto *mount = findDeviceLocked("mount");
            if (!mount || mount->connectionState != "connected")
            {
                m_bannerText = "Connect the mount before slewing to a target.";
            }
            else if (!m_selectedTarget && !params.numberField("raDeg").has_value())
            {
                m_bannerText = "Select a target before slewing the mount.";
            }
            else
            {
                const double raDeg = params.numberField("raDeg").value_or(m_selectedTarget->raDeg);
                const double decDeg = params.numberField("decDeg").value_or(m_selectedTarget->decDeg);
                const double raHours = std::fmod(raDeg + 360.0, 360.0) / 15.0;
                if (m_mountParked)
                {
                    (void)m_indi.sendSwitch(mount->indiDeviceName, "TELESCOPE_PARK", "UNPARK", true);
                    m_mountParked = false;
                }
                (void)m_indi.sendSwitch(mount->indiDeviceName, "ON_COORD_SET", "TRACK", true);
                (void)m_indi.sendNumber(mount->indiDeviceName, "EQUATORIAL_EOD_COORD", {{"RA", raHours}, {"DEC", decDeg}});
                mount->statusSummary = std::format("Slewing to {}…", m_selectedTarget ? m_selectedTarget->name : "coordinates");
                m_bannerText.clear();
                toastMsg = std::format("Slewing mount to {}", m_selectedTarget ? m_selectedTarget->name : "target");
            }
        }
        if (!toastMsg.empty())
            emitToast(toastMsg);
        return stateSnapshotJson();
    }

    if (method == "mount.setParked")
    {
        {
            std::lock_guard lock(m_mutex);
            const bool park = params.boolField("parked").value_or(true);
            if (auto *mount = findDeviceLocked("mount"); mount && mount->connectionState == "connected")
            {
                (void)m_indi.sendSwitch(mount->indiDeviceName, "TELESCOPE_PARK", park ? "PARK" : "UNPARK", true);
                m_mountParked = park;
                updateMountDiagnosticsLocked(*mount);
            }
        }
        return stateSnapshotJson();
    }

    if (method == "capture.preview")
    {
        {
            std::lock_guard lock(m_mutex);
            m_requestedExposure = std::clamp(params.numberField("exposureSeconds").value_or(m_requestedExposure), 0.05, 600.0);
            if (const auto gain = params.intField("gain"))
                m_requestedGain = static_cast<int>(std::clamp<int64_t>(*gain, 0, 500));

            auto *cam = findDeviceLocked("camera");
            if (!cam || !cam->captureReady || cam->connectionState != "connected")
            {
                m_captureState = "blocked";
                m_captureStatusText = "Connect a camera before capturing a preview.";
            }
            else if (cam->sessionState == "uncertain")
            {
                m_captureState = "blocked";
                m_captureStatusText = "Camera session interrupted. Reconnect without losing previous frames.";
            }
            else
            {
                m_captureState = "running";
                m_waitReason = std::format("Exposing {:.1f} s…", m_requestedExposure);
                m_captureStatusText = m_waitReason;
                m_bannerText.clear();
                (void)m_indi.sendEnableBlob(cam->indiDeviceName, "CCD1", "Also");
                (void)m_indi.sendNumber(cam->indiDeviceName, "CCD_GAIN", {{"GAIN", static_cast<double>(m_requestedGain)}});
                (void)m_indi.sendNumber(cam->indiDeviceName, "CCD_EXPOSURE", {{"CCD_EXPOSURE_VALUE", m_requestedExposure}});
            }
        }
        return stateSnapshotJson();
    }

    if (method == "capture.abort")
    {
        {
            std::lock_guard lock(m_mutex);
            if (auto *cam = findDeviceLocked("camera"); cam && cam->connectionState == "connected")
                (void)m_indi.sendSwitch(cam->indiDeviceName, "CCD_ABORT_EXPOSURE", "ABORT", true);
            m_captureState = "ready";
            m_waitReason.clear();
            m_captureStatusText = "Preview aborted.";
        }
        return stateSnapshotJson();
    }

    if (method == "review.select")
    {
        {
            std::lock_guard lock(m_mutex);
            if (!m_frames.empty())
            {
                const int idx = static_cast<int>(params.intField("index").value_or(m_selectedFrameIndex));
                m_selectedFrameIndex = std::clamp(idx, 0, static_cast<int>(m_frames.size()) - 1);
                if (m_selectedFrameIndex == static_cast<int>(m_frames.size()) - 1)
                {
                    m_followLatest = true;
                    m_unseenLatestCount = 0;
                }
                else
                {
                    m_followLatest = false;
                }
            }
        }
        return stateSnapshotJson();
    }

    if (method == "review.setFollowLatest")
    {
        {
            std::lock_guard lock(m_mutex);
            const bool follow = params.boolField("followLatest").value_or(true);
            m_followLatest = follow;
            if (follow && !m_frames.empty())
            {
                m_selectedFrameIndex = static_cast<int>(m_frames.size()) - 1;
                m_unseenLatestCount = 0;
            }
        }
        return stateSnapshotJson();
    }

    if (method == "review.mark")
    {
        std::string toastMsg;
        {
            std::lock_guard lock(m_mutex);
            const std::string frameId = params.stringField("frameId");
            const std::string triage = params.stringField("triage", "none");
            const std::string validTriage = (triage == "good" || triage == "bad") ? triage : "none";
            for (auto &f : m_frames)
            {
                if (f.id == frameId)
                {
                    f.triage = validTriage;
                    toastMsg = validTriage == "none"
                               ? std::format("Cleared review mark on frame {}", f.sequenceNumber)
                               : std::format("Marked frame {} as {} (non-destructive)", f.sequenceNumber,
                                             validTriage == "good" ? "Good" : "Bad");
                    break;
                }
            }
        }
        if (!toastMsg.empty())
            emitToast(toastMsg);
        return stateSnapshotJson();
    }

    return JsonValue::Object{{"error", std::format("unknown method: {}", method)}};
}

JsonValue StudioSession::stateSnapshotJson() const
{
    std::lock_guard lock(m_mutex);

    JsonValue::Array devArr;
    devArr.reserve(m_devices.size());
    int connectedCount = 0;
    bool cameraReady = false;
    for (const auto &dev : m_devices)
    {
        if (dev.connectionState == "connected")
            ++connectedCount;
        if (dev.role == "camera" && dev.captureReady && dev.connectionState == "connected" && dev.sessionState == "normal")
            cameraReady = true;
        devArr.push_back(serializeDevice(dev));
    }

    JsonValue::Array frameArr;
    frameArr.reserve(m_frames.size());
    for (const auto &f : m_frames)
        frameArr.push_back(serializeFrame(f));

    JsonValue targetJson = nullptr;
    if (m_selectedTarget)
    {
        targetJson = JsonValue::Object{
            {"name", m_selectedTarget->name},
            {"longName", m_selectedTarget->longName},
            {"typeLabel", m_selectedTarget->typeLabel},
            {"raDeg", m_selectedTarget->raDeg},
            {"decDeg", m_selectedTarget->decDeg},
            {"magnitude", m_selectedTarget->magnitude},
            {"raText", m_selectedTarget->raText},
            {"decText", m_selectedTarget->decText},
        };
    }

    return JsonValue::Object{
        {"schema", "starstudio.ipc.v1"},
        {"indiConnected", m_indi.isServerConnected()},
        {"indiPort", m_indiPort},
        {"catalogReady", m_catalog.isOpen()},
        {"connectedDeviceCount", connectedCount},
        {"totalDeviceCount", static_cast<int>(m_devices.size())},
        {"mountParked", m_mountParked},
        {"focuserPosition", m_focuserPosition},
        {"bannerText", m_bannerText},
        {"devices", std::move(devArr)},
        {"selectedTarget", std::move(targetJson)},
        {
            "capture",
            JsonValue::Object{
                {"state", m_captureState},
                {"previewAllowed", cameraReady},
                {"statusText", m_captureStatusText},
                {"waitReason", m_waitReason},
                {"exposureSeconds", m_requestedExposure},
                {"gain", m_requestedGain},
                {"coolerEnabled", m_coolerEnabled},
                {"targetTempC", m_targetTempC},
                {"liveTempC", m_liveTempC},
            }
        },
        {
            "review",
            JsonValue::Object{
                {"selectedIndex", m_selectedFrameIndex},
                {"followLatest", m_followLatest},
                {"unseenLatestCount", m_unseenLatestCount},
                {"frames", std::move(frameArr)},
            }
        },
    };
}

} // namespace starstudio
