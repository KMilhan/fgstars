/*
    SPDX-FileCopyrightText: 2026 Star Studio contributors

    SPDX-License-Identifier: AGPL-3.0-or-later
*/

#include "starstudio/feedback.h"
#include "starstudio/assets.h"
#include "starstudio/astro.h"
#include "starstudio/capture.h"
#include "starstudio/devices.h"
#include "starstudio/runtime.h"
#include "starstudio/settings.h"
#include "starstudio/shellwindow.h"
#include "starstudio/style.h"
#include "starstudio/translation.h"

#include <QApplication>
#include <QByteArray>
#include <QDir>
#include <QFile>
#include <QFrame>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QScrollArea>
#include <QTemporaryDir>
#include <QToolButton>
#include <QVBoxLayout>
#include <QtTest/QtTest>

#include <memory>

class TestStarStudioProduct : public QObject
{
        Q_OBJECT

    private slots:
        void appliesRuntimeIdentity();
        void keepsVisibleTextOnQtTranslationBoundary();
        void settingsPersistAcrossTwoLaunches();
        void feedbackUsesStarStudioLanguage();
        void usesNativeGnomeIntegration();
        void catalogRuntimeManagerKeepsDownloadsOutOfFirstLaunch();
        void coreModelsStayStarStudioOwned();
        void resolvesRuntimeDataInsideProductBoundary();
        void exposesImageWorkspaceFirst();
        void primaryActionsUpdateShellState();
        void exposesDeviceConnectionSurface();
        void capturesProductShell();
};

void TestStarStudioProduct::appliesRuntimeIdentity()
{
    auto *app = QCoreApplication::instance();
    QVERIFY(app != nullptr);

    StarStudio::applyRuntimeState(*app, StarStudio::defaultRuntimeState());

    QCOMPARE(app->applicationName(), QStringLiteral("starstudio"));
    QCOMPARE(app->applicationVersion(), QStringLiteral("0.1"));
    QCOMPARE(app->property("starStudioEntrypoint").toBool(), true);
}

void TestStarStudioProduct::keepsVisibleTextOnQtTranslationBoundary()
{
    QCOMPARE(StarStudio::userText("Image Workspace"), QStringLiteral("Image Workspace"));
    QCOMPARE(StarStudio::userText("Connect Devices"), QStringLiteral("Connect Devices"));
}

void TestStarStudioProduct::settingsPersistAcrossTwoLaunches()
{
    QTemporaryDir configRoot;
    QVERIFY(configRoot.isValid());

    const auto settingsPath = QDir(configRoot.path()).filePath(QStringLiteral("settings.ini"));
    const auto customName = QStringLiteral("Backyard refractor");

    StarStudio::SettingsStore firstLaunch(settingsPath);
    auto defaultPreference = firstLaunch.deviceListPreference();
    QCOMPARE(defaultPreference.name, QStringLiteral("Starter device list"));
    QCOMPARE(defaultPreference.source, StarStudio::SettingSource::DriverDefault);
    QVERIFY(StarStudio::deviceDiagnosticsText(defaultPreference).contains(QStringLiteral("driver default")));

    firstLaunch.setDeviceListName(customName);

    StarStudio::SettingsStore secondLaunch(settingsPath);
    const auto restoredPreference = secondLaunch.deviceListPreference();
    QCOMPARE(restoredPreference.name, customName);
    QCOMPARE(restoredPreference.source, StarStudio::SettingSource::User);
    QVERIFY(StarStudio::deviceDiagnosticsText(restoredPreference).contains(QStringLiteral("changed from driver default")));
}

