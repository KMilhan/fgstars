/*
    SPDX-FileCopyrightText: 2026 Star Studio contributors

    SPDX-License-Identifier: AGPL-3.0-or-later
*/

#include "capture.h"

#include "translation.h"

namespace StarStudio
{
namespace
{
DeviceStatus cameraDevice(const QList<DeviceStatus> &devices)
{
    for (const auto &device : devices)
    {
        if (device.role == DeviceRole::Camera)
        {
            return device;
        }
    }

    return {};
}
}

CaptureWorkspaceState defaultCaptureWorkspaceState()
{
    return
    {
        .title = userText("Image Workspace"),
        .placeholderText = userText("No image loaded"),
        .accessibleDescription = userText("Primary workspace for capture preview and frame inspection."),
        .minimumWidth = 720,
        .previewMinimumHeight = 360,
    };
}

CapturePreviewRequest defaultPreviewRequest()
{
    return
    {
        .targetName = userText("M42 Orion Nebula"),
        .exposureSeconds = 5.0,
        .gain = 0,
        .cameraSessionId = {},
    };
}

QString capturePreviewStateText(CapturePreviewState state)
{
    switch (state)
    {
        case CapturePreviewState::WaitingForCamera:
            return userText("Waiting for camera");
        case CapturePreviewState::Ready:
            return userText("Preview ready");
        case CapturePreviewState::Pending:
            return userText("Preview queued");
        case CapturePreviewState::Running:
            return userText("Preview running");
        case CapturePreviewState::Completed:
            return userText("Preview captured");
        case CapturePreviewState::Blocked:
            return userText("Preview blocked");
        case CapturePreviewState::Failed:
            return userText("Preview failed");
    }

    return userText("Waiting for camera");
}

CapturePreviewStatus capturePreviewStatusForDevices(const QList<DeviceStatus> &devices,
        const CapturePreviewRequest &request,
        const CaptureFrameSummary &lastFrame)
{
    const auto camera = cameraDevice(devices);
    if (!camera.captureReady || camera.connectionState != DeviceConnectionState::Connected)
    {
        return
        {
            .state = CapturePreviewState::WaitingForCamera,
            .request = request,
            .lastFrame = lastFrame,
            .blockingDependency =
            {
                .role = DeviceRole::Camera,
                .deviceName = camera.displayName.isEmpty() ? deviceRoleText(DeviceRole::Camera) : camera.displayName,
                .reason = userText("Camera is not capture-ready"),
            },
            .previewAllowed = false,
            .statusText = userText("Connect a capture-ready camera before preview."),
            .nextStepText = userText("Connect or repair the camera, then request a preview."),
        };
    }

    if (camera.sessionState == DeviceSessionState::Uncertain)
    {
        return
        {
            .state = CapturePreviewState::Blocked,
            .request = request,
            .lastFrame = lastFrame,
            .blockingDependency =
            {
                .role = DeviceRole::Camera,
                .deviceName = camera.displayName,
                .reason = camera.sessionProblemText.isEmpty() ? userText("Camera session needs attention") : camera.sessionProblemText,
            },
            .previewAllowed = false,
            .statusText = userText("Camera session needs attention before preview."),
            .nextStepText = userText("Repair the camera session without clearing the last frame."),
        };
    }

    auto readyRequest = request;
    if (readyRequest.cameraSessionId.isEmpty())
    {
        readyRequest.cameraSessionId = camera.sessionId;
    }

    return
    {
        .state = CapturePreviewState::Ready,
        .request = readyRequest,
        .lastFrame = lastFrame,
        .blockingDependency = {},
        .previewAllowed = true,
        .statusText = userText("Camera ready for preview."),
        .nextStepText = userText("Capture a preview frame."),
    };
}

CapturePreviewStatus beginPreviewCapture(const CapturePreviewStatus &readyStatus)
{
    auto updated = readyStatus;
    if (!readyStatus.previewAllowed)
    {
        updated.state = CapturePreviewState::Blocked;
        updated.statusText = userText("Preview cannot start yet.");
        updated.nextStepText = readyStatus.nextStepText;
        return updated;
    }

    updated.state = CapturePreviewState::Running;
    updated.statusText = userText("Capturing preview for %1.").arg(readyStatus.request.targetName);
    updated.nextStepText = userText("Keep the image workspace visible while the frame downloads.");
    return updated;
}

CapturePreviewStatus queuePreviewCapture(const CapturePreviewStatus &readyStatus)
{
    auto updated = readyStatus;
    if (!readyStatus.previewAllowed)
    {
        updated.state = CapturePreviewState::Blocked;
        updated.statusText = userText("Preview cannot start yet.");
        updated.nextStepText = readyStatus.nextStepText;
        return updated;
    }

    updated.state = CapturePreviewState::Pending;
    updated.statusText = userText("Preview queued for %1.").arg(readyStatus.request.targetName);
    updated.nextStepText = userText("Start the preview when the camera is idle.");
    return updated;
}

CapturePreviewStatus completePreviewCapture(const CapturePreviewStatus &runningStatus, const CaptureFrameSummary &frame)
{
    auto updated = runningStatus;
    updated.state = CapturePreviewState::Completed;
    updated.lastFrame = frame;
    updated.previewAllowed = true;
    updated.statusText = userText("Preview captured: %1.").arg(frame.summaryText);
    updated.nextStepText = userText("Inspect the last frame or adjust focus before the next exposure.");
    return updated;
}

CapturePreviewStatus failPreviewCapture(const CapturePreviewStatus &runningStatus, const CaptureDependencyProblem &problem)
{
    auto updated = runningStatus;
    updated.state = CapturePreviewState::Failed;
    updated.blockingDependency = problem;
    updated.previewAllowed = false;
    updated.statusText = userText("Preview failed at %1: %2.").arg(problem.deviceName, problem.reason);
    updated.nextStepText = userText("Repair %1 and keep the last frame visible.").arg(problem.deviceName);
    return updated;
}

CapturePreviewStatus blockPreviewCaptureForDependency(const CapturePreviewStatus &status,
        const CaptureDependencyProblem &problem)
{
    auto updated = status;
    updated.state = CapturePreviewState::Blocked;
    updated.blockingDependency = problem;
    updated.previewAllowed = false;
    updated.statusText = userText("%1 blocks preview: %2.").arg(problem.deviceName, problem.reason);
    updated.nextStepText = userText("Repair %1 without clearing the last frame.").arg(problem.deviceName);
    return updated;
}

QString capturePreviewText(const CapturePreviewStatus &status)
{
    if (status.state == CapturePreviewState::Completed)
    {
        return userText("Preview frame captured\n%1").arg(status.lastFrame.summaryText);
    }

    if (!status.lastFrame.imageId.isEmpty())
    {
        return userText("%1\nLast frame %2: %3")
               .arg(capturePreviewStateText(status.state), status.lastFrame.imageId, status.lastFrame.summaryText);
    }

    return userText("%1\n%2").arg(capturePreviewStateText(status.state), status.statusText);
}
}
