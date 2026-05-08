/*
    SPDX-FileCopyrightText: 2026 Star Studio contributors

    SPDX-License-Identifier: AGPL-3.0-or-later
*/

#include "workspace.h"

#include "assets.h"
#include "astro.h"
#include "capture.h"
#include "devices.h"
#include "feedback.h"
#include "settings.h"
#include "translation.h"

#include <QApplication>
#include <QFrame>
#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QGridLayout>
#include <QHash>
#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QPushButton>
#include <QScrollArea>
#include <QSpinBox>
#include <QStyle>
#include <QStringList>
#include <QVBoxLayout>
#include <QWidget>

#include <cmath>
#include <memory>

namespace
{
QLabel *panelLabel(const QString &text)
{
    auto *label = new QLabel(text);
    label->setWordWrap(true);
    return label;
}

QFrame *containerFrame(QWidget *parent, const QString &objectName)
{
    auto *frame = new QFrame(parent);
    frame->setObjectName(objectName);
    frame->setFrameShape(QFrame::StyledPanel);
    return frame;
}

QLabel *sectionLabel(const QString &text, const QString &objectName)
{
    auto *label = new QLabel(text);
    label->setObjectName(objectName);
    auto font = label->font();
    font.setBold(true);
    label->setFont(font);
    return label;
}

QLabel *iconLabel(QStyle::StandardPixmap icon, const QString &accessibleName,
                  const QString &objectName = QStringLiteral("starStudioSymbolicIcon"))
{
    auto *label = new QLabel;
    label->setObjectName(objectName);
    label->setAccessibleName(accessibleName);
    label->setPixmap(QApplication::style()->standardIcon(icon).pixmap(18, 18));
    label->setFixedSize(24, 24);
    label->setAlignment(Qt::AlignCenter);
    return label;
}

QFrame *deviceRow(QWidget *parent, QStyle::StandardPixmap icon, const QString &name, const QString &state,
                  const QString &detail)
{
    auto *row = containerFrame(parent, QStringLiteral("starStudioDeviceRow"));
    row->setMinimumHeight(64);

    auto *layout = new QHBoxLayout(row);
    layout->setContentsMargins(10, 8, 10, 8);
    layout->setSpacing(10);
    layout->addWidget(iconLabel(icon, name, QStringLiteral("starStudioDeviceIconL")));

    auto *nameLabel = new QLabel(name);
    nameLabel->setObjectName(QStringLiteral("starStudioDeviceNameL"));
    auto nameFont = nameLabel->font();
    nameFont.setBold(true);
    nameLabel->setFont(nameFont);

    auto *stateLabel = new QLabel(state);
    stateLabel->setObjectName(QStringLiteral("starStudioDeviceStateL"));

    auto *detailLabel = new QLabel(detail);
    detailLabel->setObjectName(QStringLiteral("starStudioDeviceStatusL"));
    detailLabel->setWordWrap(true);

    auto *textLayout = new QVBoxLayout;
    textLayout->setContentsMargins(0, 0, 0, 0);
    textLayout->setSpacing(2);
    textLayout->addWidget(nameLabel);
    textLayout->addWidget(detailLabel);

    layout->addLayout(textLayout, 1);
    layout->addWidget(stateLabel);
    return row;
}

QStyle::StandardPixmap deviceIcon(StarStudio::DeviceRole role)
{
    switch (role)
    {
        case StarStudio::DeviceRole::Camera:
            return QStyle::SP_ComputerIcon;
        case StarStudio::DeviceRole::Mount:
            return QStyle::SP_DriveNetIcon;
        case StarStudio::DeviceRole::Focuser:
        case StarStudio::DeviceRole::FilterWheel:
            return QStyle::SP_FileDialogDetailedView;
        case StarStudio::DeviceRole::Auxiliary:
            return QStyle::SP_DialogApplyButton;
        case StarStudio::DeviceRole::Site:
            return QStyle::SP_DirHomeIcon;
    }

    return QStyle::SP_ComputerIcon;
}

QString deviceDetailText(const StarStudio::DeviceStatus &device)
{
    QStringList details;
    if (!device.driverLabel.isEmpty())
    {
        details << device.driverLabel;
    }

    details << StarStudio::deviceActivationStateText(device.activationState);
    if (!device.sessionId.isEmpty())
    {
        details << StarStudio::userText("session %1").arg(device.sessionId);
    }
    if (device.sessionState == StarStudio::DeviceSessionState::Uncertain)
    {
        details << StarStudio::deviceSessionStateText(device.sessionState);
    }

    return details.join(StarStudio::userText(" - "));
}

StarStudio::DeviceStatus connectedSimulatorCamera()
{
    return
    {
        .role = StarStudio::DeviceRole::Camera,
        .activationState = StarStudio::DeviceActivationState::Connected,
        .connectionState = StarStudio::DeviceConnectionState::Connected,
        .sessionState = StarStudio::DeviceSessionState::Normal,
        .displayName = StarStudio::deviceRoleText(StarStudio::DeviceRole::Camera),
        .stateText = StarStudio::deviceConnectionStateText(StarStudio::DeviceConnectionState::Connected),
        .driverLabel = StarStudio::userText("Camera simulator"),
        .sessionId = QStringLiteral("simulator-camera-session"),
        .sessionProblemText = {},
        .lastKnownStateText = {},
        .captureReady = true,
        .groups = {},
    };
}

QFrame *summaryRow(QWidget *parent, const QString &objectName, QStyle::StandardPixmap icon, const QString &title,
                   const QString &summary)
{
    auto *row = containerFrame(parent, objectName);
    row->setMinimumHeight(62);

    auto *layout = new QHBoxLayout(row);
    layout->setContentsMargins(10, 8, 10, 8);
    layout->setSpacing(10);
    layout->addWidget(iconLabel(icon, title));

    auto *textLayout = new QVBoxLayout;
    textLayout->setContentsMargins(0, 0, 0, 0);
    textLayout->setSpacing(2);

    auto *titleLabel = sectionLabel(title, objectName + QStringLiteral("TitleL"));
    auto *summaryLabel = panelLabel(summary);
    summaryLabel->setObjectName(objectName + QStringLiteral("SummaryL"));
    textLayout->addWidget(titleLabel);
    textLayout->addWidget(summaryLabel);

    layout->addLayout(textLayout, 1);
    return row;
}
}

