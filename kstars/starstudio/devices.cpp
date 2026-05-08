/*
    SPDX-FileCopyrightText: 2026 Star Studio contributors

    SPDX-License-Identifier: AGPL-3.0-or-later
*/

#include "devices.h"

#include "astro.h"
#include "translation.h"

namespace StarStudio
{
QString deviceRoleText(DeviceRole role)
{
    switch (role)
    {
        case DeviceRole::Camera:
            return userText("Camera");
        case DeviceRole::Mount:
            return userText("Mount");
        case DeviceRole::Focuser:
            return userText("Focuser");
        case DeviceRole::FilterWheel:
            return userText("Filter Wheel");
        case DeviceRole::Auxiliary:
            return userText("Auxiliary");
        case DeviceRole::Site:
            return userText("Site");
    }

    return userText("Camera");
}

QString deviceActivationStateText(DeviceActivationState state)
{
    switch (state)
    {
        case DeviceActivationState::Available:
            return userText("Available");
        case DeviceActivationState::Starting:
            return userText("Starting");
        case DeviceActivationState::Running:
            return userText("Running");
        case DeviceActivationState::Connected:
            return userText("Connected");
        case DeviceActivationState::Failed:
            return userText("Needs attention");
        case DeviceActivationState::Stopped:
            return userText("Stopped");
    }

    return userText("Available");
}

QString deviceConnectionStateText(DeviceConnectionState state)
{
    switch (state)
    {
        case DeviceConnectionState::Desired:
            return userText("Not connected");
        case DeviceConnectionState::Connected:
            return userText("Connected");
        case DeviceConnectionState::Problem:
            return userText("Needs attention");
    }

    return userText("Not connected");
}

QString deviceSessionStateText(DeviceSessionState state)
{
    switch (state)
    {
        case DeviceSessionState::Normal:
            return userText("Session ready");
        case DeviceSessionState::Uncertain:
            return userText("Session needs attention");
    }

    return userText("Session ready");
}

QList<DeviceStatus> defaultDeviceStatuses()
{
    const auto site = defaultSiteStatus();
    return
    {
        {
            .role = DeviceRole::Camera,
            .activationState = DeviceActivationState::Available,
            .connectionState = DeviceConnectionState::Desired,
            .sessionState = DeviceSessionState::Normal,
            .displayName = deviceRoleText(DeviceRole::Camera),
            .stateText = deviceConnectionStateText(DeviceConnectionState::Desired),
            .driverLabel = userText("Camera driver default"),
            .sessionId = {},
            .sessionProblemText = {},
            .lastKnownStateText = {},
            .captureReady = false,
            .groups =
            {
                {
                    .label = userText("Capture"),
                    .properties =
                    {
                        {
                            .label = userText("Preview"),
                            .value = userText("Starts only when requested"),
                        },
                    },
                },
            },
        },
        {
            .role = DeviceRole::Mount,
            .activationState = DeviceActivationState::Available,
            .connectionState = DeviceConnectionState::Desired,
            .sessionState = DeviceSessionState::Normal,
            .displayName = deviceRoleText(DeviceRole::Mount),
            .stateText = deviceConnectionStateText(DeviceConnectionState::Desired),
            .driverLabel = userText("Mount driver default"),
            .sessionId = {},
            .sessionProblemText = {},
            .lastKnownStateText = {},
            .captureReady = false,
            .groups = {},
        },
        {
            .role = DeviceRole::Site,
            .activationState = DeviceActivationState::Connected,
            .connectionState = DeviceConnectionState::Problem,
            .sessionState = DeviceSessionState::Normal,
            .displayName = deviceRoleText(DeviceRole::Site),
            .stateText = siteSourceText(site.source),
            .driverLabel = userText("Saved site"),
            .sessionId = {},
            .sessionProblemText = {},
            .lastKnownStateText = {},
            .captureReady = false,
            .groups = {},
        },
    };
}

QList<DeviceStatus> attachOrReplaceDevice(const QList<DeviceStatus> &devices, const DeviceStatus &device)
{
    auto updated = devices;
    for (auto &existing : updated)
    {
        if (existing.role == device.role)
        {
            existing = device;
            return updated;
        }
    }

    updated.append(device);
    return updated;
}

QList<DeviceStatus> failDevice(const QList<DeviceStatus> &devices, DeviceRole role, const QString &reason)
{
    auto updated = devices;
    for (auto &device : updated)
    {
        if (device.role != role)
        {
            continue;
        }

        device.activationState = DeviceActivationState::Failed;
        device.connectionState = DeviceConnectionState::Problem;
        device.stateText = reason.isEmpty() ? deviceActivationStateText(DeviceActivationState::Failed) : reason;
        device.captureReady = false;
    }

    return updated;
}

QList<DeviceStatus> markSessionProblem(const QList<DeviceStatus> &devices, const QString &sessionId, const QString &reason)
{
    auto updated = devices;
    for (auto &device : updated)
    {
        if (device.sessionId != sessionId)
        {
            continue;
        }

        device.sessionState = DeviceSessionState::Uncertain;
        device.sessionProblemText = reason;
        device.lastKnownStateText = device.stateText;
    }

    return updated;
}
}
