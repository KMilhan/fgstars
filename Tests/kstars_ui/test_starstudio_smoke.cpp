/*
    Star Studio smoke tests

    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "test_starstudio_smoke.h"

#if defined(HAVE_INDI)

#include "kstars.h"
#include "kstars_ui_tests.h"
#include "auxiliary/kspaths.h"
#include "ekos/manager.h"

#include <QApplication>
#include <QDir>
#include <QFileInfo>
#include <QLabel>
#include <QStandardPaths>

TestStarStudioSmoke::TestStarStudioSmoke(QObject *parent) : QObject(parent)
{
}

void TestStarStudioSmoke::testStartsAsStarStudioShell()
{
    QCOMPARE(QCoreApplication::applicationName(), QStringLiteral("starstudio"));
    QVERIFY(QApplication::instance()->property("starStudioEntrypoint").toBool());

    const QString appLocalCityDb = QDir(KSPaths::writableLocation(QStandardPaths::AppLocalDataLocation))
                                   .filePath(QStringLiteral("citydb.sqlite"));
    QVERIFY(!QFileInfo::exists(appLocalCityDb));
    const QString bundledCityDb = KSPaths::locate(QStandardPaths::AppLocalDataLocation, QStringLiteral("citydb.sqlite"));
    QVERIFY2(!bundledCityDb.isEmpty(), "Star Studio must start with the bundled KStars city database.");
    QVERIFY2(bundledCityDb.contains(QStringLiteral("/kstars/")), qPrintable(bundledCityDb));

    KStars * const planetarium = KStars::Instance();
    QVERIFY(planetarium != nullptr);

    Ekos::Manager * const manager = Ekos::Manager::Instance();
    QVERIFY(manager != nullptr);
    QTRY_VERIFY_WITH_TIMEOUT(manager->isVisible(), 30000);
    QCOMPARE(manager->windowTitle(), QStringLiteral("Star Studio"));
    QVERIFY2(!planetarium->isVisible(), "The Star Map must stay behind the Star Studio shell on startup.");

    auto * const workspaceTitle = manager->findChild<QLabel *>(QStringLiteral("workspaceTitleL"));
    QVERIFY(workspaceTitle != nullptr);
    QCOMPARE(workspaceTitle->text(), QStringLiteral("Image Workspace"));
    QVERIFY(manager->findChild<QWidget *>(QStringLiteral("starStudioSessionPanel")) != nullptr);
    QVERIFY(manager->findChild<QWidget *>(QStringLiteral("starStudioDeviceListW")) != nullptr);
}

QTEST_STARSTUDIO_MAIN(TestStarStudioSmoke)

#endif // HAVE_INDI
