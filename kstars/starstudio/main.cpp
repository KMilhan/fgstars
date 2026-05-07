/*
    SPDX-FileCopyrightText: 2026 Star Studio contributors

    SPDX-License-Identifier: AGPL-3.0-or-later
*/

#include "runtime.h"
#include "shellwindow.h"
#include "style.h"

#include <QApplication>

int main(int argc, char *argv[])
{
    StarStudio::configureNativeIntegration();

    QApplication app(argc, argv);
    StarStudio::applyApplicationStyle(app);
    StarStudio::applyRuntimeState(app, StarStudio::defaultRuntimeState());

    StarStudio::ShellWindow window;
    window.show();

    return app.exec();
}
