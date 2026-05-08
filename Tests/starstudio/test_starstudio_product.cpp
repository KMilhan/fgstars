/*
    SPDX-FileCopyrightText: 2026 Star Studio contributors

    SPDX-License-Identifier: AGPL-3.0-or-later
*/

#include "starstudio/feedback.h"
#include "starstudio/assets.h"
#include "starstudio/astro.h"
#include "starstudio/boundary_state.h"
#include "starstudio/capture.h"
#include "starstudio/devices.h"
#include "starstudio/runtime.h"
#include "starstudio/settings.h"
#include "starstudio/shellwindow.h"
#include "starstudio/style.h"
#include "starstudio/translation.h"

#include <QApplication>
#include <QByteArray>
#include <QDir>
#include <QFile>
#include <QFrame>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QScrollArea>
#include <QTemporaryDir>
#include <QToolButton>
#include <QVBoxLayout>
#include <QtTest/QtTest>

#include <memory>

class TestStarStudioProduct : public QObject
{
        Q_OBJECT

    private slots:
        void appliesRuntimeIdentity();
        void keepsVisibleTextOnQtTranslationBoundary();
        void settingsPersistAcrossTwoLaunches();
        void feedbackUsesStarStudioLanguage();
        void usesNativeGnomeIntegration();
        void catalogRuntimeManagerKeepsDownloadsOutOfFirstLaunch();
        void coreModelsStayStarStudioOwned();
        void deviceModelKeepsPerDeviceActivation();
        void captureModelUsesDeviceBoundary();
        void serializesDeviceAndCaptureStateAcrossProcessBoundary();
        void resolvesRuntimeDataInsideProductBoundary();
        void exposesImageWorkspaceFirst();
        void primaryActionsUpdateShellState();
        void exposesDeviceConnectionSurface();
        void capturesProductShell();
};

void TestStarStudioProduct::appliesRuntimeIdentity()
{
    auto *app = QCoreApplication::instance();
    QVERIFY(app != nullptr);

    StarStudio::applyRuntimeState(*app, StarStudio::defaultRuntimeState());

    QCOMPARE(app->applicationName(), QStringLiteral("starstudio"));
    QCOMPARE(app->applicationVersion(), QStringLiteral("0.1"));
    QCOMPARE(app->property("starStudioEntrypoint").toBool(), true);
}

void TestStarStudioProduct::keepsVisibleTextOnQtTranslationBoundary()
{
    QCOMPARE(StarStudio::userText("Image Workspace"), QStringLiteral("Image Workspace"));
    QCOMPARE(StarStudio::userText("Connect Devices"), QStringLiteral("Connect Devices"));
}

void TestStarStudioProduct::settingsPersistAcrossTwoLaunches()
{
    QTemporaryDir configRoot;
    QVERIFY(configRoot.isValid());

    const auto settingsPath = QDir(configRoot.path()).filePath(QStringLiteral("settings.ini"));
    const auto customName = QStringLiteral("Backyard refractor");

    StarStudio::SettingsStore firstLaunch(settingsPath);
    auto defaultPreference = firstLaunch.deviceListPreference();
    QCOMPARE(defaultPreference.name, QStringLiteral("Starter device list"));
    QCOMPARE(defaultPreference.source, StarStudio::SettingSource::DriverDefault);
    QVERIFY(StarStudio::deviceDiagnosticsText(defaultPreference).contains(QStringLiteral("driver default")));

    firstLaunch.setDeviceListName(customName);

    StarStudio::SettingsStore secondLaunch(settingsPath);
    const auto restoredPreference = secondLaunch.deviceListPreference();
    QCOMPARE(restoredPreference.name, customName);
    QCOMPARE(restoredPreference.source, StarStudio::SettingSource::User);
    QVERIFY(StarStudio::deviceDiagnosticsText(restoredPreference).contains(QStringLiteral("changed from driver default")));
}

