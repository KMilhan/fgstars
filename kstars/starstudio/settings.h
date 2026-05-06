/*
    SPDX-FileCopyrightText: 2026 Star Studio contributors

    SPDX-License-Identifier: AGPL-3.0-or-later
*/

#pragma once

#include <QString>

namespace StarStudio
{
enum class SettingSource
{
    DriverDefault,
    User
};

struct DeviceListPreference
{
    QString name;
    SettingSource source = SettingSource::DriverDefault;
};

class SettingsStore
{
    public:
        explicit SettingsStore(QString filePath = defaultSettingsPath());

        static QString defaultSettingsPath();

        QString filePath() const;
        DeviceListPreference deviceListPreference() const;
        void setDeviceListName(const QString &name);
        void clearDeviceListName();
        void sync();

    private:
        QString m_filePath;
};

QString settingSourceText(SettingSource source);
QString deviceDiagnosticsText(const DeviceListPreference &preference);
}
