/*
    SPDX-FileCopyrightText: 2026 Star Studio contributors

    SPDX-License-Identifier: AGPL-3.0-or-later
*/

#include "shellwindow.h"

#include "runtime.h"
#include "settings.h"
#include "workspace.h"

#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QSizePolicy>
#include <QStyle>
#include <QToolButton>
#include <QVBoxLayout>
#include <QWidget>

namespace StarStudio
{
namespace
{
QLabel *createShellTitleLabel(const QString &title, QWidget *parent)
{
    auto *label = new QLabel(title, parent);
    label->setObjectName(QStringLiteral("starStudioWindowTitleL"));
    label->setAccessibleName(title);
    auto font = label->font();
    font.setBold(true);
    label->setFont(font);
    label->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    return label;
}

QToolButton *createShellActionButton(QWidget *parent, const QString &objectName,
                                     const QString &accessibleName,
                                     QStyle::StandardPixmap icon)
{
    auto *button = new QToolButton(parent);
    button->setObjectName(objectName);
    button->setAccessibleName(accessibleName);
    button->setToolTip(accessibleName);
    button->setIcon(parent->style()->standardIcon(icon));
    button->setAutoRaise(true);
    button->setFixedSize(28, 26);
    return button;
}

QFrame *createShellHeaderBar(QMainWindow *window, const QString &title)
{
    auto *header = new QFrame(window);
    header->setObjectName(QStringLiteral("starStudioWindowHeaderBar"));
    header->setAccessibleName(QStringLiteral("Star Studio window header"));
    header->setFrameShape(QFrame::StyledPanel);
    header->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);

    auto *layout = new QHBoxLayout(header);
    layout->setContentsMargins(10, 4, 8, 4);
    layout->setSpacing(6);
    layout->addWidget(createShellTitleLabel(title, header), 1);

    auto *minimize = createShellActionButton(header, QStringLiteral("starStudioWindowMinimizeB"),
                                            QStringLiteral("Minimize"), QStyle::SP_TitleBarMinButton);
    auto *maximize = createShellActionButton(header, QStringLiteral("starStudioWindowMaximizeB"),
                                            QStringLiteral("Maximize"), QStyle::SP_TitleBarMaxButton);
    auto *close = createShellActionButton(header, QStringLiteral("starStudioWindowCloseB"),
                                         QStringLiteral("Close"), QStyle::SP_TitleBarCloseButton);

    QObject::connect(minimize, &QToolButton::clicked, window, [window]()
    {
        window->showMinimized();
    });
    QObject::connect(maximize, &QToolButton::clicked, window, [window]()
    {
        window->isMaximized() ? window->showNormal() : window->showMaximized();
    });
    QObject::connect(close, &QToolButton::clicked, window, [window]()
    {
        window->close();
    });

    layout->addWidget(minimize);
    layout->addWidget(maximize);
    layout->addWidget(close);
    return header;
}
}

ShellWindow::ShellWindow(QWidget *parent)
    : QMainWindow(parent)
{
    const auto runtime = defaultRuntimeState();
    setObjectName(QStringLiteral("starStudioShell"));
    setWindowTitle(runtime.windowTitle);
    setWindowFlags((windowFlags() | Qt::Window | Qt::WindowTitleHint | Qt::WindowSystemMenuHint |
                    Qt::WindowMinMaxButtonsHint | Qt::WindowCloseButtonHint) & ~Qt::FramelessWindowHint);
    resize(1180, 720);

    const SettingsStore settings;
    auto *root = new QWidget(this);
    root->setObjectName(QStringLiteral("starStudioWindowRoot"));

    auto *layout = new QVBoxLayout(root);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    layout->addWidget(createShellHeaderBar(this, runtime.windowTitle));
    layout->addWidget(createWorkspaceWidget(settings.deviceListPreference()), 1);

    setCentralWidget(root);
}
}