void TestStarStudioProduct::feedbackUsesStarStudioLanguage()
{
    const StarStudio::RuntimeDataStatus missingData =
    {
        .cityDatabasePath = QStringLiteral("/tmp/missing/share/kstars/citydb.sqlite"),
        .cityDatabasePresent = false,
    };
    const auto dataMessage = StarStudio::missingRuntimeDataMessage(missingData);
    QVERIFY(dataMessage.title.contains(QStringLiteral("Star Studio")));
    QVERIFY(dataMessage.nextStep.contains(QStringLiteral("bundle")));
    QVERIFY(!dataMessage.body.contains(QStringLiteral("KStars setup")));

    const auto deviceMessage = StarStudio::deviceConnectionMessage(
                                   QStringLiteral("Camera"),
                                   QStringLiteral("driver did not answer"));
    QVERIFY(deviceMessage.title.contains(QStringLiteral("Device connection")));
    QVERIFY(deviceMessage.nextStep.contains(QStringLiteral("saved device list")));
    QVERIFY(!StarStudio::inlineFeedbackText(deviceMessage).contains(QStringLiteral("KNotification")));

    auto *dialog = StarStudio::createFeedbackDialog(nullptr, deviceMessage);
    std::unique_ptr<QMessageBox> dialogGuard(dialog);
    QCOMPARE(dialog->objectName(), QStringLiteral("starStudioFeedbackDialog"));
    QVERIFY(dialog->informativeText().contains(QStringLiteral("Next step")));
}

void TestStarStudioProduct::usesNativeGnomeIntegration()
{
    auto *app = qobject_cast<QApplication *>(QCoreApplication::instance());
    QVERIFY(app != nullptr);

    StarStudio::applyApplicationStyle(*app);

    QCOMPARE(qgetenv("QT_QPA_PLATFORMTHEME"), QByteArray("xdgdesktopportal"));
    QCOMPARE(qgetenv("QT_WAYLAND_DECORATION"), QByteArray("adwaita"));
    QCOMPARE(app->property("starStudioNativeIntegration").toBool(), true);
    QVERIFY(app->styleSheet().isEmpty());
}

void TestStarStudioProduct::catalogRuntimeManagerKeepsDownloadsOutOfFirstLaunch()
{
    QTemporaryDir bundleRoot;
    QVERIFY(bundleRoot.isValid());

    StarStudio::CatalogRuntimeManager manager;
    const StarStudio::RuntimeDataStatus missingData =
    {
        .cityDatabasePath = QDir(bundleRoot.path()).filePath(StarStudio::cityDatabaseRelativePath()),
        .cityDatabasePresent = false,
    };

    const auto firstLaunchPlan = manager.firstLaunchPlan(missingData);
    QVERIFY(!firstLaunchPlan.localAssetsPresent);
    QVERIFY(!firstLaunchPlan.optionalDownloadAvailable);
    QVERIFY(!firstLaunchPlan.statusText.contains(QStringLiteral("KNewStuff")));
    QVERIFY(!firstLaunchPlan.nextStep.contains(QStringLiteral("setup wizard")));

    const auto manifestPath = QDir(bundleRoot.path()).filePath(QStringLiteral("asset-status.json"));
    QVERIFY(manager.writeLocalManifest(manifestPath, firstLaunchPlan));
    QFile manifest(manifestPath);
    QVERIFY(manifest.open(QIODevice::ReadOnly | QIODevice::Text));
    const auto manifestDocument = QJsonDocument::fromJson(manifest.readAll());
    QVERIFY(manifestDocument.isObject());
    QCOMPARE(manifestDocument.object().value(QStringLiteral("optionalDownloadAvailable")).toBool(), false);
}

void TestStarStudioProduct::coreModelsStayStarStudioOwned()
{
    const auto captureState = StarStudio::defaultCaptureWorkspaceState();
    QCOMPARE(captureState.title, QStringLiteral("Image Workspace"));
    QCOMPARE(captureState.placeholderText, QStringLiteral("No image loaded"));
    QVERIFY(captureState.minimumWidth >= 720);

    const auto devices = StarStudio::defaultDeviceStatuses();
    QCOMPARE(devices.size(), 3);
    QCOMPARE(devices.first().displayName, QStringLiteral("Camera"));
    QCOMPARE(devices.first().activationState, StarStudio::DeviceActivationState::Available);
    QVERIFY(devices.last().stateText.contains(QStringLiteral("User setting")));

    const auto site = StarStudio::defaultSiteStatus();
    QCOMPARE(site.source, StarStudio::SiteSource::UserSetting);
    QVERIFY(StarStudio::siteStatusText(site).contains(QStringLiteral("Site:")));
}

