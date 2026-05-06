/*
    SPDX-FileCopyrightText: 2026 Star Studio contributors

    SPDX-License-Identifier: AGPL-3.0-or-later
*/

#include "runtime.h"

#include "translation.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QVariant>

namespace StarStudio
{
RuntimeState defaultRuntimeState()
{
    return
    {
        .applicationName = QStringLiteral("starstudio"),
        .applicationVersion = QStringLiteral("0.1"),
        .windowTitle = userText("Star Studio"),
        .starStudioEntrypoint = true,
    };
}

void applyRuntimeState(QCoreApplication &app, const RuntimeState &state)
{
    app.setApplicationName(state.applicationName);
    app.setApplicationVersion(state.applicationVersion);
    app.setProperty("starStudioEntrypoint", QVariant::fromValue(state.starStudioEntrypoint));
}

QString cityDatabaseRelativePath()
{
    return QStringLiteral("share/starstudio/citydb.sqlite");
}

QStringList defaultRuntimeDataSearchRoots()
{
    QStringList roots;
    const auto appDir = QCoreApplication::applicationDirPath();
    if (!appDir.isEmpty())
    {
        roots << QDir(appDir).filePath(QStringLiteral(".."));
    }
    roots << QDir::currentPath();
    return roots;
}

RuntimeDataStatus findRuntimeData(const QStringList &searchRoots)
{
    const auto relativePath = cityDatabaseRelativePath();
    for (const auto &root : searchRoots)
    {
        const auto candidate = QDir(root).filePath(relativePath);
        if (QFileInfo::exists(candidate))
        {
            return
            {
                .cityDatabasePath = candidate,
                .cityDatabasePresent = true,
            };
        }
    }

    const auto fallbackRoot = searchRoots.isEmpty() ? QDir::currentPath() : searchRoots.constFirst();
    return
    {
        .cityDatabasePath = QDir(fallbackRoot).filePath(relativePath),
        .cityDatabasePresent = false,
    };
}
}
