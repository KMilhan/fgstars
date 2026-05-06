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
    Site
};

enum class DeviceConnectionState
{
    Desired,
    Connected,
    Problem
};

struct DeviceStatus
{
    DeviceRole role = DeviceRole::Camera;
    DeviceConnectionState connectionState = DeviceConnectionState::Desired;
    QString displayName;
    QString stateText;
};

QList<DeviceStatus> defaultDeviceStatuses();
QString deviceRoleText(DeviceRole role);
QString deviceConnectionStateText(DeviceConnectionState state);
}
