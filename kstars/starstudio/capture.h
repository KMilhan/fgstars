/*
    SPDX-FileCopyrightText: 2026 Star Studio contributors

    SPDX-License-Identifier: AGPL-3.0-or-later
*/

#pragma once

#include <QString>

namespace StarStudio
{
struct CaptureWorkspaceState
{
    QString title;
    QString placeholderText;
    QString accessibleDescription;
    int minimumWidth = 720;
    int previewMinimumHeight = 360;
};

CaptureWorkspaceState defaultCaptureWorkspaceState();
}