void TestStarStudioProduct::feedbackUsesStarStudioLanguage()
{
    const StarStudio::RuntimeDataStatus missingData =
    {
        .cityDatabasePath = QStringLiteral("/tmp/missing/share/kstars/citydb.sqlite"),
        .cityDatabasePresent = false,
    };
    const auto dataMessage = StarStudio::missingRuntimeDataMessage(missingData);
    QVERIFY(dataMessage.title.contains(QStringLiteral("Star Studio")));
    QVERIFY(dataMessage.nextStep.contains(QStringLiteral("bundle")));
    QVERIFY(!dataMessage.body.contains(QStringLiteral("KStars setup")));

    const auto deviceMessage = StarStudio::deviceConnectionMessage(
                                   QStringLiteral("Camera"),
                                   QStringLiteral("driver did not answer"));
    QVERIFY(deviceMessage.title.contains(QStringLiteral("Device connection")));
    QVERIFY(deviceMessage.nextStep.contains(QStringLiteral("saved device list")));
    QVERIFY(!StarStudio::inlineFeedbackText(deviceMessage).contains(QStringLiteral("KNotification")));

    auto *dialog = StarStudio::createFeedbackDialog(nullptr, deviceMessage);
    std::unique_ptr<QMessageBox> dialogGuard(dialog);
    QCOMPARE(dialog->objectName(), QStringLiteral("starStudioFeedbackDialog"));
    QVERIFY(dialog->informativeText().contains(QStringLiteral("Next step")));
}

void TestStarStudioProduct::usesNativeGnomeIntegration()
{
    auto *app = qobject_cast<QApplication *>(QCoreApplication::instance());
    QVERIFY(app != nullptr);

    StarStudio::applyApplicationStyle(*app);

    QCOMPARE(qgetenv("QT_QPA_PLATFORMTHEME"), QByteArray("xdgdesktopportal"));
    QCOMPARE(qgetenv("QT_WAYLAND_DECORATION"), QByteArray("adwaita"));
    QCOMPARE(app->property("starStudioNativeIntegration").toBool(), true);
    QVERIFY(app->styleSheet().isEmpty());
}

void TestStarStudioProduct::catalogRuntimeManagerKeepsDownloadsOutOfFirstLaunch()
{
    QTemporaryDir bundleRoot;
    QVERIFY(bundleRoot.isValid());

    StarStudio::CatalogRuntimeManager manager;
    const StarStudio::RuntimeDataStatus missingData =
    {
        .cityDatabasePath = QDir(bundleRoot.path()).filePath(StarStudio::cityDatabaseRelativePath()),
        .cityDatabasePresent = false,
    };

    const auto firstLaunchPlan = manager.firstLaunchPlan(missingData);
    QVERIFY(!firstLaunchPlan.localAssetsPresent);
    QVERIFY(!firstLaunchPlan.optionalDownloadAvailable);
    QVERIFY(!firstLaunchPlan.statusText.contains(QStringLiteral("KNewStuff")));
    QVERIFY(!firstLaunchPlan.nextStep.contains(QStringLiteral("setup wizard")));

    const auto manifestPath = QDir(bundleRoot.path()).filePath(QStringLiteral("asset-status.json"));
    QVERIFY(manager.writeLocalManifest(manifestPath, firstLaunchPlan));
    QFile manifest(manifestPath);
    QVERIFY(manifest.open(QIODevice::ReadOnly | QIODevice::Text));
    const auto manifestDocument = QJsonDocument::fromJson(manifest.readAll());
    QVERIFY(manifestDocument.isObject());
    QCOMPARE(manifestDocument.object().value(QStringLiteral("optionalDownloadAvailable")).toBool(), false);
}

void TestStarStudioProduct::coreModelsStayStarStudioOwned()
{
    const auto captureState = StarStudio::defaultCaptureWorkspaceState();
    QCOMPARE(captureState.title, QStringLiteral("Image Workspace"));
    QCOMPARE(captureState.placeholderText, QStringLiteral("No image loaded"));
    QVERIFY(captureState.minimumWidth >= 720);

    const auto devices = StarStudio::defaultDeviceStatuses();
    QCOMPARE(devices.size(), 3);
    QCOMPARE(devices.first().displayName, QStringLiteral("Camera"));
    QVERIFY(devices.last().stateText.contains(QStringLiteral("User setting")));

    const auto site = StarStudio::defaultSiteStatus();
    QCOMPARE(site.source, StarStudio::SiteSource::UserSetting);
    QVERIFY(StarStudio::siteStatusText(site).contains(QStringLiteral("Site:")));
}

