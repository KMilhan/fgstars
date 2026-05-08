/*
    SPDX-FileCopyrightText: 2026 Star Studio contributors

    SPDX-License-Identifier: AGPL-3.0-or-later
*/

#include "boundary_state.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

namespace StarStudio
{
namespace
{
QString deviceRoleId(DeviceRole role)
{
    switch (role)
    {
        case DeviceRole::Camera:
            return QStringLiteral("camera");
        case DeviceRole::Mount:
            return QStringLiteral("mount");
        case DeviceRole::Focuser:
            return QStringLiteral("focuser");
        case DeviceRole::FilterWheel:
            return QStringLiteral("filter-wheel");
        case DeviceRole::Auxiliary:
            return QStringLiteral("auxiliary");
        case DeviceRole::Site:
            return QStringLiteral("site");
    }

    return QStringLiteral("camera");
}

QString activationStateId(DeviceActivationState state)
{
    switch (state)
    {
        case DeviceActivationState::Available:
            return QStringLiteral("available");
        case DeviceActivationState::Starting:
            return QStringLiteral("starting");
        case DeviceActivationState::Running:
            return QStringLiteral("running");
        case DeviceActivationState::Connected:
            return QStringLiteral("connected");
        case DeviceActivationState::Failed:
            return QStringLiteral("failed");
        case DeviceActivationState::Stopped:
            return QStringLiteral("stopped");
    }

    return QStringLiteral("available");
}

QString connectionStateId(DeviceConnectionState state)
{
    switch (state)
    {
        case DeviceConnectionState::Desired:
            return QStringLiteral("desired");
        case DeviceConnectionState::Connected:
            return QStringLiteral("connected");
        case DeviceConnectionState::Problem:
            return QStringLiteral("problem");
    }

    return QStringLiteral("desired");
}

QString sessionStateId(DeviceSessionState state)
{
    switch (state)
    {
        case DeviceSessionState::Normal:
            return QStringLiteral("normal");
        case DeviceSessionState::Uncertain:
            return QStringLiteral("uncertain");
    }

    return QStringLiteral("normal");
}

QString previewStateId(CapturePreviewState state)
{
    switch (state)
    {
        case CapturePreviewState::WaitingForCamera:
            return QStringLiteral("waiting-for-camera");
        case CapturePreviewState::Ready:
            return QStringLiteral("ready");
        case CapturePreviewState::Pending:
            return QStringLiteral("pending");
        case CapturePreviewState::Running:
            return QStringLiteral("running");
        case CapturePreviewState::Completed:
            return QStringLiteral("completed");
        case CapturePreviewState::Blocked:
            return QStringLiteral("blocked");
        case CapturePreviewState::Failed:
            return QStringLiteral("failed");
    }

    return QStringLiteral("waiting-for-camera");
}

QJsonObject deviceToJson(const ProcessDeviceStatus &device)
{
    return
    {
        {QStringLiteral("role"), deviceRoleId(device.role)},
        {QStringLiteral("activationState"), activationStateId(device.activationState)},
        {QStringLiteral("connectionState"), connectionStateId(device.connectionState)},
        {QStringLiteral("sessionState"), sessionStateId(device.sessionState)},
        {QStringLiteral("displayName"), device.displayName},
        {QStringLiteral("stateText"), device.stateText},
        {QStringLiteral("driverLabel"), device.driverLabel},
        {QStringLiteral("sessionId"), device.sessionId},
        {QStringLiteral("sessionProblemText"), device.sessionProblemText},
        {QStringLiteral("lastKnownStateText"), device.lastKnownStateText},
        {QStringLiteral("captureReady"), device.captureReady},
    };
}

QJsonObject captureStatusToJson(const ProcessCapturePreviewStatus &status)
{
    return
    {
        {QStringLiteral("state"), previewStateId(status.state)},
        {
            QStringLiteral("request"),
            QJsonObject
            {
                {QStringLiteral("targetName"), status.targetName},
                {QStringLiteral("exposureSeconds"), status.exposureSeconds},
                {QStringLiteral("gain"), status.gain},
                {QStringLiteral("cameraSessionId"), status.cameraSessionId},
            }
        },
        {
            QStringLiteral("lastFrame"),
            QJsonObject
            {
                {QStringLiteral("imageId"), status.lastFrameImageId},
                {QStringLiteral("targetName"), status.lastFrameTargetName},
                {QStringLiteral("exposureSeconds"), status.lastFrameExposureSeconds},
                {QStringLiteral("summaryText"), status.lastFrameSummaryText},
            }
        },
        {
            QStringLiteral("blockingDependency"),
            QJsonObject
            {
                {QStringLiteral("role"), deviceRoleId(status.blockingRole)},
                {QStringLiteral("deviceName"), status.blockingDeviceName},
                {QStringLiteral("reason"), status.blockingReason},
            }
        },
        {QStringLiteral("previewAllowed"), status.previewAllowed},
        {QStringLiteral("statusText"), status.statusText},
        {QStringLiteral("nextStepText"), status.nextStepText},
    };
}
}

ProcessDeviceStatus processDeviceStatusFromDeviceStatus(const DeviceStatus &status)
{
    return
    {
        .role = status.role,
        .activationState = status.activationState,
        .connectionState = status.connectionState,
        .sessionState = status.sessionState,
        .displayName = status.displayName,
        .stateText = status.stateText,
        .driverLabel = status.driverLabel,
        .sessionId = status.sessionId,
        .sessionProblemText = status.sessionProblemText,
        .lastKnownStateText = status.lastKnownStateText,
        .captureReady = status.captureReady,
    };
}

ProcessCapturePreviewStatus processCapturePreviewStatusFromCapturePreviewStatus(const CapturePreviewStatus &status)
{
    return
    {
        .state = status.state,
        .targetName = status.request.targetName,
        .exposureSeconds = status.request.exposureSeconds,
        .gain = status.request.gain,
        .cameraSessionId = status.request.cameraSessionId,
        .lastFrameImageId = status.lastFrame.imageId,
        .lastFrameTargetName = status.lastFrame.targetName,
        .lastFrameExposureSeconds = status.lastFrame.exposureSeconds,
        .lastFrameSummaryText = status.lastFrame.summaryText,
        .blockingRole = status.blockingDependency.role,
        .blockingDeviceName = status.blockingDependency.deviceName,
        .blockingReason = status.blockingDependency.reason,
        .previewAllowed = status.previewAllowed,
        .statusText = status.statusText,
        .nextStepText = status.nextStepText,
    };
}

ProcessBoundaryState processBoundaryStateFromModels(const QList<DeviceStatus> &devices,
        const CapturePreviewStatus &captureStatus)
{
    ProcessBoundaryState state;
    for (const auto &device : devices)
    {
        state.devices.append(processDeviceStatusFromDeviceStatus(device));
    }
    state.capturePreview = processCapturePreviewStatusFromCapturePreviewStatus(captureStatus);
    return state;
}

QByteArray processBoundaryStateJson(const ProcessBoundaryState &state)
{
    QJsonArray deviceArray;
    for (const auto &device : state.devices)
    {
        deviceArray.append(deviceToJson(device));
    }

    const QJsonObject root =
    {
        {QStringLiteral("schema"), QStringLiteral("starstudio.process-boundary-state.v1")},
        {QStringLiteral("devices"), deviceArray},
        {QStringLiteral("capturePreview"), captureStatusToJson(state.capturePreview)},
    };
    return QJsonDocument(root).toJson(QJsonDocument::Compact);
}
}
