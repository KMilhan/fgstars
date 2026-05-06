/*
    SPDX-FileCopyrightText: 2026 Star Studio contributors

    SPDX-License-Identifier: AGPL-3.0-or-later
*/

#include "feedback.h"

#include "translation.h"

#include <QMessageBox>

namespace StarStudio
{
FeedbackMessage missingRuntimeDataMessage(const RuntimeDataStatus &status)
{
    return
    {
        .title = userText("Star Studio assets are missing"),
        .body = userText("The local runtime data could not be found at %1.").arg(status.cityDatabasePath),
        .nextStep = userText("Rebuild or reinstall the Star Studio bundle, then start the app again."),
    };
}

FeedbackMessage deviceConnectionMessage(const QString &deviceName, const QString &reason)
{
    return
    {
        .title = userText("Device connection needs attention"),
        .body = userText("%1 could not connect: %2").arg(deviceName, reason),
        .nextStep = userText("Check the cable, power, and saved device list before trying again."),
    };
}

QString inlineFeedbackText(const FeedbackMessage &message)
{
    return userText("%1\n%2\nNext step: %3").arg(message.title, message.body, message.nextStep);
}

QMessageBox *createFeedbackDialog(QWidget *parent, const FeedbackMessage &message)
{
    auto *dialog = new QMessageBox(parent);
    dialog->setObjectName(QStringLiteral("starStudioFeedbackDialog"));
    dialog->setIcon(QMessageBox::Warning);
    dialog->setWindowTitle(message.title);
    dialog->setText(message.body);
    dialog->setInformativeText(userText("Next step: %1").arg(message.nextStep));
    dialog->setStandardButtons(QMessageBox::Ok);
    return dialog;
}
}