void TestStarStudioProduct::resolvesRuntimeDataInsideProductBoundary()
{
    QTemporaryDir bundleRoot;
    QVERIFY(bundleRoot.isValid());

    auto bundleDir = QDir(bundleRoot.path());
    QVERIFY(bundleDir.mkpath(QFileInfo(StarStudio::cityDatabaseRelativePath()).path()));

    QFile citydb(bundleDir.filePath(StarStudio::cityDatabaseRelativePath()));
    QVERIFY(citydb.open(QIODevice::WriteOnly));
    citydb.close();

    const auto status = StarStudio::findRuntimeData({bundleRoot.path()});
    QVERIFY(status.cityDatabasePresent);
    QCOMPARE(status.cityDatabasePath, citydb.fileName());
}

void TestStarStudioProduct::exposesImageWorkspaceFirst()
{
    StarStudio::ShellWindow window;

    QCOMPARE(window.objectName(), QStringLiteral("starStudioShell"));
    QCOMPARE(window.windowTitle(), QStringLiteral("Star Studio"));

    QVERIFY(window.findChild<QFrame *>(QStringLiteral("starStudioWindowHeaderBar")) == nullptr);
    QVERIFY(window.findChild<QToolButton *>(QStringLiteral("starStudioWindowCloseB")) == nullptr);

    auto *workspace = window.findChild<QFrame *>(QStringLiteral("starStudioImageWorkspace"));
    QVERIFY(workspace != nullptr);
    QVERIFY(workspace->minimumWidth() >= 720);

    auto *title = window.findChild<QLabel *>(QStringLiteral("workspaceTitleL"));
    QVERIFY(title != nullptr);
    QCOMPARE(title->text(), QStringLiteral("Image Workspace"));
    QCOMPARE(title->accessibleName(), QStringLiteral("Image Workspace"));

    auto *preview = window.findChild<QLabel *>(QStringLiteral("starStudioImagePreviewPlaceholder"));
    QVERIFY(preview != nullptr);
    QCOMPARE(preview->text(), QStringLiteral("No image loaded"));
}

