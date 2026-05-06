/*
    SPDX-FileCopyrightText: 2026 Star Studio contributors

    SPDX-License-Identifier: AGPL-3.0-or-later
*/

#pragma once

#include <QString>
#include <QStringList>

class QCoreApplication;

namespace StarStudio
{
struct RuntimeState
{
    QString applicationName;
    QString applicationVersion;
    QString windowTitle;
    bool starStudioEntrypoint = false;
};

struct RuntimeDataStatus
{
    QString cityDatabasePath;
    bool cityDatabasePresent = false;
};

RuntimeState defaultRuntimeState();
void applyRuntimeState(QCoreApplication &app, const RuntimeState &state);
QString cityDatabaseRelativePath();
QStringList defaultRuntimeDataSearchRoots();
RuntimeDataStatus findRuntimeData(const QStringList &searchRoots);
}