namespace StarStudio
{
QWidget *createWorkspaceWidget(const DeviceListPreference &devicePreference)
{
    auto *root = new QWidget;
    auto *rootLayout = new QHBoxLayout(root);
    rootLayout->setContentsMargins(14, 14, 14, 14);
    rootLayout->setSpacing(14);

    const auto captureState = defaultCaptureWorkspaceState();

    auto *workspace = containerFrame(root, QStringLiteral("starStudioImageWorkspace"));
    workspace->setMinimumSize(captureState.minimumWidth + 40, 500);

    auto *workspaceLayout = new QVBoxLayout(workspace);
    workspaceLayout->setContentsMargins(18, 18, 18, 18);
    workspaceLayout->setSpacing(12);

    auto *toolbarLayout = new QVBoxLayout;
    toolbarLayout->setContentsMargins(0, 0, 0, 0);
    toolbarLayout->setSpacing(6);

    auto *targetToolbarLayout = new QHBoxLayout;
    targetToolbarLayout->setContentsMargins(0, 0, 0, 0);
    targetToolbarLayout->setSpacing(8);

    auto *captureToolbarLayout = new QHBoxLayout;
    captureToolbarLayout->setContentsMargins(0, 0, 0, 0);
    captureToolbarLayout->setSpacing(8);

    auto *workspaceTitle = new QLabel(captureState.title);
    workspaceTitle->setObjectName(QStringLiteral("workspaceTitleL"));
    workspaceTitle->setAccessibleName(captureState.title);
    workspaceTitle->setAccessibleDescription(captureState.accessibleDescription);
    auto workspaceTitleFont = workspaceTitle->font();
    workspaceTitleFont.setPointSize(workspaceTitleFont.pointSize() + 4);
    workspaceTitleFont.setBold(true);
    workspaceTitle->setFont(workspaceTitleFont);

    auto *targetStatus = new QLabel(userText("No target selected"));
    targetStatus->setObjectName(QStringLiteral("starStudioTargetStatusL"));

    auto *findTarget = new QPushButton(userText("Find Target"));
    findTarget->setObjectName(QStringLiteral("globalSearchB"));
    findTarget->setIcon(QApplication::style()->standardIcon(QStyle::SP_FileDialogContentsView));

    auto *goToTarget = new QPushButton(userText("Go To"));
    goToTarget->setObjectName(QStringLiteral("goToTargetB"));
    goToTarget->setEnabled(false);

    auto *centerTarget = new QPushButton(userText("Center Target"));
    centerTarget->setObjectName(QStringLiteral("centerSelectedTargetB"));
    centerTarget->setEnabled(false);

    auto *planTarget = new QPushButton(userText("Plan"));
    planTarget->setObjectName(QStringLiteral("addTargetPlanB"));
    planTarget->setEnabled(false);

    auto *capturePreview = new QPushButton(userText("Capture Preview"));
    capturePreview->setObjectName(QStringLiteral("starStudioCapturePreviewB"));
    capturePreview->setEnabled(false);
    capturePreview->setIcon(QApplication::style()->standardIcon(QStyle::SP_DialogApplyButton));

    auto *startSequence = new QPushButton(userText("Start Sequence"));
    startSequence->setObjectName(QStringLiteral("starStudioStartSequenceB"));
    startSequence->setEnabled(false);
    startSequence->setIcon(QApplication::style()->standardIcon(QStyle::SP_MediaPlay));

    auto *openSkyMap = new QPushButton(userText("Star Map"));
    openSkyMap->setObjectName(QStringLiteral("openSkyMapB"));

    auto *advanced = new QPushButton(userText("Advanced"));
    advanced->setObjectName(QStringLiteral("advancedEkosB"));
    advanced->setCheckable(true);

    targetToolbarLayout->addWidget(findTarget);
    targetToolbarLayout->addWidget(goToTarget);
    targetToolbarLayout->addWidget(centerTarget);
    targetToolbarLayout->addWidget(planTarget);
    targetToolbarLayout->addStretch(1);

    captureToolbarLayout->addWidget(capturePreview);
    captureToolbarLayout->addWidget(startSequence);
    captureToolbarLayout->addWidget(openSkyMap);
    captureToolbarLayout->addWidget(advanced);
    captureToolbarLayout->addStretch(1);

    toolbarLayout->addLayout(targetToolbarLayout);
    toolbarLayout->addLayout(captureToolbarLayout);

    auto *preview = new QLabel(captureState.placeholderText);
    preview->setObjectName(QStringLiteral("starStudioImagePreviewPlaceholder"));
    preview->setAlignment(Qt::AlignCenter);
    preview->setMinimumHeight(captureState.previewMinimumHeight);
    preview->setFrameShape(QFrame::StyledPanel);

    const auto initialPreviewStatus = capturePreviewStatusForDevices(defaultDeviceStatuses());
    auto *previewStatusLabel = new QLabel(initialPreviewStatus.statusText);
    previewStatusLabel->setObjectName(QStringLiteral("starStudioCaptureStatusL"));
    previewStatusLabel->setWordWrap(true);

    auto *lastFrameLabel = new QLabel(userText("No preview frame captured"));
    lastFrameLabel->setObjectName(QStringLiteral("starStudioLastFrameSummaryL"));
    lastFrameLabel->setWordWrap(true);

    auto *centerStatus = new QLabel(userText("Find target"));
    centerStatus->setObjectName(QStringLiteral("starStudioCenterStatusL"));

    auto *captureStatusWidget = new QWidget(workspace);
    captureStatusWidget->setObjectName(QStringLiteral("captureStatusWidget"));
    auto *captureStatusLayout = new QHBoxLayout(captureStatusWidget);
    captureStatusLayout->setContentsMargins(0, 0, 0, 0);
    captureStatusLayout->setSpacing(12);
    captureStatusLayout->addWidget(targetStatus, 1);
    captureStatusLayout->addWidget(centerStatus);

    workspaceLayout->addWidget(workspaceTitle);
    workspaceLayout->addLayout(toolbarLayout);
    workspaceLayout->addWidget(preview, 1);
    workspaceLayout->addWidget(previewStatusLabel);
    workspaceLayout->addWidget(lastFrameLabel);
    workspaceLayout->addWidget(captureStatusWidget);

    auto *rightPanelScroll = new QScrollArea(root);
    rightPanelScroll->setObjectName(QStringLiteral("rightLayoutScrollArea"));
    rightPanelScroll->setWidgetResizable(true);
    rightPanelScroll->setFrameShape(QFrame::NoFrame);
    rightPanelScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    rightPanelScroll->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    rightPanelScroll->setMinimumWidth(300);
    rightPanelScroll->setMaximumWidth(360);

    auto *rightLayoutWidget = new QWidget(rightPanelScroll);
    rightLayoutWidget->setObjectName(QStringLiteral("rightLayoutWidget"));

    auto *rightLayout = new QVBoxLayout(rightLayoutWidget);
    rightLayout->setContentsMargins(0, 0, 0, 0);
    rightLayout->setSpacing(12);

    auto *sessionPanel = containerFrame(rightLayoutWidget, QStringLiteral("starStudioSessionPanel"));

    auto *sessionLayout = new QVBoxLayout(sessionPanel);
    sessionLayout->setContentsMargins(14, 14, 14, 14);
    sessionLayout->setSpacing(10);

    auto *equipmentLabel = sectionLabel(StarStudio::userText("Star Studio Equipment"),
                                        QStringLiteral("starStudioEquipmentTitleL"));
    equipmentLabel->setObjectName(QStringLiteral("starStudioEquipmentTitleL"));

    auto *connectionState = panelLabel(StarStudio::userText("Saved device list not connected"));
    connectionState->setObjectName(QStringLiteral("starStudioConnectionStateL"));

    auto *profileLabel = panelLabel(devicePreference.name);
    profileLabel->setObjectName(QStringLiteral("starStudioDeviceProfileLabelL"));

    const auto devices = defaultDeviceStatuses();
    auto captureDevices = std::make_shared<QList<DeviceStatus>>(devices);
    auto lastPreviewFrame = std::make_shared<CaptureFrameSummary>();
    qsizetype connectedDeviceCount = 0;
    qsizetype needsAttentionDeviceCount = 0;
    for (const auto &device : devices)
    {
        if (device.connectionState == DeviceConnectionState::Connected)
        {
            ++connectedDeviceCount;
        }
        if (device.connectionState != DeviceConnectionState::Connected)
        {
            ++needsAttentionDeviceCount;
        }
    }

    auto *summaryLabel = panelLabel(StarStudio::userText("%1 connected - %2 need attention - %3 saved")
                                    .arg(connectedDeviceCount)
                                    .arg(needsAttentionDeviceCount)
                                    .arg(devices.size()));
    summaryLabel->setObjectName(QStringLiteral("starStudioDeviceSummaryL"));

    auto *connectButton = new QPushButton(StarStudio::userText("Connect Devices"));
    connectButton->setObjectName(QStringLiteral("starStudioConnectDevicesB"));
    connectButton->setIcon(QApplication::style()->standardIcon(QStyle::SP_MediaPlay));

    auto *addButton = new QPushButton(StarStudio::userText("Add Devices..."));
    addButton->setObjectName(QStringLiteral("starStudioAddDeviceListB"));
    addButton->setIcon(QApplication::style()->standardIcon(QStyle::SP_FileDialogNewFolder));

    auto *editButton = new QPushButton(StarStudio::userText("Edit List..."));
    editButton->setObjectName(QStringLiteral("starStudioEditDeviceListB"));
    editButton->setIcon(QApplication::style()->standardIcon(QStyle::SP_FileDialogDetailedView));

    auto *buttonLayout = new QHBoxLayout;
    buttonLayout->setContentsMargins(0, 0, 0, 0);
    buttonLayout->setSpacing(6);
    buttonLayout->addWidget(addButton);
    buttonLayout->addWidget(editButton);

    auto *deviceListScroll = new QScrollArea(sessionPanel);
    deviceListScroll->setObjectName(QStringLiteral("starStudioDeviceListSA"));
    deviceListScroll->setWidgetResizable(true);
    deviceListScroll->setFrameShape(QFrame::NoFrame);
    deviceListScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    deviceListScroll->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    deviceListScroll->setMinimumHeight(168);
    deviceListScroll->setMaximumHeight(190);

    auto *deviceListWidget = new QWidget;
    deviceListWidget->setObjectName(QStringLiteral("starStudioDeviceListW"));
    auto *deviceLayout = new QVBoxLayout(deviceListWidget);
    deviceLayout->setContentsMargins(0, 0, 0, 0);
    deviceLayout->setSpacing(6);
    for (const auto &device : devices)
    {
        deviceLayout->addWidget(deviceRow(deviceListWidget,
                                          deviceIcon(device.role),
                                          device.displayName,
                                          device.stateText,
                                          deviceDetailText(device)));
    }
    deviceLayout->addStretch(1);
    deviceListScroll->setWidget(deviceListWidget);

    auto *diagnosticsTitle = sectionLabel(userText("Device Details"), QStringLiteral("starStudioDeviceDiagnosticsTitleL"));
    diagnosticsTitle->setVisible(false);
    auto *diagnosticsFrame = containerFrame(sessionPanel, QStringLiteral("starStudioDeviceDiagnosticsFrame"));
    diagnosticsFrame->setVisible(false);
    auto *diagnosticsLayout = new QHBoxLayout(diagnosticsFrame);
    diagnosticsLayout->setContentsMargins(10, 8, 10, 8);
    diagnosticsLayout->setSpacing(8);
    diagnosticsLayout->addWidget(iconLabel(QStyle::SP_MessageBoxInformation, userText("Device diagnostics")));

    auto *detailLabel = panelLabel(deviceDiagnosticsText(devicePreference) + userText(
                                       "\nCamera Cooling: target -10 C. Gain and focus are still driver defaults."));
    detailLabel->setObjectName(QStringLiteral("starStudioDeviceDetailL"));
    diagnosticsLayout->addWidget(detailLabel, 1);

    auto *deviceSettingsScroll = new QScrollArea(sessionPanel);
    deviceSettingsScroll->setObjectName(QStringLiteral("starStudioDeviceDetailsSA"));
    deviceSettingsScroll->setWidgetResizable(true);
    deviceSettingsScroll->setFrameShape(QFrame::NoFrame);
    deviceSettingsScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    deviceSettingsScroll->setVisible(false);

    auto *deviceSettings = new QWidget(deviceSettingsScroll);
    deviceSettings->setObjectName(QStringLiteral("starStudioDeviceDetailsW"));
    auto *deviceSettingsLayout = new QVBoxLayout(deviceSettings);
    deviceSettingsLayout->setContentsMargins(0, 0, 0, 0);
    auto *settingSummary = panelLabel(userText("Camera Cooling changed from driver default when cooling is enabled."));
    settingSummary->setObjectName(QStringLiteral("starStudioDeviceDefaultSummaryL"));
    deviceSettingsLayout->addWidget(settingSummary);
    deviceSettingsScroll->setWidget(deviceSettings);

    auto *siteLabel = panelLabel(siteStatusText(defaultSiteStatus()));
    siteLabel->setObjectName(QStringLiteral("starStudioSiteStatusL"));

    auto *feedbackLabel = panelLabel(inlineFeedbackText(deviceConnectionMessage(
                                         StarStudio::userText("Camera"),
                                         StarStudio::userText("not connected yet"))));
    feedbackLabel->setObjectName(QStringLiteral("starStudioInlineFeedbackL"));

    const CatalogRuntimeManager assets;
    auto *assetLabel = panelLabel(assets.firstLaunchPlan(findRuntimeData(defaultRuntimeDataSearchRoots())).statusText);
    assetLabel->setObjectName(QStringLiteral("starStudioAssetStatusL"));

    auto *openDeviceDetails = new QPushButton(userText("Show Device Details"));
    openDeviceDetails->setObjectName(QStringLiteral("starStudioOpenINDIPanelB"));
    openDeviceDetails->setAccessibleName(userText("Show Device Details in Star Studio"));
    openDeviceDetails->setCheckable(true);
    openDeviceDetails->setIcon(QApplication::style()->standardIcon(QStyle::SP_FileDialogInfoView));

    QObject::connect(openDeviceDetails, &QPushButton::toggled, deviceSettingsScroll, &QWidget::setVisible);
    QObject::connect(openDeviceDetails, &QPushButton::toggled, diagnosticsTitle, &QWidget::setVisible);
    QObject::connect(openDeviceDetails, &QPushButton::toggled, diagnosticsFrame, &QWidget::setVisible);
    QObject::connect(openDeviceDetails, &QPushButton::toggled, deviceListScroll, [deviceListScroll](bool checked)
    {
        deviceListScroll->setVisible(!checked);
    });
    QObject::connect(openDeviceDetails, &QPushButton::toggled, openDeviceDetails, [openDeviceDetails](bool checked)
    {
        openDeviceDetails->setText(checked ? StarStudio::userText("Hide Device Details") :
                                   StarStudio::userText("Show Device Details"));
    });

    auto *workflow = panelLabel(userText("Next: connect devices, then find a target."));
    workflow->setObjectName(QStringLiteral("starStudioWorkflowL"));

    sessionLayout->addWidget(equipmentLabel);
    sessionLayout->addWidget(connectionState);
    sessionLayout->addWidget(profileLabel);
    sessionLayout->addWidget(summaryLabel);
    sessionLayout->addWidget(connectButton);
    sessionLayout->addLayout(buttonLayout);
    sessionLayout->addWidget(deviceListScroll);
    sessionLayout->addWidget(diagnosticsTitle);
    sessionLayout->addWidget(diagnosticsFrame);
    sessionLayout->addWidget(deviceSettingsScroll);
    sessionLayout->addWidget(siteLabel);
    sessionLayout->addWidget(feedbackLabel);
    sessionLayout->addWidget(assetLabel);
    sessionLayout->addWidget(openDeviceDetails);
    sessionLayout->addWidget(workflow);
    sessionLayout->addStretch(1);

    auto *simulatorPanel = new QFrame(rightLayoutWidget);
    simulatorPanel->setObjectName(QStringLiteral("essentialSimulatorPanel"));
    simulatorPanel->setAccessibleName(userText("Star Studio Equipment"));
    simulatorPanel->setAccessibleDescription(userText("Session equipment controls for the image workspace."));
    simulatorPanel->setFrameShape(QFrame::NoFrame);
    auto *simulatorLayout = new QVBoxLayout(simulatorPanel);
    simulatorLayout->setContentsMargins(0, 0, 0, 0);
    simulatorLayout->setSpacing(6);

    simulatorLayout->addWidget(sectionLabel(userText("Session Setup"), QStringLiteral("essentialSimulatorTitleL")));
    simulatorLayout->addWidget(summaryRow(simulatorPanel, QStringLiteral("essentialSimulatorCameraRow"),
                                          QStyle::SP_ComputerIcon, userText("Camera"),
                                          userText("Cool sensor enabled - gain 0 - rough focus 50")));
    simulatorLayout->addWidget(summaryRow(simulatorPanel, QStringLiteral("essentialSimulatorMountRow"),
                                          QStyle::SP_DriveNetIcon, userText("Mount"),
                                          userText("Track sky - sidereal mode")));
    simulatorLayout->addWidget(summaryRow(simulatorPanel, QStringLiteral("essentialSimulatorTrainRow"),
                                          QStyle::SP_FileDialogDetailedView, userText("Imaging Optics"),
                                          userText("Wide refractor + reducer")));
    simulatorLayout->addWidget(summaryRow(simulatorPanel, QStringLiteral("essentialSimulatorSiteRow"),
                                          QStyle::SP_DirHomeIcon, userText("Site"),
                                          userText("User setting controls visibility and local time")));
    simulatorLayout->addWidget(summaryRow(simulatorPanel, QStringLiteral("essentialSimulatorGuideRow"),
                                          QStyle::SP_DialogApplyButton, userText("Guiding"),
                                          userText("Use guide corrections when available")));

    auto *simulatorControlsButton = new QPushButton(userText("Adjust Simulator"));
    simulatorControlsButton->setObjectName(QStringLiteral("essentialSimulatorControlsB"));
    simulatorControlsButton->setCheckable(true);
    simulatorControlsButton->setIcon(QApplication::style()->standardIcon(QStyle::SP_FileDialogDetailedView));
    simulatorLayout->addWidget(simulatorControlsButton);

    auto *simulatorControls = new QWidget(simulatorPanel);
    simulatorControls->setObjectName(QStringLiteral("essentialSimulatorControlsW"));
    simulatorControls->setMinimumHeight(420);
    simulatorControls->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    simulatorControls->setVisible(false);
    auto *controlsLayout = new QGridLayout(simulatorControls);
    controlsLayout->setContentsMargins(0, 0, 0, 0);
    controlsLayout->setHorizontalSpacing(6);
    controlsLayout->setVerticalSpacing(4);

    auto *cooler = new QCheckBox(userText("Cool sensor"));
    cooler->setObjectName(QStringLiteral("essentialSimulatorCoolerCB"));
    cooler->setChecked(true);
    auto *cameraState = sectionLabel(userText("Camera"), QStringLiteral("essentialSimulatorCameraStateL"));
    auto *cameraStatus = panelLabel(userText("Live -10 C - target -10 C - gain 0 - noise 1 e- - focus blur 2 px"));
    cameraStatus->setObjectName(QStringLiteral("essentialSimulatorCameraStatusL"));
    auto *targetTemp = new QDoubleSpinBox;
    targetTemp->setObjectName(QStringLiteral("essentialSimulatorCameraTargetTempSB"));
    targetTemp->setRange(-40.0, 20.0);
    targetTemp->setValue(-10.0);
    targetTemp->setSuffix(userText(" C"));
    auto *gain = new QSpinBox;
    gain->setObjectName(QStringLiteral("essentialSimulatorGainSB"));
    gain->setRange(0, 30);
    auto *focus = new QSpinBox;
    focus->setObjectName(QStringLiteral("essentialSimulatorFocusSB"));
    focus->setRange(0, 100);
    focus->setValue(50);
    auto *tracking = new QCheckBox(userText("Track sky"));
    tracking->setObjectName(QStringLiteral("essentialSimulatorTrackingCB"));
    tracking->setChecked(true);
    auto *mountState = sectionLabel(userText("Tracking"), QStringLiteral("essentialSimulatorMountStateL"));
    auto *mountStatus = panelLabel(userText("Tracking"));
    mountStatus->setObjectName(QStringLiteral("essentialSimulatorMountStatusL"));
    auto *mountMode = new QComboBox;
    mountMode->setObjectName(QStringLiteral("essentialSimulatorMountModeCB"));
    mountMode->addItems({userText("Sidereal"), userText("Manual Move"), userText("Go To"), userText("Parked")});
    auto *train = new QComboBox;
    train->setObjectName(QStringLiteral("essentialSimulatorTrainCB"));
    train->addItems({userText("Wide refractor + reducer"),
                     userText("Main OTA native"),
                     userText("SCT + reducer"),
                     userText("Guide scope"),
                     userText("Lens + filter wheel"),
                     userText("Flat calibration")});
    auto *trainStatus = panelLabel(userText("Wide refractor + reducer"));
    trainStatus->setObjectName(QStringLiteral("essentialSimulatorTrainStatusL"));
    auto *siteFix = new QCheckBox(userText("Use site fix"));
    siteFix->setObjectName(QStringLiteral("essentialSimulatorGpsdCB"));
    siteFix->setChecked(true);
    auto *siteState = sectionLabel(userText("Live location"), QStringLiteral("essentialSimulatorSiteStateL"));
    auto *siteStatus = panelLabel(userText("Live location - 35.7N 139.7E"));
    siteStatus->setObjectName(QStringLiteral("essentialSimulatorGpsdStatusL"));
    auto *guide = new QCheckBox(userText("Use guide corrections"));
    guide->setObjectName(QStringLiteral("essentialSimulatorGuideCB"));
    guide->setChecked(true);
    auto *guideState = sectionLabel(userText("Guiding"), QStringLiteral("essentialSimulatorGuideStateL"));
    auto *guideStatus = panelLabel(userText("External input - Guiding - RMS 0.7 px"));
    guideStatus->setObjectName(QStringLiteral("essentialSimulatorGuideStatusL"));
    auto *guideMode = new QComboBox;
    guideMode->setObjectName(QStringLiteral("essentialSimulatorGuideModeCB"));
    guideMode->addItems({userText("Looping"), userText("Guiding"), userText("Dither")});

    controlsLayout->addWidget(sectionLabel(userText("Camera"), QStringLiteral("essentialSimulatorCameraSectionL")), 0, 0, 1, 2);
    controlsLayout->addWidget(cameraState, 0, 2, 1, 2);
    controlsLayout->addWidget(cooler, 1, 0, 1, 2);
    controlsLayout->addWidget(new QLabel(userText("Target temp")), 1, 2);
    controlsLayout->addWidget(targetTemp, 1, 3);
    controlsLayout->addWidget(new QLabel(userText("Gain")), 2, 0);
    controlsLayout->addWidget(gain, 2, 1);
    controlsLayout->addWidget(new QLabel(userText("Focus")), 2, 2);
    controlsLayout->addWidget(focus, 2, 3);
    controlsLayout->addWidget(cameraStatus, 3, 0, 1, 4);
    controlsLayout->addWidget(sectionLabel(userText("Mount"), QStringLiteral("essentialSimulatorMountSectionL")), 4, 0, 1, 2);
    controlsLayout->addWidget(mountState, 4, 2, 1, 2);
    controlsLayout->addWidget(tracking, 5, 0, 1, 2);
    controlsLayout->addWidget(mountMode, 5, 2, 1, 2);
    controlsLayout->addWidget(mountStatus, 6, 0, 1, 4);
    controlsLayout->addWidget(sectionLabel(userText("Imaging Optics"),
                                           QStringLiteral("essentialSimulatorTrainControlsSectionL")),
                              7, 0, 1, 4);
    controlsLayout->addWidget(train, 8, 0, 1, 4);
    controlsLayout->addWidget(trainStatus, 9, 0, 1, 4);
    controlsLayout->addWidget(sectionLabel(userText("Site"), QStringLiteral("essentialSimulatorSiteSectionL")), 10, 0, 1, 2);
    controlsLayout->addWidget(siteState, 10, 2, 1, 2);
    controlsLayout->addWidget(siteFix, 11, 0, 1, 4);
    controlsLayout->addWidget(siteStatus, 12, 0, 1, 4);
    controlsLayout->addWidget(sectionLabel(userText("Guiding"), QStringLiteral("essentialSimulatorGuideSectionL")), 13, 0, 1,
                              2);
    controlsLayout->addWidget(guideState, 13, 2, 1, 2);
    controlsLayout->addWidget(guide, 14, 0, 1, 2);
    controlsLayout->addWidget(guideMode, 14, 2, 1, 2);
    controlsLayout->addWidget(guideStatus, 15, 0, 1, 4);
    simulatorLayout->addWidget(simulatorControls);

    QObject::connect(simulatorControlsButton, &QPushButton::toggled, simulatorControls, &QWidget::setVisible);

    const auto refreshSimulator = [ = ]()
    {
        const double targetTemperature = targetTemp->value();
        const bool coolerEnabled = cooler->isChecked();
        targetTemp->setEnabled(coolerEnabled);
        const double sensorTemperature = coolerEnabled ? targetTemperature + 0.2 + gain->value() * 0.02
                                         : 18.0 + gain->value() * 0.05;
        const double cameraNoise = 1.2 + gain->value() * 0.12;
        const double focusBlur = std::abs(focus->value() - 50) * 0.04;

        cameraState->setText(coolerEnabled ? userText("Camera Cooling") : userText("Camera Warm"));
        cameraStatus->setText(coolerEnabled
                              ? userText("Live %1 C - target %2 C - gain %3 - noise %4 e- - focus blur %5 px")
                              .arg(QString::number(sensorTemperature, 'f', 1),
                                   QString::number(targetTemperature, 'f', 1),
                                   QString::number(gain->value()),
                                   QString::number(cameraNoise, 'f', 1),
                                   QString::number(focusBlur, 'f', 1))
                              : userText("Live %1 C - cooling off - gain %2 - noise %3 e- - focus blur %4 px")
                              .arg(QString::number(sensorTemperature, 'f', 1),
                                   QString::number(gain->value()),
                                   QString::number(cameraNoise, 'f', 1),
                                   QString::number(focusBlur, 'f', 1)));

        const bool trackingEnabled = tracking->isChecked();
        const QString selectedMountMode = mountMode->currentText();
        tracking->setEnabled(selectedMountMode != userText("Parked"));
        if (selectedMountMode == userText("Parked"))
        {
            mountState->setText(userText("Parked"));
            mountStatus->setText(userText("Tracking paused while parked"));
        }
        else
        {
            const double drift = trackingEnabled && selectedMountMode == userText("Sidereal") ? 0.2 : 8.0;
            mountState->setText(!trackingEnabled ? userText("Tracking off")
                                : selectedMountMode == userText("Go To") ? userText("Going to target")
                                : selectedMountMode == userText("Manual Move") ? userText("Manual motion")
                                : userText("Tracking"));
            mountStatus->setText(userText("Unparked - %1 - drift %2 arcsec/min")
                                 .arg(trackingEnabled ? selectedMountMode : userText("tracking off"),
                                      QString::number(drift, 'f', 1)));
        }

        const QHash<QString, QString> trainSummaries
        {
            { userText("Wide refractor + reducer"), userText("Short focal length train for large nebulae") },
            { userText("Main OTA native"), userText("Primary telescope at native focal length") },
            { userText("SCT + reducer"), userText("Long focal length train with reduced focal ratio") },
            { userText("Guide scope"), userText("Separate guide camera and guide optics") },
            { userText("Lens + filter wheel"), userText("Camera lens train with motorized filters") },
            { userText("Flat calibration"), userText("Flat panel and cover for calibration frames") },
        };
        trainStatus->setText(trainSummaries.value(train->currentText()));

        siteState->setText(siteFix->isChecked() ? userText("Site from GPS") : userText("Site entered manually"));
        siteStatus->setText(siteFix->isChecked() ? userText("Live location - 35.7N 139.7E")
                            : userText("User setting - 35.7N 139.7E"));

        if (!guide->isChecked())
        {
            guideMode->setEnabled(false);
            guideState->setText(userText("Guiding Off"));
            guideStatus->setText(userText("No guide corrections"));
            return;
        }

        guideMode->setEnabled(true);
        const QString selectedGuideMode = guideMode->currentText();
        const double rms = selectedGuideMode == userText("Guiding") ? 0.38
                           : selectedGuideMode == userText("Dither") ? 0.72
                           : 1.10;
        guideState->setText(selectedGuideMode == userText("Dither") ? userText("Dithering")
                            : selectedGuideMode == userText("Looping") ? userText("Looping")
                            : userText("Guiding"));
        guideStatus->setText(userText("External input - %1 - RMS %2 px")
                             .arg(selectedGuideMode, QString::number(rms, 'f', 2)));
    };

    QObject::connect(cooler, &QCheckBox::toggled, simulatorPanel, refreshSimulator);
    QObject::connect(targetTemp, qOverload<double>(&QDoubleSpinBox::valueChanged), simulatorPanel, refreshSimulator);
    QObject::connect(gain, qOverload<int>(&QSpinBox::valueChanged), simulatorPanel, refreshSimulator);
    QObject::connect(focus, qOverload<int>(&QSpinBox::valueChanged), simulatorPanel, refreshSimulator);
    QObject::connect(tracking, &QCheckBox::toggled, simulatorPanel, refreshSimulator);
    QObject::connect(mountMode, &QComboBox::currentTextChanged, simulatorPanel, refreshSimulator);
    QObject::connect(train, &QComboBox::currentTextChanged, simulatorPanel, refreshSimulator);
    QObject::connect(siteFix, &QCheckBox::toggled, simulatorPanel, refreshSimulator);
    QObject::connect(guide, &QCheckBox::toggled, simulatorPanel, refreshSimulator);
    QObject::connect(guideMode, &QComboBox::currentTextChanged, simulatorPanel, refreshSimulator);
    refreshSimulator();

    rightLayout->addWidget(simulatorPanel);
    rightLayout->addWidget(sessionPanel);
    rightLayout->addStretch(1);
    rightPanelScroll->setWidget(rightLayoutWidget);

    QObject::connect(connectButton, &QPushButton::clicked, root, [ = ]()
    {
        *captureDevices = attachOrReplaceDevice(*captureDevices, connectedSimulatorCamera());
        const auto previewStatus = capturePreviewStatusForDevices(*captureDevices, defaultPreviewRequest(), *lastPreviewFrame);
        connectionState->setText(userText("Simulator equipment connected"));
        summaryLabel->setText(userText("5 connected - ready for target selection"));
        feedbackLabel->setText(userText("Camera, Mount, Imaging Optics, Site, and Guiding simulators are ready."));
        previewStatusLabel->setText(previewStatus.statusText);
        workflow->setText(userText("Next: find a target, then capture a preview."));
        connectButton->setText(userText("Devices Connected"));
        connectButton->setEnabled(false);
    });

    QObject::connect(findTarget, &QPushButton::clicked, root, [ = ]()
    {
        targetStatus->setText(userText("Target selected: M42 Orion Nebula"));
        centerStatus->setText(userText("Ready to center target"));
        preview->setText(userText("Target selected: M42 Orion Nebula\nCapture a preview to inspect framing."));
        workflow->setText(userText("Next: go to the target, center it, then capture a preview."));
        feedbackLabel->setText(userText("Target Finder selected a visible default target for the simulator session."));
        goToTarget->setEnabled(true);
        centerTarget->setEnabled(true);
        planTarget->setEnabled(true);
        capturePreview->setEnabled(true);
        startSequence->setEnabled(true);
    });

    QObject::connect(goToTarget, &QPushButton::clicked, root, [ = ]()
    {
        centerStatus->setText(userText("Mount going to M42 Orion Nebula"));
        mountMode->setCurrentText(userText("Go To"));
        workflow->setText(userText("Next: center the target with a solve frame."));
    });

    QObject::connect(centerTarget, &QPushButton::clicked, root, [ = ]()
    {
        centerStatus->setText(userText("Target centered"));
        preview->setText(userText("Solved preview frame\nM42 Orion Nebula centered in the image workspace."));
        workflow->setText(userText("Next: capture a preview or add the target to the plan."));
    });

    QObject::connect(planTarget, &QPushButton::clicked, root, [ = ]()
    {
        workflow->setText(userText("Plan ready: M42 Orion Nebula preview sequence queued."));
        feedbackLabel->setText(userText("The simulator target was added to the current imaging plan."));
    });

    QObject::connect(capturePreview, &QPushButton::clicked, root, [ = ]()
    {
        const auto readyStatus = capturePreviewStatusForDevices(*captureDevices, defaultPreviewRequest(), *lastPreviewFrame);
        if (!readyStatus.previewAllowed)
        {
            preview->setText(capturePreviewText(readyStatus));
            previewStatusLabel->setText(readyStatus.statusText);
            workflow->setText(readyStatus.nextStepText);
            return;
        }

        const auto runningStatus = beginPreviewCapture(queuePreviewCapture(readyStatus));
        const CaptureFrameSummary frame =
        {
            .imageId = QStringLiteral("sim-preview-0001"),
            .targetName = runningStatus.request.targetName,
            .exposureSeconds = runningStatus.request.exposureSeconds,
            .summaryText = userText("Stars are visible - focus blur and guiding RMS are shown in Session Setup."),
        };
        const auto completedStatus = completePreviewCapture(runningStatus, frame);
        *lastPreviewFrame = completedStatus.lastFrame;
        preview->setText(capturePreviewText(completedStatus));
        previewStatusLabel->setText(completedStatus.statusText);
        lastFrameLabel->setText(userText("Last frame %1 - %2 s - %3")
                                .arg(completedStatus.lastFrame.imageId,
                                     QString::number(completedStatus.lastFrame.exposureSeconds, 'f', 1),
                                     completedStatus.lastFrame.summaryText));
        centerStatus->setText(capturePreviewStateText(completedStatus.state));
        workflow->setText(completedStatus.nextStepText);
    });

    QObject::connect(startSequence, &QPushButton::clicked, root, [ = ]()
    {
        preview->setText(userText("Sequence running\nCapturing simulator light frames for M42 Orion Nebula."));
        centerStatus->setText(userText("Sequence running"));
        workflow->setText(userText("Next: monitor guiding and review captured frames."));
    });

    QObject::connect(openSkyMap, &QPushButton::clicked, root, [ = ]()
    {
        centerStatus->setText(userText("Star Map opened as a secondary target view"));
        feedbackLabel->setText(userText("The image workspace stays primary while the Star Map supports target selection."));
    });

    QObject::connect(addButton, &QPushButton::clicked, root, [ = ]()
    {
        openDeviceDetails->setChecked(true);
        feedbackLabel->setText(userText("Device list draft created from the simulator defaults."));
        workflow->setText(userText("Next: review device details or connect devices."));
    });

    QObject::connect(editButton, &QPushButton::clicked, root, [ = ]()
    {
        openDeviceDetails->setChecked(true);
        feedbackLabel->setText(userText("Saved device list details are ready to edit in Star Studio."));
    });

    QObject::connect(advanced, &QPushButton::toggled, root, [ = ](bool checked)
    {
        openDeviceDetails->setChecked(checked);
        simulatorControlsButton->setChecked(checked);
        workflow->setText(checked ? userText("Advanced simulator and device details are visible.")
                          : userText("Next: connect devices, then find a target."));
    });

    rootLayout->addWidget(workspace, 1);
    rootLayout->addWidget(rightPanelScroll);
    return root;
}
}