void TestStarStudioProduct::deviceModelKeepsPerDeviceActivation()
{
    const StarStudio::DeviceStatus camera =
    {
        .role = StarStudio::DeviceRole::Camera,
        .activationState = StarStudio::DeviceActivationState::Connected,
        .connectionState = StarStudio::DeviceConnectionState::Connected,
        .sessionState = StarStudio::DeviceSessionState::Normal,
        .displayName = QStringLiteral("Camera"),
        .stateText = QStringLiteral("Connected"),
        .driverLabel = QStringLiteral("CCD Simulator"),
        .sessionId = QStringLiteral("capture-session"),
        .sessionProblemText = {},
        .lastKnownStateText = {},
        .captureReady = true,
        .groups =
        {
            {
                .label = QStringLiteral("Capture"),
                .properties =
                {
                    {
                        .label = QStringLiteral("Preview"),
                        .value = QStringLiteral("Ready"),
                        .state = StarStudio::DeviceConnectionState::Connected,
                    },
                },
            },
        },
    };

    const StarStudio::DeviceStatus focuser =
    {
        .role = StarStudio::DeviceRole::Focuser,
        .activationState = StarStudio::DeviceActivationState::Starting,
        .connectionState = StarStudio::DeviceConnectionState::Desired,
        .sessionState = StarStudio::DeviceSessionState::Normal,
        .displayName = QStringLiteral("Focuser"),
        .stateText = QStringLiteral("Starting"),
        .driverLabel = QStringLiteral("Focus Simulator"),
        .sessionId = QStringLiteral("focus-session"),
        .sessionProblemText = {},
        .lastKnownStateText = {},
        .captureReady = false,
        .groups = {},
    };

    auto devices = StarStudio::attachOrReplaceDevice({}, camera);
    devices = StarStudio::attachOrReplaceDevice(devices, focuser);
    QCOMPARE(devices.size(), 2);
    QCOMPARE(devices.first().role, StarStudio::DeviceRole::Camera);
    QCOMPARE(devices.first().activationState, StarStudio::DeviceActivationState::Connected);
    QCOMPARE(devices.first().connectionState, StarStudio::DeviceConnectionState::Connected);
    QCOMPARE(devices.first().sessionId, QStringLiteral("capture-session"));
    QVERIFY(devices.first().captureReady);
    QCOMPARE(devices.last().activationState, StarStudio::DeviceActivationState::Starting);

    const auto failedFocuser = StarStudio::failDevice(devices, StarStudio::DeviceRole::Focuser,
                               QStringLiteral("Focus motor did not answer"));
    QCOMPARE(failedFocuser.first().role, StarStudio::DeviceRole::Camera);
    QCOMPARE(failedFocuser.first().activationState, StarStudio::DeviceActivationState::Connected);
    QCOMPARE(failedFocuser.first().connectionState, StarStudio::DeviceConnectionState::Connected);
    QCOMPARE(failedFocuser.first().sessionId, QStringLiteral("capture-session"));
    QVERIFY(failedFocuser.first().captureReady);
    QCOMPARE(failedFocuser.last().activationState, StarStudio::DeviceActivationState::Failed);
    QCOMPARE(failedFocuser.last().connectionState, StarStudio::DeviceConnectionState::Problem);
    QVERIFY(failedFocuser.last().stateText.contains(QStringLiteral("Focus motor")));

    const auto uncertainSession = StarStudio::markSessionProblem(
                                      failedFocuser,
                                      QStringLiteral("capture-session"),
                                      QStringLiteral("Server process stopped"));
    QCOMPARE(uncertainSession.first().sessionState, StarStudio::DeviceSessionState::Uncertain);
    QCOMPARE(uncertainSession.first().activationState, StarStudio::DeviceActivationState::Connected);
    QCOMPARE(uncertainSession.first().connectionState, StarStudio::DeviceConnectionState::Connected);
    QCOMPARE(uncertainSession.first().lastKnownStateText, QStringLiteral("Connected"));
    QVERIFY(uncertainSession.first().captureReady);
    QCOMPARE(uncertainSession.last().sessionState, StarStudio::DeviceSessionState::Normal);
}

