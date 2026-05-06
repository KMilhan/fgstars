/*
    SPDX-FileCopyrightText: 2026 Star Studio contributors

    SPDX-License-Identifier: AGPL-3.0-or-later
*/

#include "settings.h"

#include "translation.h"

#include <QDir>
#include <QSettings>
#include <QStandardPaths>

#include <utility>

namespace
{
constexpr auto deviceListNameKey = "devices/listName";

QSettings settingsForPath(const QString &filePath)
{
    return QSettings(filePath, QSettings::IniFormat);
}
}

namespace StarStudio
{
SettingsStore::SettingsStore(QString filePath)
    : m_filePath(std::move(filePath))
{
}

QString SettingsStore::defaultSettingsPath()
{
    auto configRoot = QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation);
    if (configRoot.isEmpty())
    {
        configRoot = QDir::homePath() + QStringLiteral("/.config/starstudio");
    }

    return QDir(configRoot).filePath(QStringLiteral("settings.ini"));
}

QString SettingsStore::filePath() const
{
    return m_filePath;
}

DeviceListPreference SettingsStore::deviceListPreference() const
{
    auto settings = settingsForPath(m_filePath);
    const auto value = settings.value(QString::fromLatin1(deviceListNameKey));
    if (value.isValid() && !value.toString().trimmed().isEmpty())
    {
        return
        {
            .name = value.toString().trimmed(),
            .source = SettingSource::User,
        };
    }

    return
    {
        .name = userText("Starter device list"),
        .source = SettingSource::DriverDefault,
    };
}

void SettingsStore::setDeviceListName(const QString &name)
{
    auto settings = settingsForPath(m_filePath);
    settings.setValue(QString::fromLatin1(deviceListNameKey), name.trimmed());
    settings.sync();
}

void SettingsStore::clearDeviceListName()
{
    auto settings = settingsForPath(m_filePath);
    settings.remove(QString::fromLatin1(deviceListNameKey));
    settings.sync();
}

void SettingsStore::sync()
{
    auto settings = settingsForPath(m_filePath);
    settings.sync();
}

QString settingSourceText(SettingSource source)
{
    switch (source)
    {
        case SettingSource::DriverDefault:
            return userText("driver default");
        case SettingSource::User:
            return userText("changed from driver default");
    }

    return userText("driver default");
}

QString deviceDiagnosticsText(const DeviceListPreference &preference)
{
    return userText("Device list: %1 (%2)").arg(preference.name, settingSourceText(preference.source));
}
}
