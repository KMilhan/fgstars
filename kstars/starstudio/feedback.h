/*
    SPDX-FileCopyrightText: 2026 Star Studio contributors

    SPDX-License-Identifier: AGPL-3.0-or-later
*/

#pragma once

#include "runtime.h"

#include <QString>

class QMessageBox;
class QWidget;

namespace StarStudio
{
struct FeedbackMessage
{
    QString title;
    QString body;
    QString nextStep;
};

FeedbackMessage missingRuntimeDataMessage(const RuntimeDataStatus &status);
FeedbackMessage deviceConnectionMessage(const QString &deviceName, const QString &reason);
QString inlineFeedbackText(const FeedbackMessage &message);
QMessageBox *createFeedbackDialog(QWidget *parent, const FeedbackMessage &message);
}