void TestStarStudioProduct::captureModelUsesDeviceBoundary()
{
    const StarStudio::DeviceStatus camera =
    {
        .role = StarStudio::DeviceRole::Camera,
        .activationState = StarStudio::DeviceActivationState::Connected,
        .connectionState = StarStudio::DeviceConnectionState::Connected,
        .sessionState = StarStudio::DeviceSessionState::Normal,
        .displayName = QStringLiteral("Camera"),
        .stateText = QStringLiteral("Connected"),
        .driverLabel = QStringLiteral("CCD Simulator"),
        .sessionId = QStringLiteral("capture-session"),
        .sessionProblemText = {},
        .lastKnownStateText = {},
        .captureReady = true,
        .groups = {},
    };
    const StarStudio::CapturePreviewRequest request =
    {
        .targetName = QStringLiteral("M42 Orion Nebula"),
        .exposureSeconds = 5.0,
        .gain = 7,
        .cameraSessionId = {},
    };

    const auto ready = StarStudio::capturePreviewStatusForDevices({camera}, request);
    QCOMPARE(ready.state, StarStudio::CapturePreviewState::Ready);
    QVERIFY(ready.previewAllowed);
    QCOMPARE(ready.request.cameraSessionId, QStringLiteral("capture-session"));

    const auto queued = StarStudio::queuePreviewCapture(ready);
    QCOMPARE(queued.state, StarStudio::CapturePreviewState::Pending);
    QCOMPARE(queued.request.exposureSeconds, 5.0);

    const auto running = StarStudio::beginPreviewCapture(queued);
    QCOMPARE(running.state, StarStudio::CapturePreviewState::Running);
    QCOMPARE(running.request.targetName, QStringLiteral("M42 Orion Nebula"));

    const StarStudio::CaptureFrameSummary frame =
    {
        .imageId = QStringLiteral("preview-0001"),
        .targetName = QStringLiteral("M42 Orion Nebula"),
        .exposureSeconds = 5.0,
        .summaryText = QStringLiteral("Stars visible with rough focus"),
    };
    const auto completed = StarStudio::completePreviewCapture(running, frame);
    QCOMPARE(completed.state, StarStudio::CapturePreviewState::Completed);
    QCOMPARE(completed.lastFrame.imageId, QStringLiteral("preview-0001"));
    QCOMPARE(completed.lastFrame.summaryText, QStringLiteral("Stars visible with rough focus"));

    const auto uncertainCamera = StarStudio::markSessionProblem({camera},
                                 QStringLiteral("capture-session"),
                                 QStringLiteral("Server process stopped"));
    QVERIFY(uncertainCamera.first().captureReady);
    QCOMPARE(uncertainCamera.first().lastKnownStateText, QStringLiteral("Connected"));
    const auto blockedBySession = StarStudio::capturePreviewStatusForDevices(uncertainCamera, request, completed.lastFrame);
    QCOMPARE(blockedBySession.state, StarStudio::CapturePreviewState::Blocked);
    QVERIFY(!blockedBySession.previewAllowed);
    QCOMPARE(blockedBySession.lastFrame.imageId, QStringLiteral("preview-0001"));

    const StarStudio::DeviceStatus focuser =
    {
        .role = StarStudio::DeviceRole::Focuser,
        .activationState = StarStudio::DeviceActivationState::Connected,
        .connectionState = StarStudio::DeviceConnectionState::Connected,
        .sessionState = StarStudio::DeviceSessionState::Normal,
        .displayName = QStringLiteral("Focuser"),
        .stateText = QStringLiteral("Connected"),
        .driverLabel = QStringLiteral("Focus Simulator"),
        .sessionId = QStringLiteral("focus-session"),
        .sessionProblemText = {},
        .lastKnownStateText = {},
        .captureReady = false,
        .groups = {},
    };
    auto devices = StarStudio::attachOrReplaceDevice({camera}, focuser);
    devices = StarStudio::failDevice(devices, StarStudio::DeviceRole::Focuser, QStringLiteral("Focus motor stalled"));
    QCOMPARE(devices.first().activationState, StarStudio::DeviceActivationState::Connected);
    QVERIFY(devices.first().captureReady);

    const StarStudio::CaptureDependencyProblem focusProblem =
    {
        .role = StarStudio::DeviceRole::Focuser,
        .deviceName = QStringLiteral("Focuser"),
        .reason = QStringLiteral("Focus motor stalled"),
    };
    const auto blockedByFocuser = StarStudio::blockPreviewCaptureForDependency(completed, focusProblem);
    QCOMPARE(blockedByFocuser.state, StarStudio::CapturePreviewState::Blocked);
    QCOMPARE(blockedByFocuser.lastFrame.imageId, QStringLiteral("preview-0001"));
    QVERIFY(blockedByFocuser.statusText.contains(QStringLiteral("Focuser")));

    const StarStudio::CaptureDependencyProblem mountProblem =
    {
        .role = StarStudio::DeviceRole::Mount,
        .deviceName = QStringLiteral("Mount"),
        .reason = QStringLiteral("Mount stopped tracking"),
    };
    const auto failedCapture = StarStudio::failPreviewCapture(completed, mountProblem);
    QCOMPARE(failedCapture.state, StarStudio::CapturePreviewState::Failed);
    QCOMPARE(failedCapture.lastFrame.exposureSeconds, 5.0);
    QCOMPARE(failedCapture.lastFrame.imageId, QStringLiteral("preview-0001"));
}

