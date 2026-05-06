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
        case DeviceRole::Site:
            return userText("Site");
    }

    return userText("Camera");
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

QList<DeviceStatus> defaultDeviceStatuses()
{
    const auto site = defaultSiteStatus();
    return
    {
        {
            .role = DeviceRole::Camera,
            .connectionState = DeviceConnectionState::Desired,
            .displayName = deviceRoleText(DeviceRole::Camera),
            .stateText = deviceConnectionStateText(DeviceConnectionState::Desired),
        },
        {
            .role = DeviceRole::Mount,
            .connectionState = DeviceConnectionState::Desired,
            .displayName = deviceRoleText(DeviceRole::Mount),
            .stateText = deviceConnectionStateText(DeviceConnectionState::Desired),
        },
        {
            .role = DeviceRole::Site,
            .connectionState = DeviceConnectionState::Problem,
            .displayName = deviceRoleText(DeviceRole::Site),
            .stateText = siteSourceText(site.source),
        },
    };
}
}
