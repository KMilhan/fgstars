/*
    SPDX-FileCopyrightText: 2026 Star Studio contributors

    SPDX-License-Identifier: AGPL-3.0-or-later
*/

#include "shellwindow.h"

#include "runtime.h"
#include "settings.h"
#include "workspace.h"

#include <QVBoxLayout>
#include <QWidget>

namespace StarStudio
{
ShellWindow::ShellWindow(QWidget *parent)
    : QMainWindow(parent)
{
    const auto runtime = defaultRuntimeState();
    setObjectName(QStringLiteral("starStudioShell"));
    setWindowTitle(runtime.windowTitle);
    setWindowFlags((windowFlags() | Qt::Window | Qt::WindowTitleHint | Qt::WindowSystemMenuHint |
                    Qt::WindowMinMaxButtonsHint | Qt::WindowCloseButtonHint) & ~Qt::FramelessWindowHint);
    resize(1180, 720);

    const SettingsStore settings;
    auto *root = new QWidget(this);
    root->setObjectName(QStringLiteral("starStudioWindowRoot"));

    auto *layout = new QVBoxLayout(root);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    layout->addWidget(createWorkspaceWidget(settings.deviceListPreference()), 1);

    setCentralWidget(root);
}
}