void TestStarStudioProduct::serializesDeviceAndCaptureStateAcrossProcessBoundary()
{
    const StarStudio::DeviceStatus camera =
    {
        .role = StarStudio::DeviceRole::Camera,
        .activationState = StarStudio::DeviceActivationState::Connected,
        .connectionState = StarStudio::DeviceConnectionState::Connected,
        .sessionState = StarStudio::DeviceSessionState::Normal,
        .displayName = QStringLiteral("Camera"),
        .stateText = QStringLiteral("Connected"),
        .driverLabel = QStringLiteral("CCD Simulator"),
        .sessionId = QStringLiteral("capture-session"),
        .sessionProblemText = {},
        .lastKnownStateText = {},
        .captureReady = true,
        .groups =
        {
            {
                .label = QStringLiteral("UI detail"),
                .properties =
                {
                    {
                        .label = QStringLiteral("Preview"),
                        .value = QStringLiteral("Ready"),
                        .state = StarStudio::DeviceConnectionState::Connected,
                    },
                },
            },
        },
    };
    const auto uncertainCamera = StarStudio::markSessionProblem(
    {camera},
    QStringLiteral("capture-session"),
    QStringLiteral("Server process stopped"));
    const StarStudio::CaptureFrameSummary frame =
    {
        .imageId = QStringLiteral("preview-0001"),
        .targetName = QStringLiteral("M42 Orion Nebula"),
        .exposureSeconds = 5.0,
        .summaryText = QStringLiteral("Stars visible with rough focus"),
    };
    const auto completed = StarStudio::completePreviewCapture(
                               StarStudio::beginPreviewCapture(
                                   StarStudio::capturePreviewStatusForDevices({camera})),
                               frame);
    const auto blocked = StarStudio::capturePreviewStatusForDevices(uncertainCamera, completed.request, completed.lastFrame);

    const auto boundary = StarStudio::processBoundaryStateFromModels(uncertainCamera, blocked);
    QCOMPARE(boundary.devices.size(), 1);
    QCOMPARE(boundary.devices.first().role, StarStudio::DeviceRole::Camera);
    QCOMPARE(boundary.devices.first().activationState, StarStudio::DeviceActivationState::Connected);
    QCOMPARE(boundary.devices.first().connectionState, StarStudio::DeviceConnectionState::Connected);
    QCOMPARE(boundary.devices.first().sessionState, StarStudio::DeviceSessionState::Uncertain);
    QCOMPARE(boundary.devices.first().sessionId, QStringLiteral("capture-session"));
    QCOMPARE(boundary.devices.first().lastKnownStateText, QStringLiteral("Connected"));
    QVERIFY(boundary.devices.first().captureReady);
    QCOMPARE(boundary.capturePreview.state, StarStudio::CapturePreviewState::Blocked);
    QVERIFY(!boundary.capturePreview.previewAllowed);
    QCOMPARE(boundary.capturePreview.cameraSessionId, QStringLiteral("capture-session"));
    QCOMPARE(boundary.capturePreview.lastFrameImageId, QStringLiteral("preview-0001"));
    QCOMPARE(boundary.capturePreview.lastFrameSummaryText, QStringLiteral("Stars visible with rough focus"));
    QCOMPARE(boundary.capturePreview.blockingRole, StarStudio::DeviceRole::Camera);
    QCOMPARE(boundary.capturePreview.blockingReason, QStringLiteral("Server process stopped"));

    const auto document = QJsonDocument::fromJson(StarStudio::processBoundaryStateJson(boundary));
    QVERIFY(document.isObject());
    const auto root = document.object();
    QCOMPARE(root.value(QStringLiteral("schema")).toString(), QStringLiteral("starstudio.process-boundary-state.v1"));
    const auto devices = root.value(QStringLiteral("devices")).toArray();
    QCOMPARE(devices.size(), 1);
    const auto device = devices.first().toObject();
    QCOMPARE(device.value(QStringLiteral("role")).toString(), QStringLiteral("camera"));
    QCOMPARE(device.value(QStringLiteral("sessionState")).toString(), QStringLiteral("uncertain"));
    QVERIFY(!device.contains(QStringLiteral("groups")));
    const auto capturePreview = root.value(QStringLiteral("capturePreview")).toObject();
    QCOMPARE(capturePreview.value(QStringLiteral("state")).toString(), QStringLiteral("blocked"));
    QCOMPARE(capturePreview.value(QStringLiteral("previewAllowed")).toBool(), false);
    QCOMPARE(capturePreview.value(QStringLiteral("lastFrame")).toObject().value(QStringLiteral("imageId")).toString(),
             QStringLiteral("preview-0001"));
    QCOMPARE(capturePreview.value(QStringLiteral("blockingDependency")).toObject().value(QStringLiteral("reason")).toString(),
             QStringLiteral("Server process stopped"));
}

