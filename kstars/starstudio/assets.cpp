/*
    SPDX-FileCopyrightText: 2026 Star Studio contributors

    SPDX-License-Identifier: AGPL-3.0-or-later
*/

#include "assets.h"

#include "translation.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>

namespace StarStudio
{
RuntimeAssetPlan CatalogRuntimeManager::firstLaunchPlan(const RuntimeDataStatus &status) const
{
    if (status.cityDatabasePresent)
    {
        return
        {
            .statusText = userText("Bundled Star Studio assets are ready."),
            .nextStep = userText("Continue to device connection."),
            .localAssetsPresent = true,
            .optionalDownloadAvailable = false,
        };
    }

    return
    {
        .statusText = userText("Bundled Star Studio assets are missing."),
        .nextStep = userText("Use the local bundle repair command before adding optional catalogs."),
        .localAssetsPresent = false,
        .optionalDownloadAvailable = false,
    };
}

bool CatalogRuntimeManager::writeLocalManifest(const QString &path, const RuntimeAssetPlan &plan) const
{
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text))
    {
        return false;
    }

    QJsonObject manifest;
    manifest.insert(QStringLiteral("localAssetsPresent"), plan.localAssetsPresent);
    manifest.insert(QStringLiteral("optionalDownloadAvailable"), plan.optionalDownloadAvailable);
    manifest.insert(QStringLiteral("statusText"), plan.statusText);
    manifest.insert(QStringLiteral("nextStep"), plan.nextStep);

    if (file.write(QJsonDocument(manifest).toJson(QJsonDocument::Indented)) == -1)
    {
        return false;
    }

    return file.commit();
}

}