void TestStarStudioProduct::primaryActionsUpdateShellState()
{
    StarStudio::ShellWindow window;

    auto *findTarget = window.findChild<QPushButton *>(QStringLiteral("globalSearchB"));
    auto *goToTarget = window.findChild<QPushButton *>(QStringLiteral("goToTargetB"));
    auto *centerTarget = window.findChild<QPushButton *>(QStringLiteral("centerSelectedTargetB"));
    auto *planTarget = window.findChild<QPushButton *>(QStringLiteral("addTargetPlanB"));
    auto *capturePreview = window.findChild<QPushButton *>(QStringLiteral("starStudioCapturePreviewB"));
    auto *startSequence = window.findChild<QPushButton *>(QStringLiteral("starStudioStartSequenceB"));
    auto *starMap = window.findChild<QPushButton *>(QStringLiteral("openSkyMapB"));
    auto *advanced = window.findChild<QPushButton *>(QStringLiteral("advancedEkosB"));
    auto *connectDevices = window.findChild<QPushButton *>(QStringLiteral("starStudioConnectDevicesB"));
    auto *addDevices = window.findChild<QPushButton *>(QStringLiteral("starStudioAddDeviceListB"));
    auto *editDevices = window.findChild<QPushButton *>(QStringLiteral("starStudioEditDeviceListB"));
    auto *details = window.findChild<QPushButton *>(QStringLiteral("starStudioOpenINDIPanelB"));

    QVERIFY(findTarget != nullptr);
    QVERIFY(goToTarget != nullptr);
    QVERIFY(centerTarget != nullptr);
    QVERIFY(planTarget != nullptr);
    QVERIFY(capturePreview != nullptr);
    QVERIFY(startSequence != nullptr);
    QVERIFY(starMap != nullptr);
    QVERIFY(advanced != nullptr);
    QVERIFY(connectDevices != nullptr);
    QVERIFY(addDevices != nullptr);
    QVERIFY(editDevices != nullptr);
    QVERIFY(details != nullptr);

    auto *preview = window.findChild<QLabel *>(QStringLiteral("starStudioImagePreviewPlaceholder"));
    auto *targetStatus = window.findChild<QLabel *>(QStringLiteral("starStudioTargetStatusL"));
    auto *centerStatus = window.findChild<QLabel *>(QStringLiteral("starStudioCenterStatusL"));
    auto *connectionState = window.findChild<QLabel *>(QStringLiteral("starStudioConnectionStateL"));
    auto *feedback = window.findChild<QLabel *>(QStringLiteral("starStudioInlineFeedbackL"));
    auto *workflow = window.findChild<QLabel *>(QStringLiteral("starStudioWorkflowL"));
    auto *simulatorControls = window.findChild<QWidget *>(QStringLiteral("essentialSimulatorControlsW"));
    auto *deviceDetails = window.findChild<QScrollArea *>(QStringLiteral("starStudioDeviceDetailsSA"));
    auto *simulatorPanel = window.findChild<QFrame *>(QStringLiteral("essentialSimulatorPanel"));
    auto *sessionPanel = window.findChild<QFrame *>(QStringLiteral("starStudioSessionPanel"));
    auto *rightLayoutWidget = window.findChild<QWidget *>(QStringLiteral("rightLayoutWidget"));

    QVERIFY(preview != nullptr);
    QVERIFY(targetStatus != nullptr);
    QVERIFY(centerStatus != nullptr);
    QVERIFY(connectionState != nullptr);
    QVERIFY(feedback != nullptr);
    QVERIFY(workflow != nullptr);
    QVERIFY(simulatorControls != nullptr);
    QVERIFY(deviceDetails != nullptr);
    QVERIFY(simulatorPanel != nullptr);
    QVERIFY(sessionPanel != nullptr);
    QVERIFY(rightLayoutWidget != nullptr);

    auto *rightLayout = qobject_cast<QVBoxLayout *>(rightLayoutWidget->layout());
    QVERIFY(rightLayout != nullptr);
    QVERIFY(rightLayout->indexOf(simulatorPanel) < rightLayout->indexOf(sessionPanel));

    QVERIFY(!goToTarget->isEnabled());
    QVERIFY(!centerTarget->isEnabled());
    QVERIFY(!planTarget->isEnabled());
    QVERIFY(!capturePreview->isEnabled());
    QVERIFY(!startSequence->isEnabled());

    findTarget->click();
    QVERIFY(targetStatus->text().contains(QStringLiteral("M42 Orion Nebula")));
    QVERIFY(goToTarget->isEnabled());
    QVERIFY(centerTarget->isEnabled());
    QVERIFY(planTarget->isEnabled());
    QVERIFY(capturePreview->isEnabled());
    QVERIFY(startSequence->isEnabled());

    connectDevices->click();
    QVERIFY(connectionState->text().contains(QStringLiteral("connected")));
    QVERIFY(feedback->text().contains(QStringLiteral("simulators are ready")));

    goToTarget->click();
    QVERIFY(centerStatus->text().contains(QStringLiteral("going to")));

    centerTarget->click();
    QVERIFY(preview->text().contains(QStringLiteral("centered")));

    planTarget->click();
    QVERIFY(workflow->text().contains(QStringLiteral("Plan ready")));

    capturePreview->click();
    QVERIFY(preview->text().contains(QStringLiteral("Preview frame captured")));

    startSequence->click();
    QVERIFY(preview->text().contains(QStringLiteral("Sequence running")));

    starMap->click();
    QVERIFY(feedback->text().contains(QStringLiteral("image workspace stays primary")));

    addDevices->click();
    QVERIFY(details->isChecked());
    QVERIFY(!deviceDetails->isHidden());

    editDevices->click();
    QVERIFY(feedback->text().contains(QStringLiteral("ready to edit")));

    advanced->click();
    QVERIFY(advanced->isChecked());
    QVERIFY(!simulatorControls->isHidden());
    QVERIFY(details->isChecked());
}

