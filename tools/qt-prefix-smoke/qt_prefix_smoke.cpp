#include "starstudio/runtime.h"
#include "starstudio/shellwindow.h"

#include <QApplication>

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    StarStudio::applyRuntimeState(app, StarStudio::defaultRuntimeState());

    StarStudio::ShellWindow window;
    if (app.applicationName() != QStringLiteral("starstudio"))
        return 1;
    if (window.objectName() != QStringLiteral("starStudioShell"))
        return 2;

    return 0;
}
