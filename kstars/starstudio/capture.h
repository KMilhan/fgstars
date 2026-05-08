/*
    SPDX-FileCopyrightText: 2026 Star Studio contributors

    SPDX-License-Identifier: AGPL-3.0-or-later
*/

#pragma once

#include "devices.h"

#include <QList>
#include <QString>

namespace StarStudio
{
enum class CapturePreviewState
{
    WaitingForCamera,
    Ready,
    Pending,
    Running,
    Completed,
    Blocked,
    Failed
};

struct CaptureWorkspaceState
{
    QString title;
    QString placeholderText;
    QString accessibleDescription;
    int minimumWidth = 720;
    int previewMinimumHeight = 360;
};

struct CapturePreviewRequest
{
    QString targetName;
    double exposureSeconds = 5.0;
    int gain = 0;
    QString cameraSessionId;
};

struct CaptureFrameSummary
{
    QString imageId;
    QString targetName;
    double exposureSeconds = 0.0;
    QString summaryText;
};

struct CaptureDependencyProblem
{
    DeviceRole role = DeviceRole::Camera;
    QString deviceName;
    QString reason;
};

struct CapturePreviewStatus
{
    CapturePreviewState state = CapturePreviewState::WaitingForCamera;
    CapturePreviewRequest request;
    CaptureFrameSummary lastFrame;
    CaptureDependencyProblem blockingDependency;
    bool previewAllowed = false;
    QString statusText;
    QString nextStepText;
};

CaptureWorkspaceState defaultCaptureWorkspaceState();
CapturePreviewRequest defaultPreviewRequest();
CapturePreviewStatus capturePreviewStatusForDevices(const QList<DeviceStatus> &devices,
        const CapturePreviewRequest &request = defaultPreviewRequest(),
        const CaptureFrameSummary &lastFrame = {});
CapturePreviewStatus queuePreviewCapture(const CapturePreviewStatus &readyStatus);
CapturePreviewStatus beginPreviewCapture(const CapturePreviewStatus &readyStatus);
CapturePreviewStatus completePreviewCapture(const CapturePreviewStatus &runningStatus, const CaptureFrameSummary &frame);
CapturePreviewStatus failPreviewCapture(const CapturePreviewStatus &runningStatus, const CaptureDependencyProblem &problem);
CapturePreviewStatus blockPreviewCaptureForDependency(const CapturePreviewStatus &status,
        const CaptureDependencyProblem &problem);
QString capturePreviewStateText(CapturePreviewState state);
QString capturePreviewText(const CapturePreviewStatus &status);
}