void TestStarStudioProduct::resolvesRuntimeDataInsideProductBoundary()
{
    QTemporaryDir bundleRoot;
    QVERIFY(bundleRoot.isValid());

    auto bundleDir = QDir(bundleRoot.path());
    QVERIFY(bundleDir.mkpath(QFileInfo(StarStudio::cityDatabaseRelativePath()).path()));

    QFile citydb(bundleDir.filePath(StarStudio::cityDatabaseRelativePath()));
    QVERIFY(citydb.open(QIODevice::WriteOnly));
    citydb.close();

    const auto status = StarStudio::findRuntimeData({bundleRoot.path()});
    QVERIFY(status.cityDatabasePresent);
    QCOMPARE(status.cityDatabasePath, citydb.fileName());
}

void TestStarStudioProduct::exposesImageWorkspaceFirst()
{
    StarStudio::ShellWindow window;

    QCOMPARE(window.objectName(), QStringLiteral("starStudioShell"));
    QCOMPARE(window.windowTitle(), QStringLiteral("Star Studio"));

    QVERIFY(window.findChild<QFrame *>(QStringLiteral("starStudioWindowHeaderBar")) == nullptr);
    QVERIFY(window.findChild<QToolButton *>(QStringLiteral("starStudioWindowCloseB")) == nullptr);

    auto *workspace = window.findChild<QFrame *>(QStringLiteral("starStudioImageWorkspace"));
    QVERIFY(workspace != nullptr);
    QVERIFY(workspace->minimumWidth() >= 720);

    auto *title = window.findChild<QLabel *>(QStringLiteral("workspaceTitleL"));
    QVERIFY(title != nullptr);
    QCOMPARE(title->text(), QStringLiteral("Image Workspace"));
    QCOMPARE(title->accessibleName(), QStringLiteral("Image Workspace"));

    auto *preview = window.findChild<QLabel *>(QStringLiteral("starStudioImagePreviewPlaceholder"));
    QVERIFY(preview != nullptr);
    QCOMPARE(preview->text(), QStringLiteral("No image loaded"));
}

