/*
    SPDX-FileCopyrightText: 2026 Star Studio contributors

    SPDX-License-Identifier: AGPL-3.0-or-later
*/

#include "shellwindow.h"

#include "runtime.h"
#include "settings.h"
#include "workspace.h"

namespace StarStudio
{
ShellWindow::ShellWindow(QWidget *parent)
    : QMainWindow(parent)
{
    const auto runtime = defaultRuntimeState();
    setObjectName(QStringLiteral("starStudioShell"));
    setWindowTitle(runtime.windowTitle);
    resize(1180, 720);
    const SettingsStore settings;
    setCentralWidget(createWorkspaceWidget(settings.deviceListPreference()));
}
}
