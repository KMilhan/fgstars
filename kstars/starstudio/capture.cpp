/*
    SPDX-FileCopyrightText: 2026 Star Studio contributors

    SPDX-License-Identifier: AGPL-3.0-or-later
*/

#include "capture.h"

#include "translation.h"

namespace StarStudio
{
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
}
