/*
    SPDX-FileCopyrightText: 2026 Star Studio contributors

    SPDX-License-Identifier: AGPL-3.0-or-later
*/

#pragma once

#include <QList>
#include <QString>

namespace StarStudio
{
enum class DeviceRole
{
    Camera,
    Mount,
    Focuser,
    FilterWheel,
    Auxiliary,
    Site
};

enum class DeviceActivationState
{
    Available,
    Starting,
    Running,
    Connected,
    Failed,
    Stopped
};

enum class DeviceConnectionState
{
    Desired,
    Connected,
    Problem
};

enum class DeviceSessionState
{
    Normal,
    Uncertain
};

struct DevicePropertySummary
{
    QString label;
    QString value;
    DeviceConnectionState state = DeviceConnectionState::Desired;
};

struct DevicePropertyGroup
{
    QString label;
    QList<DevicePropertySummary> properties;
};

struct DeviceStatus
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
    QList<DevicePropertyGroup> groups;
};

QList<DeviceStatus> defaultDeviceStatuses();
QList<DeviceStatus> attachOrReplaceDevice(const QList<DeviceStatus> &devices, const DeviceStatus &device);
QList<DeviceStatus> failDevice(const QList<DeviceStatus> &devices, DeviceRole role, const QString &reason);
QList<DeviceStatus> markSessionProblem(const QList<DeviceStatus> &devices, const QString &sessionId, const QString &reason);
QString deviceRoleText(DeviceRole role);
QString deviceActivationStateText(DeviceActivationState state);
QString deviceConnectionStateText(DeviceConnectionState state);
QString deviceSessionStateText(DeviceSessionState state);
}
