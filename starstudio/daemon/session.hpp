/*
    SPDX-FileCopyrightText: 2026 Star Studio contributors
    SPDX-License-Identifier: AGPL-3.0-or-later
*/

#pragma once

#include "catalog.hpp"
#include "fits_preview.hpp"
#include "indi_client.hpp"
#include "json.hpp"
#include "plate_solver.hpp"

#include <atomic>
#include <condition_variable>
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

struct DevicePropertyItem
{
    std::string label;
    std::string value;
    bool changedFromDefault = false;
};

struct SessionDevice
{
    std::string role;            // camera, mount, focuser, filter-wheel, guiding, site
    std::string displayName;     // Human-readable GNOME HIG label
    std::string indiDeviceName;  // Internal INDI driver name (diagnostics only)
    std::string iconName;        // Freedesktop symbolic icon name
    std::string connectionState; // "desired", "connecting", "connected", "problem"
    std::string sessionState;    // "normal", "uncertain"
    std::string statusSummary;
    std::string blockingReason;
    std::string lastKnownState;
    bool captureReady = false;
    std::vector<DevicePropertyItem> diagnostics;
};

struct ReviewFrame
{
    std::string id;
    int sequenceNumber = 0;
    std::string targetName;
    std::string previewPath;
    std::string fitsPath;
    double exposureSeconds = 0.0;
    int gain = 0;
    double sensorTempC = 0.0;
    bool hasSensorTemp = false;
    int width = 0;
    int height = 0;
    int detectedStars = 0;
    double estimatedHfrPx = 0.0;
    double medianAdu = 0.0;
    double driftDxPx = 0.0;
    double driftDyPx = 0.0;
    double driftArcsec = 0.0;
    std::string driftSummary;
    std::string triage = "none"; // "none", "good", "bad"
};

struct SelectedTarget
{
    std::string name;
    std::string longName;
    std::string typeLabel;
    double raDeg = 0.0;
    double decDeg = 0.0;
    double magnitude = 99.0;
    std::string raText;
    std::string decText;
};

struct AlignmentState
{
    std::string state = "idle"; // "idle", "slewing", "capturing", "solving", "syncing", "centered", "solved", "failed"
    std::string summary = "Ready to center target";
    std::string solverMode;
    bool hasSolution = false;
    double solvedRaDeg = 0.0;
    double solvedDecDeg = 0.0;
    std::string solvedRaText;
    std::string solvedDecText;
    double pixelScaleArcsec = 0.0;
    double orientationDeg = 0.0;
    double errorArcsec = 0.0;
    int extractedStars = 0;
    int iteration = 0;
};

struct SequenceState
{
    std::string state = "idle"; // "idle", "running", "paused", "completed", "stopped", "failed"
    int targetFrames = 4;
    int completedFrames = 0;
    double exposureSeconds = 1.0;
    int gain = 25;
    int filterSlot = 1;
    int ditherEvery = 2;
    std::string statusText = "Ready to start sequence";
    std::string nextTransition;
};

struct GuidingState
{
    bool active = false;
    std::string state = "idle"; // "idle", "guiding", "dithering", "settling"
    double rmsRaArcsec = 0.0;
    double rmsDecArcsec = 0.0;
    double rmsTotalArcsec = 0.0;
    double lastDriftDxPx = 0.0;
    double lastDriftDyPx = 0.0;
    double lastDriftArcsec = 0.0;
    int sampleCount = 0;
    std::string statusText = "Guiding off";
};

struct DaemonConfig
{
    std::filesystem::path dataDir;
    std::filesystem::path indiBinDir;
    std::filesystem::path cacheDir;
    std::optional<int> externalIndiPort;
};

class StudioSession
{
    public:
        using NotifyCallback = std::function<void(std::string_view method, const JsonValue &params)>;

        explicit StudioSession(DaemonConfig config);
        ~StudioSession();

        void setNotifyCallback(NotifyCallback cb);
        void initialize();

        [[nodiscard]] JsonValue handleRpc(std::string_view method, const JsonValue &params);
        [[nodiscard]] JsonValue stateSnapshotJson() const;

        [[nodiscard]] bool hasLiveIndiBinaries() const;
        [[nodiscard]] int frameCount() const;

    private:
        void ensureIndiRunningLocked();
        void connectRoleLocked(std::string_view role);
        void disconnectRoleLocked(std::string_view role);
        void onIndiProperty(const IndiPropertySnapshot &prop);
        void onIndiBlob(IndiBlobPayload &&blob);
        void onIndiDisconnect(const std::string &reason);
        void emitStateChanged();
        void emitToast(std::string_view message, std::string_view priority = "normal");
        SessionDevice *findDeviceLocked(std::string_view role);
        SessionDevice *findDeviceByIndiNameLocked(std::string_view indiName);
        void updateCameraDiagnosticsLocked(SessionDevice &camera);
        void updateMountDiagnosticsLocked(SessionDevice &mount);
        void updateGuidingDiagnosticsLocked();
        void stopWorkers();
        void persistTriageLocked();
        void loadPersistedTriageLocked();
        bool waitForNextFrame(int afterSeq, std::chrono::milliseconds timeout, const std::atomic<bool> &cancelFlag);
        bool waitForMountSettle(double targetRaDeg, double targetDecDeg, std::chrono::milliseconds timeout,
                                const std::atomic<bool> &cancelFlag);
        void runCenterWorker(double targetRaDeg, double targetDecDeg, std::string targetName,
                             double exposureSec, double toleranceArcsec);
        void runSequenceWorker(int frameCount, double exposureSec, int gain, int filterSlot, int ditherEvery);

        DaemonConfig m_config;
        CatalogStore m_catalog;
        IndiClient m_indi;

        mutable std::mutex m_mutex;
        std::condition_variable m_eventCv;
        NotifyCallback m_notify;

        std::vector<SessionDevice> m_devices;
        std::optional<SelectedTarget> m_selectedTarget;
        std::vector<ReviewFrame> m_frames;
        std::map<std::string, std::string> m_savedTriageMarks;
        std::vector<ExtractedStar> m_referenceStars;
        std::optional<FitsPreviewMetrics> m_lastFrameMetrics;
        int m_lastFrameSeq = 0;
        int m_selectedFrameIndex = -1;
        bool m_followLatest = true;
        int m_unseenLatestCount = 0;

        AlignmentState m_alignment;
        SequenceState m_sequence;
        GuidingState m_guiding;

        std::string m_captureState = "waiting-for-camera";
        std::string m_captureStatusText = "Connect your camera to capture a preview.";
        std::string m_waitReason;
        std::string m_bannerText;
        double m_requestedExposure = 1.0;
        int m_requestedGain = 25;
        bool m_coolerEnabled = true;
        double m_targetTempC = -10.0;
        double m_liveTempC = 18.0;
        int m_focuserPosition = 50000;
        int m_filterSlot = 1;
        bool m_mountParked = false;
        bool m_mountTracking = true;
        bool m_mountSlewing = false;
        double m_mountRaDeg = 0.0;
        double m_mountDecDeg = 90.0;
        std::string m_mountRaText = "00h 00m 00s";
        std::string m_mountDecText = "+90° 00' 00\"";
        int m_nextFrameSeq = 1;
        bool m_indiStarted = false;
        int m_indiPort = 0;

        std::atomic<bool> m_centerCancel{false};
        std::atomic<bool> m_sequenceCancel{false};
        std::atomic<bool> m_sequencePaused{false};
        std::jthread m_centerThread;
        std::jthread m_sequenceThread;
};

} // namespace starstudio
