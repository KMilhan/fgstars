/*
    SPDX-FileCopyrightText: 2026 Star Studio contributors

    SPDX-License-Identifier: AGPL-3.0-or-later
*/

#pragma once

#include <QString>

namespace StarStudio
{
enum class SiteSource
{
    LiveLocation,
    UserSetting
};

struct SiteStatus
{
    SiteSource source = SiteSource::UserSetting;
    QString summary;
};

SiteStatus defaultSiteStatus();
QString siteSourceText(SiteSource source);
QString siteStatusText(const SiteStatus &status);
}