void TestStarStudioProduct::exposesDeviceConnectionSurface()
{
    StarStudio::ShellWindow window;

    auto *connect = window.findChild<QPushButton *>(QStringLiteral("starStudioConnectDevicesB"));
    QVERIFY(connect != nullptr);
    QCOMPARE(connect->text(), QStringLiteral("Connect Devices"));

    auto *add = window.findChild<QPushButton *>(QStringLiteral("starStudioAddDeviceListB"));
    QVERIFY(add != nullptr);
    QCOMPARE(add->text(), QStringLiteral("Add Devices..."));

    auto *detail = window.findChild<QLabel *>(QStringLiteral("starStudioDeviceDetailL"));
    QVERIFY(detail != nullptr);
    QVERIFY(detail->text().contains(QStringLiteral("driver default")));

    auto *site = window.findChild<QLabel *>(QStringLiteral("starStudioSiteStatusL"));
    QVERIFY(site != nullptr);
    QVERIFY(site->text().contains(QStringLiteral("User setting")));

    auto *feedback = window.findChild<QLabel *>(QStringLiteral("starStudioInlineFeedbackL"));
    QVERIFY(feedback != nullptr);
    QVERIFY(feedback->text().contains(QStringLiteral("Next step")));

    auto *assets = window.findChild<QLabel *>(QStringLiteral("starStudioAssetStatusL"));
    QVERIFY(assets != nullptr);
    QVERIFY(!assets->text().contains(QStringLiteral("KNewStuff")));

    const auto labels = window.findChildren<QLabel *>();
    QStringList visibleText;
    visibleText.reserve(labels.size());
    for (const auto *label : labels)
    {
        visibleText << label->text();
    }

    const auto joined = visibleText.join(QLatin1Char('\n'));
    QVERIFY(!joined.contains(QStringLiteral("KStars")));
    QVERIFY(!joined.contains(QStringLiteral("Ekos")));
    QVERIFY(!joined.contains(QStringLiteral("INDI")));
}

void TestStarStudioProduct::capturesProductShell()
{
    StarStudio::ShellWindow window;
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));

    const auto artifactDir = QStringLiteral("Tests/starstudio/.artifacts/starstudio-product");
    QVERIFY(QDir().mkpath(artifactDir));

    const auto screenshotPath = artifactDir + QStringLiteral("/starstudio-product-shell.png");
    const auto pixmap = window.grab();
    QVERIFY(!pixmap.isNull());
    QVERIFY(pixmap.save(screenshotPath));
}

int main(int argc, char *argv[])
{
    const auto originalPlatformTheme = qgetenv("QT_QPA_PLATFORMTHEME");
    const auto originalWaylandDecoration = qgetenv("QT_WAYLAND_DECORATION");
    const auto hadPlatformTheme = qEnvironmentVariableIsSet("QT_QPA_PLATFORMTHEME");
    const auto hadWaylandDecoration = qEnvironmentVariableIsSet("QT_WAYLAND_DECORATION");

    qunsetenv("QT_QPA_PLATFORMTHEME");
    qunsetenv("QT_WAYLAND_DECORATION");
    StarStudio::configureNativeIntegration();

    QApplication app(argc, argv);
    TestStarStudioProduct test;
    const auto result = QTest::qExec(&test, argc, argv);

    if (hadPlatformTheme)
    {
        qputenv("QT_QPA_PLATFORMTHEME", originalPlatformTheme);
    }
    else
    {
        qunsetenv("QT_QPA_PLATFORMTHEME");
    }

    if (hadWaylandDecoration)
    {
        qputenv("QT_WAYLAND_DECORATION", originalWaylandDecoration);
    }
    else
    {
        qunsetenv("QT_WAYLAND_DECORATION");
    }

    return result;
}

#include "test_starstudio_product.moc"