void TestStarStudioProduct::primaryActionsUpdateShellState()
{
    StarStudio::ShellWindow window;

    auto *findTarget = window.findChild<QPushButton *>(QStringLiteral("globalSearchB"));
    auto *goToTarget = window.findChild<QPushButton *>(QStringLiteral("goToTargetB"));
    auto *centerTarget = window.findChild<QPushButton *>(QStringLiteral("centerSelectedTargetB"));
    auto *planTarget = window.findChild<QPushButton *>(QStringLiteral("addTargetPlanB"));
    auto *capturePreview = window.findChild<QPushButton *>(QStringLiteral("starStudioCapturePreviewB"));
    auto *startSequence = window.findChild<QPushButton *>(QStringLiteral("starStudioStartSequenceB"));
    auto *starMap = window.findChild<QPushButton *>(QStringLiteral("openSkyMapB"));
    auto *advanced = window.findChild<QPushButton *>(QStringLiteral("advancedEkosB"));
    auto *connectDevices = window.findChild<QPushButton *>(QStringLiteral("starStudioConnectDevicesB"));
    auto *addDevices = window.findChild<QPushButton *>(QStringLiteral("starStudioAddDeviceListB"));
    auto *editDevices = window.findChild<QPushButton *>(QStringLiteral("starStudioEditDeviceListB"));
    auto *details = window.findChild<QPushButton *>(QStringLiteral("starStudioOpenINDIPanelB"));

    QVERIFY(findTarget != nullptr);
    QVERIFY(goToTarget != nullptr);
    QVERIFY(centerTarget != nullptr);
    QVERIFY(planTarget != nullptr);
    QVERIFY(capturePreview != nullptr);
    QVERIFY(startSequence != nullptr);
    QVERIFY(starMap != nullptr);
    QVERIFY(advanced != nullptr);
    QVERIFY(connectDevices != nullptr);
    QVERIFY(addDevices != nullptr);
    QVERIFY(editDevices != nullptr);
    QVERIFY(details != nullptr);

    auto *preview = window.findChild<QLabel *>(QStringLiteral("starStudioImagePreviewPlaceholder"));
    auto *targetStatus = window.findChild<QLabel *>(QStringLiteral("starStudioTargetStatusL"));
    auto *centerStatus = window.findChild<QLabel *>(QStringLiteral("starStudioCenterStatusL"));
    auto *connectionState = window.findChild<QLabel *>(QStringLiteral("starStudioConnectionStateL"));
    auto *feedback = window.findChild<QLabel *>(QStringLiteral("starStudioInlineFeedbackL"));
    auto *workflow = window.findChild<QLabel *>(QStringLiteral("starStudioWorkflowL"));
    auto *simulatorControls = window.findChild<QWidget *>(QStringLiteral("essentialSimulatorControlsW"));
    auto *deviceDetails = window.findChild<QScrollArea *>(QStringLiteral("starStudioDeviceDetailsSA"));
    auto *simulatorPanel = window.findChild<QFrame *>(QStringLiteral("essentialSimulatorPanel"));
    auto *sessionPanel = window.findChild<QFrame *>(QStringLiteral("starStudioSessionPanel"));
    auto *rightLayoutWidget = window.findChild<QWidget *>(QStringLiteral("rightLayoutWidget"));

    QVERIFY(preview != nullptr);
    QVERIFY(targetStatus != nullptr);
    QVERIFY(centerStatus != nullptr);
    QVERIFY(connectionState != nullptr);
    QVERIFY(feedback != nullptr);
    QVERIFY(workflow != nullptr);
    QVERIFY(simulatorControls != nullptr);
    QVERIFY(deviceDetails != nullptr);
    QVERIFY(simulatorPanel != nullptr);
    QVERIFY(sessionPanel != nullptr);
    QVERIFY(rightLayoutWidget != nullptr);

    auto *rightLayout = qobject_cast<QVBoxLayout *>(rightLayoutWidget->layout());
    QVERIFY(rightLayout != nullptr);
    QVERIFY(rightLayout->indexOf(simulatorPanel) < rightLayout->indexOf(sessionPanel));

    QVERIFY(!goToTarget->isEnabled());
    QVERIFY(!centerTarget->isEnabled());
    QVERIFY(!planTarget->isEnabled());
    QVERIFY(!capturePreview->isEnabled());
    QVERIFY(!startSequence->isEnabled());

    findTarget->click();
    QVERIFY(targetStatus->text().contains(QStringLiteral("M42 Orion Nebula")));
    QVERIFY(goToTarget->isEnabled());
    QVERIFY(centerTarget->isEnabled());
    QVERIFY(planTarget->isEnabled());
    QVERIFY(capturePreview->isEnabled());
    QVERIFY(startSequence->isEnabled());

    connectDevices->click();
    QVERIFY(connectionState->text().contains(QStringLiteral("connected")));
    QVERIFY(feedback->text().contains(QStringLiteral("simulators are ready")));

    goToTarget->click();
    QVERIFY(centerStatus->text().contains(QStringLiteral("going to")));

    centerTarget->click();
    QVERIFY(preview->text().contains(QStringLiteral("centered")));

    planTarget->click();
    QVERIFY(workflow->text().contains(QStringLiteral("Plan ready")));

    capturePreview->click();
    QVERIFY(preview->text().contains(QStringLiteral("Preview frame captured")));

    startSequence->click();
    QVERIFY(preview->text().contains(QStringLiteral("Sequence running")));

    starMap->click();
    QVERIFY(feedback->text().contains(QStringLiteral("image workspace stays primary")));

    addDevices->click();
    QVERIFY(details->isChecked());
    QVERIFY(!deviceDetails->isHidden());

    editDevices->click();
    QVERIFY(feedback->text().contains(QStringLiteral("ready to edit")));

    advanced->click();
    QVERIFY(advanced->isChecked());
    QVERIFY(!simulatorControls->isHidden());
    QVERIFY(details->isChecked());
}

