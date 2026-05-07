/*
    SPDX-FileCopyrightText: 2026 Star Studio contributors

    SPDX-License-Identifier: AGPL-3.0-or-later
*/

#include "style.h"

#include <QApplication>
#include <QByteArray>
#include <QtGlobal>

namespace
{
void setDefaultEnvironment(const char *name, const char *value)
{
    if (qEnvironmentVariableIsEmpty(name))
    {
        qputenv(name, QByteArray(value));
    }
}
}

namespace StarStudio
{
void configureNativeIntegration()
{
    setDefaultEnvironment("QT_QPA_PLATFORM", "wayland;xcb");
    setDefaultEnvironment("QT_QPA_PLATFORMTHEME", "xdgdesktopportal");
    setDefaultEnvironment("QT_WAYLAND_DECORATION", "adwaita");
}

void applyApplicationStyle(QApplication &app)
{
    app.setProperty("starStudioNativeIntegration", true);
    app.setProperty("starStudioPlatformTheme", qEnvironmentVariable("QT_QPA_PLATFORMTHEME"));
    app.setProperty("starStudioWaylandDecoration", qEnvironmentVariable("QT_WAYLAND_DECORATION"));
}
}
