/*
    SPDX-FileCopyrightText: 2026 Star Studio contributors

    SPDX-License-Identifier: AGPL-3.0-or-later
*/

#include "astro.h"

#include "translation.h"

namespace StarStudio
{
SiteStatus defaultSiteStatus()
{
    return
    {
        .source = SiteSource::UserSetting,
        .summary = userText("Site location needs a saved user setting."),
    };
}

QString siteSourceText(SiteSource source)
{
    switch (source)
    {
        case SiteSource::LiveLocation:
            return userText("Live location");
        case SiteSource::UserSetting:
            return userText("User setting");
    }

    return userText("User setting");
}

QString siteStatusText(const SiteStatus &status)
{
    return userText("Site: %1 (%2)").arg(status.summary, siteSourceText(status.source));
}
}
