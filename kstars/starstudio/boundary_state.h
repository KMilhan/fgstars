/*
    SPDX-FileCopyrightText: 2026 Star Studio contributors

    SPDX-License-Identifier: AGPL-3.0-or-later
*/

#pragma once

#include "capture.h"
#include "devices.h"

#include <QByteArray>
#include <QList>
#include <QString>

namespace StarStudio
{
struct ProcessDeviceStatus
{
    DeviceRole role = DeviceRole::Camera;
    DeviceActivationState activationState = DeviceActivationState::Available;
    DeviceConnectionState connectionState = DeviceConnectionState::Desired;
    DeviceSessionState sessionState = DeviceSessionState::Normal;
    QString displayName;
    QString stateText;
    QString driverLabel;
    QString sessionId;
    QString sessionProblemText;
    QString lastKnownStateText;
    bool captureReady = false;
};

struct ProcessCapturePreviewStatus
{
    CapturePreviewState state = CapturePreviewState::WaitingForCamera;
    QString targetName;
    double exposureSeconds = 0.0;
    int gain = 0;
    QString cameraSessionId;
    QString lastFrameImageId;
    QString lastFrameTargetName;
    double lastFrameExposureSeconds = 0.0;
    QString lastFrameSummaryText;
    DeviceRole blockingRole = DeviceRole::Camera;
    QString blockingDeviceName;
    QString blockingReason;
    bool previewAllowed = false;
    QString statusText;
    QString nextStepText;
};

struct ProcessBoundaryState
{
    QList<ProcessDeviceStatus> devices;
    ProcessCapturePreviewStatus capturePreview;
};

ProcessDeviceStatus processDeviceStatusFromDeviceStatus(const DeviceStatus &status);
ProcessCapturePreviewStatus processCapturePreviewStatusFromCapturePreviewStatus(const CapturePreviewStatus &status);
ProcessBoundaryState processBoundaryStateFromModels(const QList<DeviceStatus> &devices,
        const CapturePreviewStatus &captureStatus);
QByteArray processBoundaryStateJson(const ProcessBoundaryState &state);
}
