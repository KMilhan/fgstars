/*
    SPDX-FileCopyrightText: 2026 Star Studio contributors

    SPDX-License-Identifier: AGPL-3.0-or-later
*/

#include "translation.h"

#include <QCoreApplication>

namespace StarStudio
{
QString userText(const char *sourceText)
{
    return QCoreApplication::translate("StarStudio", sourceText);
}
}
