/*
    SPDX-FileCopyrightText: 2026 Star Studio contributors

    SPDX-License-Identifier: AGPL-3.0-or-later
*/

#include <QApplication>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QMainWindow>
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

QWidget *createCentralWidget()
{
    auto *root = new QWidget;
    auto *rootLayout = new QHBoxLayout(root);
    rootLayout->setContentsMargins(18, 18, 18, 18);
    rootLayout->setSpacing(18);

    auto *workspace = new QFrame;
    workspace->setObjectName(QStringLiteral("starStudioImageWorkspace"));
    workspace->setFrameShape(QFrame::StyledPanel);
    workspace->setMinimumSize(720, 480);

    auto *workspaceLayout = new QVBoxLayout(workspace);
    workspaceLayout->setContentsMargins(18, 18, 18, 18);
    workspaceLayout->setSpacing(12);

    auto *workspaceTitle = new QLabel(QStringLiteral("Image Workspace"));
    workspaceTitle->setObjectName(QStringLiteral("workspaceTitleL"));
    workspaceTitle->setAccessibleName(QStringLiteral("Image Workspace"));
    workspaceTitle->setAccessibleDescription(QStringLiteral("Primary workspace for capture preview and frame inspection."));

    auto *preview = new QLabel(QStringLiteral("No image loaded"));
    preview->setObjectName(QStringLiteral("starStudioImagePreviewPlaceholder"));
    preview->setAlignment(Qt::AlignCenter);
    preview->setMinimumHeight(360);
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

    auto *equipmentLabel = new QLabel(QStringLiteral("Star Studio Equipment"));
    equipmentLabel->setObjectName(QStringLiteral("starStudioEquipmentTitleL"));

    auto *summaryLabel = panelLabel(QStringLiteral("No device list connected"));
    summaryLabel->setObjectName(QStringLiteral("starStudioDeviceSummaryL"));

    auto *connectButton = new QPushButton(QStringLiteral("Connect Devices"));
    connectButton->setObjectName(QStringLiteral("starStudioConnectDevicesB"));

    auto *addButton = new QPushButton(QStringLiteral("Add Devices..."));
    addButton->setObjectName(QStringLiteral("starStudioAddDeviceListB"));

    auto *editButton = new QPushButton(QStringLiteral("Edit List..."));
    editButton->setObjectName(QStringLiteral("starStudioEditDeviceListB"));

    auto *deviceList = new QWidget;
    deviceList->setObjectName(QStringLiteral("starStudioDeviceListW"));
    auto *deviceLayout = new QVBoxLayout(deviceList);
    deviceLayout->setContentsMargins(0, 0, 0, 0);
    deviceLayout->setSpacing(8);
    deviceLayout->addWidget(deviceRow(QStringLiteral("Camera"), QStringLiteral("Not connected")));
    deviceLayout->addWidget(deviceRow(QStringLiteral("Mount"), QStringLiteral("Not connected")));
    deviceLayout->addWidget(deviceRow(QStringLiteral("GPS"), QStringLiteral("Not connected")));

    auto *detailLabel = panelLabel(QStringLiteral("Select or connect a device list to see diagnostics."));
    detailLabel->setObjectName(QStringLiteral("starStudioDeviceDetailL"));

    sessionLayout->addWidget(equipmentLabel);
    sessionLayout->addWidget(summaryLabel);
    sessionLayout->addWidget(connectButton);
    sessionLayout->addWidget(addButton);
    sessionLayout->addWidget(editButton);
    sessionLayout->addWidget(deviceList);
    sessionLayout->addWidget(detailLabel);
    sessionLayout->addStretch(1);

    rootLayout->addWidget(workspace, 1);
    rootLayout->addWidget(sessionPanel);
    return root;
}
}

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QCoreApplication::setApplicationName(QStringLiteral("starstudio"));
    QCoreApplication::setApplicationVersion(QStringLiteral("0.1"));
    app.setProperty("starStudioEntrypoint", true);

    QMainWindow window;
    window.setObjectName(QStringLiteral("starStudioShell"));
    window.setWindowTitle(QStringLiteral("Star Studio"));
    window.resize(1180, 720);
    window.setCentralWidget(createCentralWidget());
    window.show();

    return app.exec();
}
