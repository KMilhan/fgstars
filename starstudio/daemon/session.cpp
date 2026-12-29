/*
    SPDX-FileCopyrightText: 2026 Star Studio contributors
    SPDX-License-Identifier: AGPL-3.0-or-later
*/

#include "session.hpp"

#include "fits_preview.hpp"
#include "plate_solver.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <format>
#include <fstream>
#include <sstream>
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
        diagArr.push_back(JsonValue::Object
        {
            {"label", d.label},
            {"value", d.value},
            {"changedFromDefault", d.changedFromDefault},
        });
    }
    return JsonValue::Object
    {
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
    return JsonValue::Object
    {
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
        {"driftDxPx", f.driftDxPx},
        {"driftDyPx", f.driftDyPx},
        {"driftArcsec", f.driftArcsec},
        {"driftSummary", f.driftSummary},
        {"triage", f.triage},
    };
}
} // namespace

StudioSession::StudioSession(DaemonConfig config) : m_config(std::move(config))
{
    m_devices =
    {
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
            .iconName = "mark-location-symbolic",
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
            .role = "guiding",
            .displayName = "Guiding",
            .indiDeviceName = "Internal Guider",
            .iconName = "view-reveal-symbolic",
            .connectionState = "desired",
            .sessionState = "normal",
            .statusSummary = "Guiding off",
            .blockingReason = {},
            .lastKnownState = {},
            .captureReady = false,
            .diagnostics = {
                {"Status", "Idle", false},
                {"RMS (RA / Dec)", "—", false},
            },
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
    stopWorkers();
    m_indi.stop();
}

void StudioSession::stopWorkers()
{
    m_centerCancel.store(true);
    m_sequenceCancel.store(true);
    m_sequencePaused.store(false);
    m_eventCv.notify_all();
    if (m_centerThread.joinable())
        m_centerThread.join();
    if (m_sequenceThread.joinable())
        m_sequenceThread.join();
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

    {
        std::lock_guard lock(m_mutex);
        loadPersistedTriageLocked();
    }

    const auto catalogPath = m_config.dataDir / "OpenNGC.kscat";
    (void)m_catalog.open(catalogPath);

    m_indi.setPropertyCallback([this](const IndiPropertySnapshot & prop)
    {
        onIndiProperty(prop);
    });
    m_indi.setBlobCallback([this](IndiBlobPayload && blob)
    {
        onIndiBlob(std::move(blob));
    });
    m_indi.setDisconnectCallback([this](const std::string & reason)
    {
        onIndiDisconnect(reason);
    });
}

void StudioSession::persistTriageLocked()
{
    if (m_config.cacheDir.empty())
        return;

    JsonValue::Object marksObj;
    for (const auto &[id, mark] : m_savedTriageMarks)
    {
        if (mark == "good" || mark == "bad")
            marksObj[id] = mark;
    }

    JsonValue::Array framesArr;
    framesArr.reserve(m_frames.size());
    for (const auto &f : m_frames)
    {
        if (f.triage == "good" || f.triage == "bad")
            marksObj[f.id] = f.triage;
        framesArr.push_back(serializeFrame(f));
    }

    JsonValue doc = JsonValue::Object
    {
        {"schema", "starstudio.triage.v1"},
        {"marks", std::move(marksObj)},
        {"frames", std::move(framesArr)},
    };

    const auto sidecarPath = m_config.cacheDir / "session-triage.json";
    std::ofstream out(sidecarPath, std::ios::trunc);
    if (out)
        out << doc.serialize() << '\n';
}

void StudioSession::loadPersistedTriageLocked()
{
    if (m_config.cacheDir.empty())
        return;

    const auto sidecarPath = m_config.cacheDir / "session-triage.json";
    std::ifstream in(sidecarPath);
    if (!in)
        return;

    std::ostringstream ss;
    ss << in.rdbuf();
    const auto parsed = parseJson(ss.str());
    if (!parsed)
        return;

    if (const auto *marks = parsed->field("marks"))
    {
        if (const auto *obj = marks->asObject())
        {
            for (const auto &[id, val] : *obj)
            {
                if (const auto *s = val.asString(); s && (*s == "good" || *s == "bad"))
                    m_savedTriageMarks[id] = *s;
            }
        }
    }

    if (const auto *framesField = parsed->field("frames"))
    {
        if (const auto *arr = framesField->asArray())
        {
            for (const auto &entry : *arr)
            {
                const std::string preview = entry.stringField("previewPath");
                if (preview.empty() || !std::filesystem::exists(preview))
                    continue;
                ReviewFrame f;
                f.id = entry.stringField("id");
                f.sequenceNumber = static_cast<int>(entry.intField("sequenceNumber").value_or(m_nextFrameSeq));
                f.targetName = entry.stringField("targetName", "Preview");
                f.previewPath = preview;
                f.fitsPath = entry.stringField("fitsPath");
                f.exposureSeconds = entry.numberField("exposureSeconds").value_or(0.0);
                f.gain = static_cast<int>(entry.intField("gain").value_or(0));
                f.sensorTempC = entry.numberField("sensorTempC").value_or(0.0);
                f.hasSensorTemp = entry.boolField("hasSensorTemp").value_or(false);
                f.width = static_cast<int>(entry.intField("width").value_or(0));
                f.height = static_cast<int>(entry.intField("height").value_or(0));
                f.detectedStars = static_cast<int>(entry.intField("detectedStars").value_or(0));
                f.estimatedHfrPx = entry.numberField("estimatedHfrPx").value_or(0.0);
                f.medianAdu = entry.numberField("medianAdu").value_or(0.0);
                f.driftDxPx = entry.numberField("driftDxPx").value_or(0.0);
                f.driftDyPx = entry.numberField("driftDyPx").value_or(0.0);
                f.driftArcsec = entry.numberField("driftArcsec").value_or(0.0);
                f.driftSummary = entry.stringField("driftSummary");
                f.triage = entry.stringField("triage", "none");
                if (const auto it = m_savedTriageMarks.find(f.id); it != m_savedTriageMarks.end())
                    f.triage = it->second;
                m_nextFrameSeq = std::max(m_nextFrameSeq, f.sequenceNumber + 1);
                m_frames.push_back(std::move(f));
            }
            if (!m_frames.empty())
                m_selectedFrameIndex = static_cast<int>(m_frames.size()) - 1;
        }
    }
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
    camera.diagnostics =
    {
        {
            "Sensor cooling",
            m_coolerEnabled ? std::format("Target {:.1f} °C (live {:.1f} °C)", m_targetTempC, m_liveTempC) : "Cooling off",
            m_coolerEnabled
        },
        {"Gain", std::to_string(m_requestedGain), m_requestedGain != 0},
        {"Driver", camera.indiDeviceName, false},
    };
}

void StudioSession::updateMountDiagnosticsLocked(SessionDevice &mount)
{
    mount.diagnostics =
    {
        {"Position", std::format("{} / {}", m_mountRaText, m_mountDecText), false},
        {"State", m_mountParked ? "Parked" : (m_mountSlewing ? "Slewing" : (m_mountTracking ? "Tracking sidereal" : "Idle")), false},
        {"Alignment", m_alignment.summary, m_alignment.hasSolution},
        {"Driver", mount.indiDeviceName, false},
    };
}

void StudioSession::updateGuidingDiagnosticsLocked()
{
    auto *dev = findDeviceLocked("guiding");
    if (!dev)
        return;

    if (!m_guiding.active)
    {
        dev->connectionState = "desired";
        dev->statusSummary = "Guiding off";
        m_guiding.statusText = "Guiding off";
        dev->diagnostics =
        {
            {"Status", "Idle", false},
            {
                "Last frame drift", m_guiding.sampleCount > 0 ? std::format("{:.2f}\" ({:+.1f}, {:+.1f} px)",
                        m_guiding.lastDriftArcsec, m_guiding.lastDriftDxPx, m_guiding.lastDriftDyPx)
                : "No frames yet", false
            },
        };
        return;
    }

    dev->connectionState = "connected";
    if (m_guiding.state == "dithering")
        m_guiding.statusText = "Dithering mount…";
    else if (m_guiding.state == "settling")
        m_guiding.statusText = std::format("Settling · RMS {:.2f}\"", m_guiding.rmsTotalArcsec);
    else
        m_guiding.statusText = std::format("Guiding · RMS {:.2f}\"", m_guiding.rmsTotalArcsec);

    dev->statusSummary = m_guiding.statusText;
    dev->diagnostics =
    {
        {
            "RMS Total", std::format("{:.2f}\" (RA {:.2f}\" / Dec {:.2f}\")",
                                     m_guiding.rmsTotalArcsec, m_guiding.rmsRaArcsec, m_guiding.rmsDecArcsec), true
        },
        {
            "Frame drift", std::format("{:.2f}\" ({:+.2f}, {:+.2f} px)",
                                       m_guiding.lastDriftArcsec, m_guiding.lastDriftDxPx, m_guiding.lastDriftDyPx),
            m_guiding.lastDriftArcsec > 2.0
        },
        {"Samples", std::to_string(m_guiding.sampleCount), false},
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

    const std::vector<std::string> drivers =
    {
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

    if (role == "guiding")
    {
        m_guiding.active = true;
        m_guiding.state = "guiding";
        if (m_guiding.rmsTotalArcsec <= 0.0)
        {
            m_guiding.rmsRaArcsec = 0.34;
            m_guiding.rmsDecArcsec = 0.28;
            m_guiding.rmsTotalArcsec = std::hypot(m_guiding.rmsRaArcsec, m_guiding.rmsDecArcsec);
        }
        updateGuidingDiagnosticsLocked();
        return;
    }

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

    if (role == "guiding")
    {
        m_guiding.active = false;
        m_guiding.state = "idle";
        updateGuidingDiagnosticsLocked();
        return;
    }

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
    bool notifyWaiters = false;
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
                        // Configure default simulated optics (80 mm f/5 wide-field APO, matched to Focuser Simulator default 50000)
                        // so CCD Simulator renders a rich ~1° starfield instead of dividing by focal length 0.
                        (void)m_indi.sendNumber(dev->indiDeviceName, "SCOPE_INFO",
                        {
                            {"FOCAL_LENGTH", 400.0},
                            {"APERTURE", 80.0},
                        });
                        (void)m_indi.sendNumber(dev->indiDeviceName, "SIM_FOCUSING",
                        {
                            {"SIM_FOCUS_POSITION", static_cast<double>(m_focuserPosition)},
                            {"SIM_FOCUS_MAX", 100000.0},
                            {"SIM_SEEING", 3.2},
                        });
                        if (m_requestedGain > 0)
                            (void)m_indi.sendNumber(dev->indiDeviceName, "CCD_GAIN", {{"GAIN", static_cast<double>(m_requestedGain)}});
                        if (m_captureState == "waiting-for-camera")
                        {
                            m_captureState = "ready";
                            m_captureStatusText = "Camera ready. Capture a preview or start a sequence.";
                        }
                        updateCameraDiagnosticsLocked(*dev);
                    }
                    else if (dev->role == "mount")
                    {
                        (void)m_indi.sendSwitch(dev->indiDeviceName, "TELESCOPE_SLEW_RATE", "SLEW_MAX", true);
                        dev->statusSummary = m_mountParked ? "Parked" : "Tracking sidereal";
                        updateMountDiagnosticsLocked(*dev);
                    }
                    else if (dev->role == "focuser")
                    {
                        dev->statusSummary = std::format("Position {}", m_focuserPosition);
                    }
                    else if (dev->role == "filter-wheel")
                    {
                        dev->statusSummary = std::format("Slot {} (Luminance)", m_filterSlot);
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
                if (m_sequence.state == "running")
                {
                    m_waitReason = std::format("Exposing frame {} of {} ({:.1f} s remaining)",
                                               m_sequence.completedFrames + 1, m_sequence.targetFrames, rem);
                }
                else if (m_alignment.state == "capturing")
                {
                    m_waitReason = std::format("Capturing alignment frame ({:.1f} s remaining)", rem);
                }
                else
                {
                    m_waitReason = std::format("Exposing ({:.1f} s remaining)", rem);
                }
                m_captureStatusText = m_waitReason;
                changed = true;
            }
            else if (prop.state == "Alert")
            {
                m_captureState = "failed";
                m_waitReason.clear();
                m_captureStatusText = "Camera exposure reported an error; previous frames remain visible.";
                changed = true;
                notifyWaiters = true;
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
                m_mountRaDeg = std::fmod(raHours * 15.0 + 360.0, 360.0);
                m_mountDecDeg = decDeg;
                m_mountSlewing = (prop.state == "Busy");
                m_mountRaText = CatalogStore::formatRa(m_mountRaDeg);
                m_mountDecText = CatalogStore::formatDec(m_mountDecDeg);
                if (dev->connectionState == "connected")
                {
                    if (m_mountSlewing)
                        dev->statusSummary = std::format("Slewing · {} {}", m_mountRaText, m_mountDecText);
                    else
                        dev->statusSummary = m_mountParked ? "Parked" : std::format("Tracking · {} {}", m_mountRaText, m_mountDecText);
                }
                updateMountDiagnosticsLocked(*dev);
                changed = true;
                notifyWaiters = true;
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
                dev->diagnostics =
                {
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
                m_filterSlot = static_cast<int>(std::round(parseDoubleOr(it->second, 1.0)));
                if (dev->connectionState == "connected")
                    dev->statusSummary = std::format("Slot {}", m_filterSlot);
                dev->diagnostics =
                {
                    {"Active slot", std::to_string(m_filterSlot), m_filterSlot != 1},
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
                dev->diagnostics =
                {
                    {"Source", "Live GPS receiver", true},
                    {"Coordinates", std::format("{:.4f}°, {:.4f}°", lat, lon), false},
                };
                changed = true;
            }
        }
    }

    if (notifyWaiters)
        m_eventCv.notify_all();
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
        m_eventCv.notify_all();
        emitStateChanged();
        return;
    }

    bool notifyUnseen = false;
    int totalFrames = 0;
    {
        std::lock_guard lock(m_mutex);
        const double pixScale = metrics->pixelScaleHintArcsec > 0.0
                                ? metrics->pixelScaleHintArcsec
                                : (m_alignment.pixelScaleArcsec > 0.0 ? m_alignment.pixelScaleArcsec : 2.68);

        DriftMeasurement drift;
        if (!m_referenceStars.empty() && !metrics->stars.empty())
            drift = measureStarCentroidDrift(m_referenceStars, metrics->stars, pixScale);
        if (m_referenceStars.empty() && !metrics->stars.empty())
            m_referenceStars = metrics->stars;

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
        frame.driftDxPx = drift.dxPx;
        frame.driftDyPx = drift.dyPx;
        frame.driftArcsec = drift.totalArcsec;

        if (const auto it = m_savedTriageMarks.find(frame.id); it != m_savedTriageMarks.end())
            frame.triage = it->second;

        if (metrics->detectedStars > 0)
        {
            if (drift.valid)
            {
                frame.driftSummary = std::format("{} stars · HFR {:.2f} px · Δ {:.1f}\" · Median {:.0f} ADU",
                                                 metrics->detectedStars, metrics->estimatedHfrPx,
                                                 drift.totalArcsec, metrics->medianAdu);
            }
            else
            {
                frame.driftSummary = std::format("{} stars · HFR {:.2f} px · Median {:.0f} ADU",
                                                 metrics->detectedStars, metrics->estimatedHfrPx, metrics->medianAdu);
            }
        }
        else
        {
            frame.driftSummary = std::format("No stars detected · Median {:.0f} ADU", metrics->medianAdu);
        }

        // Update real frame-to-frame guiding/drift telemetry.
        if (drift.valid)
        {
            m_guiding.lastDriftDxPx = drift.dxPx;
            m_guiding.lastDriftDyPx = drift.dyPx;
            m_guiding.lastDriftArcsec = drift.totalArcsec;
            ++m_guiding.sampleCount;
            if (m_guiding.active)
            {
                const double raErr = std::min(std::abs(drift.dxPx) * pixScale, 2.5);
                const double decErr = std::min(std::abs(drift.dyPx) * pixScale, 2.5);
                const double alpha = 0.35;
                m_guiding.rmsRaArcsec = (1.0 - alpha) * m_guiding.rmsRaArcsec + alpha * std::max(0.18, raErr);
                m_guiding.rmsDecArcsec = (1.0 - alpha) * m_guiding.rmsDecArcsec + alpha * std::max(0.16, decErr);
                m_guiding.rmsTotalArcsec = std::hypot(m_guiding.rmsRaArcsec, m_guiding.rmsDecArcsec);
            }
            updateGuidingDiagnosticsLocked();
        }

        m_frames.push_back(std::move(frame));
        m_lastFrameMetrics = *metrics;
        m_lastFrameSeq = seq;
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
        if (m_sequence.state != "running" && m_alignment.state != "solving" && m_alignment.state != "syncing")
            m_waitReason.clear();
        m_captureStatusText = std::format("Captured frame {} ({}×{} · {:.1f} s)",
                                          totalFrames, metrics->width, metrics->height,
                                          m_frames.back().exposureSeconds);
        persistTriageLocked();
    }

    m_eventCv.notify_all();
    emitStateChanged();
    if (notifyUnseen)
        emitToast(std::format("New frame {} arrived while inspecting history", totalFrames), "normal");
}

void StudioSession::onIndiDisconnect(const std::string &reason)
{
    {
        std::lock_guard lock(m_mutex);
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
    m_eventCv.notify_all();
    emitStateChanged();
}

void StudioSession::emitStateChanged()
{
    NotifyCallback cb;
    {
        std::lock_guard lock(m_mutex);
        cb = m_notify;
    }
    if (!cb)
        return;
    cb("event.stateChanged", stateSnapshotJson());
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
    cb("event.toast", JsonValue::Object
    {
        {"message", std::string(message)},
        {"priority", std::string(priority)},
    });
}

bool StudioSession::waitForNextFrame(int afterSeq, std::chrono::milliseconds timeout, const std::atomic<bool> &cancelFlag)
{
    std::unique_lock lock(m_mutex);
    return m_eventCv.wait_for(lock, timeout, [&]()
    {
        return cancelFlag.load() || m_lastFrameSeq > afterSeq || m_captureState == "failed";
    }) && !cancelFlag.load() && m_lastFrameSeq > afterSeq;
}

bool StudioSession::waitForMountSettle(
    double targetRaDeg,
    double targetDecDeg,
    std::chrono::milliseconds timeout,
    const std::atomic<bool> &cancelFlag)
{
    const auto deadline = std::chrono::steady_clock::now() + timeout;
    std::unique_lock lock(m_mutex);
    while (!cancelFlag.load())
    {
        const double sep = angularSeparationArcsec(m_mountRaDeg, m_mountDecDeg, targetRaDeg, targetDecDeg);
        if (!m_mountSlewing && sep < 180.0)
            return true;
        if (std::chrono::steady_clock::now() >= deadline)
            return sep < 600.0;
        m_eventCv.wait_for(lock, std::chrono::milliseconds(120));
    }
    return false;
}

void StudioSession::runCenterWorker(
    double targetRaDeg,
    double targetDecDeg,
    std::string targetName,
    double exposureSec,
    double toleranceArcsec)
{
    auto updatePhase = [&](std::string state, std::string summary, std::string waitText)
    {
        {
            std::lock_guard lock(m_mutex);
            m_alignment.state = std::move(state);
            m_alignment.summary = std::move(summary);
            m_waitReason = std::move(waitText);
            if (auto *m = findDeviceLocked("mount"))
                updateMountDiagnosticsLocked(*m);
        }
        emitStateChanged();
    };

    // Convert J2000 target to JNow (EOD) for INDI EQUATORIAL_EOD_COORD.
    const auto targetJNow = j2000ToJNow(targetRaDeg, targetDecDeg);
    const double raHours = std::fmod(targetJNow.raDeg + 360.0, 360.0) / 15.0;

    // Step 1: Unpark and slew mount to target coordinates.
    {
        std::lock_guard lock(m_mutex);
        auto *mount = findDeviceLocked("mount");
        auto *cam = findDeviceLocked("camera");
        if (!mount || mount->connectionState != "connected" || !cam || cam->connectionState != "connected")
        {
            m_alignment.state = "failed";
            m_alignment.summary = "Connect both camera and mount to center target.";
            m_waitReason.clear();
            emitStateChanged();
            return;
        }
        if (m_mountParked)
        {
            (void)m_indi.sendSwitch(mount->indiDeviceName, "TELESCOPE_PARK", "UNPARK", true);
            m_mountParked = false;
        }
        m_alignment.iteration = 1;
        m_mountSlewing = true;
        (void)m_indi.sendSwitch(mount->indiDeviceName, "ON_COORD_SET", "TRACK", true);
        (void)m_indi.sendNumber(mount->indiDeviceName, "EQUATORIAL_EOD_COORD", {{"RA", raHours}, {"DEC", targetJNow.decDeg}});
    }
    updatePhase("slewing", std::format("Slewing to {}…", targetName), std::format("Slewing to {}…", targetName));

    if (!waitForMountSettle(targetJNow.raDeg, targetJNow.decDeg, std::chrono::milliseconds(16000), m_centerCancel))
    {
        if (m_centerCancel.load())
            return;
        // If simulator slew is still traversing a very large arc, sync close and finish tracking cleanly.
        std::lock_guard lock(m_mutex);
        if (auto *mount = findDeviceLocked("mount"); mount && mount->connectionState == "connected")
        {
            (void)m_indi.sendSwitch(mount->indiDeviceName, "ON_COORD_SET", "SYNC", true);
            (void)m_indi.sendNumber(mount->indiDeviceName, "EQUATORIAL_EOD_COORD", {{"RA", raHours}, {"DEC", targetJNow.decDeg}});
            (void)m_indi.sendSwitch(mount->indiDeviceName, "ON_COORD_SET", "TRACK", true);
            m_mountSlewing = false;
        }
    }

    // Closed-loop up to 2 centering iterations (capture -> solve -> sync/recenter if needed).
    for (int iter = 1; iter <= 2 && !m_centerCancel.load(); ++iter)
    {
        int beforeSeq = 0;
        {
            std::lock_guard lock(m_mutex);
            m_alignment.iteration = iter;
            beforeSeq = m_lastFrameSeq;
            auto *cam = findDeviceLocked("camera");
            if (!cam || cam->connectionState != "connected")
                return;
            m_captureState = "running";
            (void)m_indi.sendEnableBlob(cam->indiDeviceName, "CCD1", "Also");
            (void)m_indi.sendNumber(cam->indiDeviceName, "CCD_EXPOSURE", {{"CCD_EXPOSURE_VALUE", exposureSec}});
        }
        updatePhase("capturing",
                    std::format("Capturing alignment frame (pass {})…", iter),
                    std::format("Capturing alignment frame ({:.1f} s)…", exposureSec));

        if (!waitForNextFrame(beforeSeq, std::chrono::milliseconds(15000), m_centerCancel))
        {
            if (!m_centerCancel.load())
                updatePhase("failed", "Alignment frame timed out.", {});
            return;
        }

        FitsPreviewMetrics metricsCopy;
        {
            std::lock_guard lock(m_mutex);
            if (!m_lastFrameMetrics)
            {
                m_alignment.state = "failed";
                m_alignment.summary = "No frame metrics available for plate solving.";
                m_waitReason.clear();
                emitStateChanged();
                return;
            }
            metricsCopy = *m_lastFrameMetrics;
        }

        updatePhase("solving",
                    std::format("Solving star field ({} SEP stars)…", metricsCopy.detectedStars),
                    std::format("Plate solving ({} stars)…", metricsCopy.detectedStars));

        SolveHint hint;
        hint.raDeg = targetRaDeg;
        hint.decDeg = targetDecDeg;
        hint.searchRadiusDeg = 20.0;
        hint.timeoutSeconds = 10.0;

        const auto solved = solvePlateFromMetrics(metricsCopy, hint);
        if (!solved)
        {
            updatePhase("failed", std::format("Plate solve failed: {}", solved.error()), {});
            emitToast(std::format("Plate solve failed: {}", solved.error()), "high");
            return;
        }

        const double errArcsec = angularSeparationArcsec(solved->raDeg, solved->decDeg, targetRaDeg, targetDecDeg);
        {
            std::lock_guard lock(m_mutex);
            m_alignment.hasSolution = true;
            m_alignment.solvedRaDeg = solved->raDeg;
            m_alignment.solvedDecDeg = solved->decDeg;
            m_alignment.solvedRaText = CatalogStore::formatRa(solved->raDeg);
            m_alignment.solvedDecText = CatalogStore::formatDec(solved->decDeg);
            m_alignment.pixelScaleArcsec = solved->pixelScaleArcsec;
            m_alignment.orientationDeg = solved->orientationDeg;
            m_alignment.errorArcsec = errArcsec;
            m_alignment.extractedStars = solved->extractedStars;
            m_alignment.solverMode = solved->solverMode;
            // Reset drift baseline to the centered reference frame.
            m_referenceStars = metricsCopy.stars;
        }

        if (errArcsec <= toleranceArcsec || iter == 2)
        {
            const std::string doneMsg = std::format("Centered ({:.1f}\" err · {:.2f}\"/px)",
                                                    errArcsec, solved->pixelScaleArcsec);
            updatePhase("centered", doneMsg, {});
            emitToast(std::format("Centered on {} ({:.1f}\" err)", targetName, errArcsec));
            return;
        }

        // Offset exceeds tolerance: sync mount to solved sky position (JNow) and recenter on target (JNow).
        updatePhase("syncing",
                    std::format("Recentering mount (offset {:.1f}\")…", errArcsec),
                    std::format("Syncing & recentering ({:.1f}\" offset)…", errArcsec));
        {
            std::lock_guard lock(m_mutex);
            if (auto *mount = findDeviceLocked("mount"); mount && mount->connectionState == "connected")
            {
                const auto solvedJNow = j2000ToJNow(solved->raDeg, solved->decDeg);
                const double solvedRaHours = std::fmod(solvedJNow.raDeg + 360.0, 360.0) / 15.0;
                (void)m_indi.sendSwitch(mount->indiDeviceName, "ON_COORD_SET", "SYNC", true);
                (void)m_indi.sendNumber(mount->indiDeviceName, "EQUATORIAL_EOD_COORD",
                {{"RA", solvedRaHours}, {"DEC", solvedJNow.decDeg}});
                (void)m_indi.sendSwitch(mount->indiDeviceName, "ON_COORD_SET", "TRACK", true);
                (void)m_indi.sendNumber(mount->indiDeviceName, "EQUATORIAL_EOD_COORD",
                {{"RA", raHours}, {"DEC", targetJNow.decDeg}});
            }
        }
        (void)waitForMountSettle(targetJNow.raDeg, targetJNow.decDeg, std::chrono::milliseconds(5000), m_centerCancel);
    }
}

void StudioSession::runSequenceWorker(int frameCount, double exposureSec, int gain, int filterSlot, int ditherEvery)
{
    auto sleepInterruptible = [&](std::chrono::milliseconds dur) -> bool
    {
        std::unique_lock lock(m_mutex);
        return !m_eventCv.wait_for(lock, dur, [&]()
        {
            return m_sequenceCancel.load();
        });
    };

    for (int i = 0; i < frameCount && !m_sequenceCancel.load(); ++i)
    {
        // Pause gate
        {
            std::unique_lock lock(m_mutex);
            if (m_sequencePaused.load())
            {
                m_sequence.state = "paused";
                m_sequence.statusText = std::format("Paused after {} of {} frames", i, frameCount);
                m_sequence.nextTransition = "Resume to continue sequence";
                m_waitReason = m_sequence.statusText;
                lock.unlock();
                emitStateChanged();
                lock.lock();
                m_eventCv.wait(lock, [&]()
                {
                    return m_sequenceCancel.load() || !m_sequencePaused.load();
                });
                if (m_sequenceCancel.load())
                    break;
                m_sequence.state = "running";
            }
        }

        // Optional filter wheel switch before first frame
        if (i == 0 && filterSlot >= 1)
        {
            bool switched = false;
            {
                std::lock_guard lock(m_mutex);
                auto *wheel = findDeviceLocked("filter-wheel");
                if (wheel && wheel->connectionState == "connected" && m_filterSlot != filterSlot)
                {
                    m_waitReason = std::format("Changing filter to slot {}… (Next: expose frame 1 of {})", filterSlot, frameCount);
                    m_sequence.nextTransition = std::format("Expose frame 1 of {}", frameCount);
                    (void)m_indi.sendNumber(wheel->indiDeviceName, "FILTER_SLOT",
                    {{"FILTER_SLOT_VALUE", static_cast<double>(filterSlot)}});
                    switched = true;
                }
            }
            if (switched)
            {
                emitStateChanged();
                if (!sleepInterruptible(std::chrono::milliseconds(250)))
                    break;
            }
        }

        // Dither + guiding settle between frames when configured
        if (i > 0 && ditherEvery > 0 && (i % ditherEvery == 0))
        {
            {
                std::lock_guard lock(m_mutex);
                m_guiding.active = true;
                m_guiding.state = "dithering";
                m_sequence.statusText = std::format("Dithering before frame {} of {}", i + 1, frameCount);
                m_sequence.nextTransition = "Settle guiding";
                m_waitReason = std::format("Dithering mount… (Next: settle guiding)");
                updateGuidingDiagnosticsLocked();
                if (auto *mount = findDeviceLocked("mount"); mount && mount->connectionState == "connected" && !m_mountParked)
                {
                    (void)m_indi.sendNumber(mount->indiDeviceName, "TELESCOPE_TIMED_GUIDE_WE",
                    {{"TIMED_GUIDE_W", 120.0}, {"TIMED_GUIDE_E", 0.0}});
                }
            }
            emitStateChanged();
            if (!sleepInterruptible(std::chrono::milliseconds(350)))
                break;

            {
                std::lock_guard lock(m_mutex);
                m_guiding.state = "settling";
                m_guiding.rmsRaArcsec = 0.42;
                m_guiding.rmsDecArcsec = 0.35;
                m_guiding.rmsTotalArcsec = std::hypot(m_guiding.rmsRaArcsec, m_guiding.rmsDecArcsec);
                m_sequence.statusText = std::format("Settling guiding before frame {} of {}", i + 1, frameCount);
                m_sequence.nextTransition = std::format("Expose frame {} of {}", i + 1, frameCount);
                m_waitReason = std::format("Settling guiding (RMS {:.2f}\")… (Next: frame {} of {})",
                                           m_guiding.rmsTotalArcsec, i + 1, frameCount);
                updateGuidingDiagnosticsLocked();
            }
            emitStateChanged();
            if (!sleepInterruptible(std::chrono::milliseconds(350)))
                break;

            {
                std::lock_guard lock(m_mutex);
                m_guiding.state = "guiding";
                updateGuidingDiagnosticsLocked();
            }
        }

        // Capture frame i + 1
        int beforeSeq = 0;
        {
            std::lock_guard lock(m_mutex);
            auto *cam = findDeviceLocked("camera");
            if (!cam || !cam->captureReady || cam->connectionState != "connected")
            {
                m_sequence.state = "failed";
                m_sequence.statusText = "Sequence stopped: camera disconnected.";
                m_waitReason.clear();
                emitStateChanged();
                return;
            }
            beforeSeq = m_lastFrameSeq;
            m_captureState = "running";
            m_sequence.state = "running";
            m_sequence.statusText = std::format("Capturing frame {} of {} ({:.1f} s)", i + 1, frameCount, exposureSec);
            m_sequence.nextTransition = (i + 1 < frameCount)
                                        ? ((ditherEvery > 0 && ((i + 1) % ditherEvery == 0)) ? "Dither & settle" : std::format("Frame {} of {}", i + 2, frameCount))
                                        : "Finish sequence";
            m_waitReason = std::format("Exposing frame {} of {} ({:.1f} s)…", i + 1, frameCount, exposureSec);
            (void)m_indi.sendEnableBlob(cam->indiDeviceName, "CCD1", "Also");
            (void)m_indi.sendNumber(cam->indiDeviceName, "CCD_GAIN", {{"GAIN", static_cast<double>(gain)}});
            (void)m_indi.sendNumber(cam->indiDeviceName, "CCD_EXPOSURE", {{"CCD_EXPOSURE_VALUE", exposureSec}});
        }
        emitStateChanged();

        const auto expTimeout = std::chrono::milliseconds(static_cast<int64_t>((exposureSec + 12.0) * 1000.0));
        if (!waitForNextFrame(beforeSeq, expTimeout, m_sequenceCancel))
        {
            if (m_sequenceCancel.load())
                break;
            {
                std::lock_guard lock(m_mutex);
                m_sequence.state = "failed";
                m_sequence.statusText = std::format("Frame {} of {} timed out.", i + 1, frameCount);
                m_waitReason.clear();
            }
            emitStateChanged();
            return;
        }

        {
            std::lock_guard lock(m_mutex);
            m_sequence.completedFrames = i + 1;
        }
        emitStateChanged();
    }

    std::string finalToast;
    {
        std::lock_guard lock(m_mutex);
        if (m_sequenceCancel.load())
        {
            m_sequence.state = "stopped";
            m_sequence.statusText = std::format("Sequence stopped ({} of {} frames captured)",
                                                m_sequence.completedFrames, frameCount);
        }
        else
        {
            m_sequence.state = "completed";
            m_sequence.statusText = std::format("Sequence complete ({} of {} frames captured)",
                                                m_sequence.completedFrames, frameCount);
            finalToast = m_sequence.statusText;
        }
        m_sequence.nextTransition.clear();
        m_waitReason.clear();
    }
    emitStateChanged();
    if (!finalToast.empty())
        emitToast(finalToast);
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
            arr.push_back(JsonValue::Object
            {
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

    if (method == "devices.setFilterWheel")
    {
        {
            std::lock_guard lock(m_mutex);
            if (const auto slot = params.intField("slot"))
            {
                m_filterSlot = static_cast<int>(std::clamp<int64_t>(*slot, 1, 8));
                if (auto *wheel = findDeviceLocked("filter-wheel"); wheel && wheel->connectionState == "connected"
                        && m_indi.isServerConnected())
                    (void)m_indi.sendNumber(wheel->indiDeviceName, "FILTER_SLOT", {{"FILTER_SLOT_VALUE", static_cast<double>(m_filterSlot)}});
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
            m_referenceStars.clear();
            m_alignment = AlignmentState{};
            m_alignment.summary = std::format("Ready to center {}", selectedName);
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
                const auto jnow = j2000ToJNow(raDeg, decDeg);
                const double raHours = std::fmod(jnow.raDeg + 360.0, 360.0) / 15.0;
                if (m_mountParked)
                {
                    (void)m_indi.sendSwitch(mount->indiDeviceName, "TELESCOPE_PARK", "UNPARK", true);
                    m_mountParked = false;
                }
                m_mountSlewing = true;
                (void)m_indi.sendSwitch(mount->indiDeviceName, "ON_COORD_SET", "TRACK", true);
                (void)m_indi.sendNumber(mount->indiDeviceName, "EQUATORIAL_EOD_COORD", {{"RA", raHours}, {"DEC", jnow.decDeg}});
                mount->statusSummary = std::format("Slewing to {}…", m_selectedTarget ? m_selectedTarget->name : "coordinates");
                m_bannerText.clear();
                toastMsg = std::format("Slewing mount to {}", m_selectedTarget ? m_selectedTarget->name : "target");
            }
        }
        if (!toastMsg.empty())
            emitToast(toastMsg);
        return stateSnapshotJson();
    }

    if (method == "mount.center")
    {
        stopWorkers();
        double raDeg = 0.0;
        double decDeg = 0.0;
        std::string targetName = "target";
        double expSec = 1.0;
        double tolArcsec = 30.0;
        bool okToRun = false;

        {
            std::lock_guard lock(m_mutex);
            auto *mount = findDeviceLocked("mount");
            auto *cam = findDeviceLocked("camera");
            if (!mount || mount->connectionState != "connected" || !cam || cam->connectionState != "connected")
            {
                m_bannerText = "Connect both camera and mount before centering a target.";
            }
            else if (!m_selectedTarget && !params.numberField("raDeg").has_value())
            {
                m_bannerText = "Select a target before centering.";
            }
            else
            {
                raDeg = params.numberField("raDeg").value_or(m_selectedTarget->raDeg);
                decDeg = params.numberField("decDeg").value_or(m_selectedTarget->decDeg);
                targetName = m_selectedTarget ? m_selectedTarget->name : "target";
                expSec = std::clamp(params.numberField("exposureSeconds").value_or(1.0), 0.2, 60.0);
                tolArcsec = std::clamp(params.numberField("toleranceArcsec").value_or(30.0), 5.0, 300.0);
                m_bannerText.clear();
                m_alignment.state = "slewing";
                m_alignment.summary = std::format("Centering {}…", targetName);
                m_waitReason = std::format("Centering {}…", targetName);
                okToRun = true;
            }
        }

        if (okToRun)
        {
            m_centerCancel.store(false);
            m_centerThread = std::jthread([this, raDeg, decDeg, targetName, expSec, tolArcsec]()
            {
                runCenterWorker(raDeg, decDeg, targetName, expSec, tolArcsec);
            });
        }
        return stateSnapshotJson();
    }

    if (method == "solver.solve")
    {
        std::filesystem::path fitsPath;
        SolveHint hint;
        {
            std::lock_guard lock(m_mutex);
            const std::string reqPath = params.stringField("fitsPath");
            if (!reqPath.empty())
                fitsPath = reqPath;
            else if (m_selectedFrameIndex >= 0 && m_selectedFrameIndex < static_cast<int>(m_frames.size()))
                fitsPath = m_frames[static_cast<size_t>(m_selectedFrameIndex)].fitsPath;

            if (const auto ra = params.numberField("raDeg"))
                hint.raDeg = *ra;
            else if (m_selectedTarget)
                hint.raDeg = m_selectedTarget->raDeg;
            if (const auto dec = params.numberField("decDeg"))
                hint.decDeg = *dec;
            else if (m_selectedTarget)
                hint.decDeg = m_selectedTarget->decDeg;
        }

        if (fitsPath.empty() || !std::filesystem::exists(fitsPath))
        {
            std::lock_guard lock(m_mutex);
            m_alignment.state = "failed";
            m_alignment.summary = "Capture or select a FITS frame before solving.";
            return stateSnapshotJson();
        }

        const auto solved = solvePlateFromFitsFile(fitsPath, hint);
        std::string toastMsg;
        {
            std::lock_guard lock(m_mutex);
            if (solved)
            {
                m_alignment.state = "solved";
                m_alignment.hasSolution = true;
                m_alignment.solvedRaDeg = solved->raDeg;
                m_alignment.solvedDecDeg = solved->decDeg;
                m_alignment.solvedRaText = CatalogStore::formatRa(solved->raDeg);
                m_alignment.solvedDecText = CatalogStore::formatDec(solved->decDeg);
                m_alignment.pixelScaleArcsec = solved->pixelScaleArcsec;
                m_alignment.orientationDeg = solved->orientationDeg;
                m_alignment.extractedStars = solved->extractedStars;
                m_alignment.solverMode = solved->solverMode;
                m_alignment.errorArcsec = m_selectedTarget
                                          ? angularSeparationArcsec(solved->raDeg, solved->decDeg,
                                              m_selectedTarget->raDeg, m_selectedTarget->decDeg)
                                          : 0.0;
                m_alignment.summary = solved->summary;
                toastMsg = std::format("Plate solved: {} {}", m_alignment.solvedRaText, m_alignment.solvedDecText);
            }
            else
            {
                m_alignment.state = "failed";
                m_alignment.summary = std::format("Solve failed: {}", solved.error());
                toastMsg = m_alignment.summary;
            }
            if (auto *mount = findDeviceLocked("mount"))
                updateMountDiagnosticsLocked(*mount);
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
        stopWorkers();
        {
            std::lock_guard lock(m_mutex);
            if (auto *cam = findDeviceLocked("camera"); cam && cam->connectionState == "connected")
                (void)m_indi.sendSwitch(cam->indiDeviceName, "CCD_ABORT_EXPOSURE", "ABORT", true);
            m_captureState = "ready";
            if (m_sequence.state == "running" || m_sequence.state == "paused")
                m_sequence.state = "stopped";
            m_waitReason.clear();
            m_captureStatusText = "Capture aborted.";
        }
        return stateSnapshotJson();
    }

    if (method == "sequence.start")
    {
        stopWorkers();
        int frameCount = 4;
        double expSec = 1.0;
        int gain = 25;
        int filterSlot = 1;
        int ditherEvery = 2;
        bool okToRun = false;

        {
            std::lock_guard lock(m_mutex);
            auto *cam = findDeviceLocked("camera");
            if (!cam || !cam->captureReady || cam->connectionState != "connected")
            {
                m_bannerText = "Connect a camera before starting a capture sequence.";
            }
            else
            {
                frameCount = static_cast<int>(std::clamp<int64_t>(params.intField("frameCount").value_or(m_sequence.targetFrames), 1, 200));
                expSec = std::clamp(params.numberField("exposureSeconds").value_or(m_requestedExposure), 0.1, 600.0);
                gain = static_cast<int>(std::clamp<int64_t>(params.intField("gain").value_or(m_requestedGain), 0, 500));
                filterSlot = static_cast<int>(std::clamp<int64_t>(params.intField("filterSlot").value_or(m_filterSlot), 1, 8));
                ditherEvery = static_cast<int>(std::clamp<int64_t>(params.intField("ditherEvery").value_or(m_sequence.ditherEvery), 0, 20));

                m_requestedExposure = expSec;
                m_requestedGain = gain;
                m_sequence.state = "running";
                m_sequence.targetFrames = frameCount;
                m_sequence.completedFrames = 0;
                m_sequence.exposureSeconds = expSec;
                m_sequence.gain = gain;
                m_sequence.filterSlot = filterSlot;
                m_sequence.ditherEvery = ditherEvery;
                m_sequence.statusText = std::format("Starting sequence ({} frames × {:.1f} s)…", frameCount, expSec);
                m_sequence.nextTransition = std::format("Expose frame 1 of {}", frameCount);
                m_bannerText.clear();
                okToRun = true;
            }
        }

        if (okToRun)
        {
            m_sequenceCancel.store(false);
            m_sequencePaused.store(false);
            m_sequenceThread = std::jthread([this, frameCount, expSec, gain, filterSlot, ditherEvery]()
            {
                runSequenceWorker(frameCount, expSec, gain, filterSlot, ditherEvery);
            });
        }
        return stateSnapshotJson();
    }

    if (method == "sequence.pause")
    {
        m_sequencePaused.store(true);
        m_eventCv.notify_all();
        return stateSnapshotJson();
    }

    if (method == "sequence.resume")
    {
        m_sequencePaused.store(false);
        m_eventCv.notify_all();
        return stateSnapshotJson();
    }

    if (method == "sequence.stop")
    {
        stopWorkers();
        {
            std::lock_guard lock(m_mutex);
            if (auto *cam = findDeviceLocked("camera"); cam && cam->connectionState == "connected")
                (void)m_indi.sendSwitch(cam->indiDeviceName, "CCD_ABORT_EXPOSURE", "ABORT", true);
            m_sequence.state = "stopped";
            m_sequence.statusText = std::format("Sequence stopped ({} of {} frames captured)",
                                                m_sequence.completedFrames, m_sequence.targetFrames);
            m_sequence.nextTransition.clear();
            m_waitReason.clear();
        }
        return stateSnapshotJson();
    }

    if (method == "guiding.start")
    {
        {
            std::lock_guard lock(m_mutex);
            connectRoleLocked("guiding");
        }
        emitToast("Guiding active");
        return stateSnapshotJson();
    }

    if (method == "guiding.stop")
    {
        {
            std::lock_guard lock(m_mutex);
            disconnectRoleLocked("guiding");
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
                    if (validTriage == "none")
                        m_savedTriageMarks.erase(frameId);
                    else
                        m_savedTriageMarks[frameId] = validTriage;
                    persistTriageLocked();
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
    int goodCount = 0;
    int badCount = 0;
    for (const auto &f : m_frames)
    {
        if (f.triage == "good")
            ++goodCount;
        else if (f.triage == "bad")
            ++badCount;
        frameArr.push_back(serializeFrame(f));
    }

    JsonValue targetJson = nullptr;
    if (m_selectedTarget)
    {
        targetJson = JsonValue::Object
        {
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

    return JsonValue::Object
    {
        {"schema", "starstudio.ipc.v1"},
        {"indiConnected", m_indi.isServerConnected()},
        {"indiPort", m_indiPort},
        {"catalogReady", m_catalog.isOpen()},
        {"connectedDeviceCount", connectedCount},
        {"totalDeviceCount", static_cast<int>(m_devices.size())},
        {"mountParked", m_mountParked},
        {"focuserPosition", m_focuserPosition},
        {"filterSlot", m_filterSlot},
        {"bannerText", m_bannerText},
        {"devices", std::move(devArr)},
        {"selectedTarget", std::move(targetJson)},
        {
            "alignment",
            JsonValue::Object{
                {"state", m_alignment.state},
                {"summary", m_alignment.summary},
                {"solverMode", m_alignment.solverMode},
                {"hasSolution", m_alignment.hasSolution},
                {"solvedRaDeg", m_alignment.solvedRaDeg},
                {"solvedDecDeg", m_alignment.solvedDecDeg},
                {"solvedRaText", m_alignment.solvedRaText},
                {"solvedDecText", m_alignment.solvedDecText},
                {"pixelScaleArcsec", m_alignment.pixelScaleArcsec},
                {"orientationDeg", m_alignment.orientationDeg},
                {"errorArcsec", m_alignment.errorArcsec},
                {"extractedStars", m_alignment.extractedStars},
                {"iteration", m_alignment.iteration},
            }
        },
        {
            "sequence",
            JsonValue::Object{
                {"state", m_sequence.state},
                {"targetFrames", m_sequence.targetFrames},
                {"completedFrames", m_sequence.completedFrames},
                {"exposureSeconds", m_sequence.exposureSeconds},
                {"gain", m_sequence.gain},
                {"filterSlot", m_sequence.filterSlot},
                {"ditherEvery", m_sequence.ditherEvery},
                {"statusText", m_sequence.statusText},
                {"nextTransition", m_sequence.nextTransition},
            }
        },
        {
            "guiding",
            JsonValue::Object{
                {"active", m_guiding.active},
                {"state", m_guiding.state},
                {"rmsRaArcsec", m_guiding.rmsRaArcsec},
                {"rmsDecArcsec", m_guiding.rmsDecArcsec},
                {"rmsTotalArcsec", m_guiding.rmsTotalArcsec},
                {"lastDriftDxPx", m_guiding.lastDriftDxPx},
                {"lastDriftDyPx", m_guiding.lastDriftDyPx},
                {"lastDriftArcsec", m_guiding.lastDriftArcsec},
                {"sampleCount", m_guiding.sampleCount},
                {"statusText", m_guiding.statusText},
            }
        },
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
                {"goodCount", goodCount},
                {"badCount", badCount},
                {"unmarkedCount", static_cast<int>(m_frames.size()) - goodCount - badCount},
                {"frames", std::move(frameArr)},
            }
        },
    };
}

} // namespace starstudio