void TestStarStudioProduct::exposesDeviceConnectionSurface()
{
    StarStudio::ShellWindow window;

    auto *connect = window.findChild<QPushButton *>(QStringLiteral("starStudioConnectDevicesB"));
    QVERIFY(connect != nullptr);
    QCOMPARE(connect->text(), QStringLiteral("Connect Devices"));

    auto *add = window.findChild<QPushButton *>(QStringLiteral("starStudioAddDeviceListB"));
    QVERIFY(add != nullptr);
    QCOMPARE(add->text(), QStringLiteral("Add Devices..."));

    auto *detail = window.findChild<QLabel *>(QStringLiteral("starStudioDeviceDetailL"));
    QVERIFY(detail != nullptr);
    QVERIFY(detail->text().contains(QStringLiteral("driver default")));

    auto *site = window.findChild<QLabel *>(QStringLiteral("starStudioSiteStatusL"));
    QVERIFY(site != nullptr);
    QVERIFY(site->text().contains(QStringLiteral("User setting")));

    auto *feedback = window.findChild<QLabel *>(QStringLiteral("starStudioInlineFeedbackL"));
    QVERIFY(feedback != nullptr);
    QVERIFY(feedback->text().contains(QStringLiteral("Next step")));

    auto *assets = window.findChild<QLabel *>(QStringLiteral("starStudioAssetStatusL"));
    QVERIFY(assets != nullptr);
    QVERIFY(!assets->text().contains(QStringLiteral("KNewStuff")));

    const auto labels = window.findChildren<QLabel *>();
    QStringList visibleText;
    visibleText.reserve(labels.size());
    for (const auto *label : labels)
    {
        visibleText << label->text();
    }

    const auto joined = visibleText.join(QLatin1Char('\n'));
    QVERIFY(!joined.contains(QStringLiteral("KStars")));
    QVERIFY(!joined.contains(QStringLiteral("Ekos")));
    QVERIFY(!joined.contains(QStringLiteral("INDI")));
}

void TestStarStudioProduct::capturesProductShell()
{
    StarStudio::ShellWindow window;
    window.resize(1280, 860);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));

    const auto artifactDir = QStringLiteral("Tests/starstudio/.artifacts/starstudio-product");
    QVERIFY(QDir().mkpath(artifactDir));

    const auto saveShell = [&window, &artifactDir](const QString & fileName)
    {
        const auto pixmap = window.grab();
        QVERIFY(!pixmap.isNull());
        QVERIFY(pixmap.save(artifactDir + QLatin1Char('/') + fileName));
    };

    saveShell(QStringLiteral("starstudio-product-shell.png"));

    auto *findTarget = window.findChild<QPushButton *>(QStringLiteral("globalSearchB"));
    auto *connectDevices = window.findChild<QPushButton *>(QStringLiteral("starStudioConnectDevicesB"));
    auto *capturePreview = window.findChild<QPushButton *>(QStringLiteral("starStudioCapturePreviewB"));
    QVERIFY(findTarget != nullptr);
    QVERIFY(connectDevices != nullptr);
    QVERIFY(capturePreview != nullptr);
    findTarget->click();
    connectDevices->click();
    capturePreview->click();
    QTest::qWait(50);
    saveShell(QStringLiteral("starstudio-main-shell.png"));

    auto *deviceDetails = window.findChild<QPushButton *>(QStringLiteral("starStudioOpenINDIPanelB"));
    QVERIFY(deviceDetails != nullptr);
    deviceDetails->click();
    QTest::qWait(50);
    saveShell(QStringLiteral("starstudio-device-detail.png"));

    auto *advanced = window.findChild<QPushButton *>(QStringLiteral("advancedEkosB"));
    QVERIFY(advanced != nullptr);
    advanced->click();
    QTest::qWait(50);
    saveShell(QStringLiteral("starstudio-simulator.png"));
}

int main(int argc, char *argv[])
{
    const auto originalPlatformTheme = qgetenv("QT_QPA_PLATFORMTHEME");
    const auto originalWaylandDecoration = qgetenv("QT_WAYLAND_DECORATION");
    const auto hadPlatformTheme = qEnvironmentVariableIsSet("QT_QPA_PLATFORMTHEME");
    const auto hadWaylandDecoration = qEnvironmentVariableIsSet("QT_WAYLAND_DECORATION");

    qunsetenv("QT_QPA_PLATFORMTHEME");
    qunsetenv("QT_WAYLAND_DECORATION");
    StarStudio::configureNativeIntegration();

    QApplication app(argc, argv);
    TestStarStudioProduct test;
    const auto result = QTest::qExec(&test, argc, argv);

    if (hadPlatformTheme)
    {
        qputenv("QT_QPA_PLATFORMTHEME", originalPlatformTheme);
    }
    else
    {
        qunsetenv("QT_QPA_PLATFORMTHEME");
    }

    if (hadWaylandDecoration)
    {
        qputenv("QT_WAYLAND_DECORATION", originalWaylandDecoration);
    }
    else
    {
        qunsetenv("QT_WAYLAND_DECORATION");
    }

    return result;
}

#include "test_starstudio_product.moc"
