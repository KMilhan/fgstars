/*
    SPDX-FileCopyrightText: 2026 Star Studio contributors

    SPDX-License-Identifier: AGPL-3.0-or-later
*/

#include "workspace.h"

#include "assets.h"
#include "astro.h"
#include "capture.h"
#include "devices.h"
#include "feedback.h"
#include "settings.h"
#include "translation.h"

#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>
#include <QWidget>

namespace
{
QLabel *panelLabel(const QString &text)
{
    auto *label = new QLabel(text);
    label->setWordWrap(true);
    return label;
}

QFrame *deviceRow(const QString &name, const QString &state)
{
    auto *row = new QFrame;
    row->setObjectName(QStringLiteral("starStudioDeviceRow"));
    row->setFrameShape(QFrame::StyledPanel);

    auto *layout = new QHBoxLayout(row);
    layout->setContentsMargins(12, 8, 12, 8);
    layout->setSpacing(12);

    auto *nameLabel = new QLabel(name);
    nameLabel->setObjectName(QStringLiteral("starStudioDeviceNameL"));

    auto *stateLabel = new QLabel(state);
    stateLabel->setObjectName(QStringLiteral("starStudioDeviceStateL"));
    stateLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);

    layout->addWidget(nameLabel, 1);
    layout->addWidget(stateLabel);
    return row;
}
}

namespace StarStudio
{
QWidget *createWorkspaceWidget(const DeviceListPreference &devicePreference)
{
    auto *root = new QWidget;
    auto *rootLayout = new QHBoxLayout(root);
    rootLayout->setContentsMargins(18, 18, 18, 18);
    rootLayout->setSpacing(18);

    const auto captureState = defaultCaptureWorkspaceState();

    auto *workspace = new QFrame;
    workspace->setObjectName(QStringLiteral("starStudioImageWorkspace"));
    workspace->setFrameShape(QFrame::StyledPanel);
    workspace->setMinimumSize(captureState.minimumWidth, 480);

    auto *workspaceLayout = new QVBoxLayout(workspace);
    workspaceLayout->setContentsMargins(18, 18, 18, 18);
    workspaceLayout->setSpacing(12);

    auto *workspaceTitle = new QLabel(captureState.title);
    workspaceTitle->setObjectName(QStringLiteral("workspaceTitleL"));
    workspaceTitle->setAccessibleName(captureState.title);
    workspaceTitle->setAccessibleDescription(captureState.accessibleDescription);

    auto *preview = new QLabel(captureState.placeholderText);
    preview->setObjectName(QStringLiteral("starStudioImagePreviewPlaceholder"));
    preview->setAlignment(Qt::AlignCenter);
    preview->setMinimumHeight(captureState.previewMinimumHeight);
    preview->setFrameShape(QFrame::StyledPanel);

    workspaceLayout->addWidget(workspaceTitle);
    workspaceLayout->addWidget(preview, 1);

    auto *sessionPanel = new QFrame;
    sessionPanel->setObjectName(QStringLiteral("starStudioSessionPanel"));
    sessionPanel->setFrameShape(QFrame::StyledPanel);
    sessionPanel->setMinimumWidth(320);
    sessionPanel->setMaximumWidth(420);

    auto *sessionLayout = new QVBoxLayout(sessionPanel);
    sessionLayout->setContentsMargins(14, 14, 14, 14);
    sessionLayout->setSpacing(10);

    auto *equipmentLabel = new QLabel(StarStudio::userText("Star Studio Equipment"));
    equipmentLabel->setObjectName(QStringLiteral("starStudioEquipmentTitleL"));

    auto *summaryLabel = panelLabel(StarStudio::userText("No device list connected"));
    summaryLabel->setObjectName(QStringLiteral("starStudioDeviceSummaryL"));

    auto *connectButton = new QPushButton(StarStudio::userText("Connect Devices"));
    connectButton->setObjectName(QStringLiteral("starStudioConnectDevicesB"));

    auto *addButton = new QPushButton(StarStudio::userText("Add Devices..."));
    addButton->setObjectName(QStringLiteral("starStudioAddDeviceListB"));

    auto *editButton = new QPushButton(StarStudio::userText("Edit List..."));
    editButton->setObjectName(QStringLiteral("starStudioEditDeviceListB"));

    auto *deviceListWidget = new QWidget;
    deviceListWidget->setObjectName(QStringLiteral("starStudioDeviceListW"));
    auto *deviceLayout = new QVBoxLayout(deviceListWidget);
    deviceLayout->setContentsMargins(0, 0, 0, 0);
    deviceLayout->setSpacing(8);
    for (const auto &device : defaultDeviceStatuses())
    {
        deviceLayout->addWidget(deviceRow(device.displayName, device.stateText));
    }

    auto *detailLabel = panelLabel(deviceDiagnosticsText(devicePreference));
    detailLabel->setObjectName(QStringLiteral("starStudioDeviceDetailL"));

    auto *siteLabel = panelLabel(siteStatusText(defaultSiteStatus()));
    siteLabel->setObjectName(QStringLiteral("starStudioSiteStatusL"));

    auto *feedbackLabel = panelLabel(inlineFeedbackText(deviceConnectionMessage(
                                         StarStudio::userText("Camera"),
                                         StarStudio::userText("not connected yet"))));
    feedbackLabel->setObjectName(QStringLiteral("starStudioInlineFeedbackL"));

    const CatalogRuntimeManager assets;
    auto *assetLabel = panelLabel(assets.firstLaunchPlan(findRuntimeData(defaultRuntimeDataSearchRoots())).statusText);
    assetLabel->setObjectName(QStringLiteral("starStudioAssetStatusL"));

    sessionLayout->addWidget(equipmentLabel);
    sessionLayout->addWidget(summaryLabel);
    sessionLayout->addWidget(connectButton);
    sessionLayout->addWidget(addButton);
    sessionLayout->addWidget(editButton);
    sessionLayout->addWidget(deviceListWidget);
    sessionLayout->addWidget(detailLabel);
    sessionLayout->addWidget(siteLabel);
    sessionLayout->addWidget(feedbackLabel);
    sessionLayout->addWidget(assetLabel);
    sessionLayout->addStretch(1);

    rootLayout->addWidget(workspace, 1);
    rootLayout->addWidget(sessionPanel);
    return root;
}
}
