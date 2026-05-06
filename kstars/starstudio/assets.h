/*
    SPDX-FileCopyrightText: 2026 Star Studio contributors

    SPDX-License-Identifier: AGPL-3.0-or-later
*/

#pragma once

#include "runtime.h"

#include <QString>

namespace StarStudio
{
struct RuntimeAssetPlan
{
    QString statusText;
    QString nextStep;
    bool localAssetsPresent = false;
    bool optionalDownloadAvailable = false;
};

class CatalogRuntimeManager
{
    public:
        RuntimeAssetPlan firstLaunchPlan(const RuntimeDataStatus &status) const;
        bool writeLocalManifest(const QString &path, const RuntimeAssetPlan &plan) const;
};
}
