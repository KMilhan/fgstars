/*
    SPDX-FileCopyrightText: 2012 Jasem Mutlaq <mutlaqja@ikartech.com>

    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "manager.h"

#include "analyze/analyze.h"
#include "capture/capture.h"
#include "scheduler/scheduler.h"
#include "scheduler/schedulerprocess.h"
#include "scheduler/schedulermodulestate.h"
#include "focus/focus.h"
#include "focus/focusmodule.h"
#include "align/align.h"
#include "guide/guide.h"
#include "mount/mount.h"
#include "observatory/observatory.h"

#include "opsekos.h"
#include "ekosadaptor.h"
#include "kstars.h"
#include "kstarsdata.h"
#include "Options.h"
#include "dialogs/finddialog.h"
#include "ekos/capture/rotatorsettings.h"
#include <memory>
#include "profileeditor.h"
#include "profilewizard.h"
#include "auxiliary/darklibrary.h"
#include "auxiliary/ksmessagebox.h"
#include "auxiliary/profilesettings.h"
#include "capture/sequencejob.h"
#include "capture/cameraprocess.h"
#include "fitsviewer/fitsview.h"
#include "fitsviewer/fitsdata.h"
#include "indi/clientmanager.h"
#include "indi/driverinfo.h"
#include "indi/drivermanager.h"
#include "indi/guimanager.h"
#include "indi/indilistener.h"
#include "auxiliary/opticaltrainmanager.h"
#include "auxiliary/opticaltrainsettings.h"
#include "indi/indiwebmanager.h"
#include "indi/indigps.h"
#include "indi/indiguider.h"
#include "indi/indirotator.h"
#include "indi/indicommon.h"
#include "skymapcomposite.h"
#include "mosaiccomponent.h"
#include "mosaictiles.h"
#include "skyobjects/skyobject.h"
#include "mount/meridianflipstatuswidget.h"
#include "ekos/auxiliary/rotatorutils.h"
#include "ekos/align/pushtoassistant.h"

#include "ekoslive/ekosliveclient.h"
#include "ekoslive/message.h"
#include "ekoslive/media.h"

#include <basedevice.h>

#include <KConfigDialog>
#include <KMessageBox>
#include <KActionCollection>
#include <knotification.h>

#include <QApplication>
#include <QCheckBox>
#include <QFutureWatcher>
#include <QComboBox>
#include <QDesktopServices>
#include <QDoubleSpinBox>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QLayoutItem>
#include <QLocale>
#include <QScrollArea>
#include <QSet>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QVBoxLayout>

#include <ekos_debug.h>

#include <algorithm>
#include <cmath>

#define MAX_REMOTE_INDI_TIMEOUT 15000
#define MAX_LOCAL_INDI_TIMEOUT  10000

namespace Ekos
{
namespace
{
struct StarStudioDeviceRow
{
    enum class State
    {
        Expected,
        Connecting,
        Connected,
        Problem,
    };

    QString name;
    QString role;
    QString status;
    QString detail;
    QString driverName;
    QString driverVersion;
    int propertyCount { 0 };
    QIcon icon;
    QIcon statusIcon;
    State state { State::Expected };
};

struct StarStudioDeviceSettingRow
{
    QString deviceName;
    QString name;
    QString value;
    QString defaultValue;
    QString state;
    bool changed { false };
};

QString starStudioSafeLabel(const char *label, const char *fallback)
{
    const QString text = QString::fromUtf8(label);
    return text.isEmpty() ? QString::fromUtf8(fallback) : text;
}

QString starStudioPropertyKey(const INDI::Property &prop)
{
    return QString::fromUtf8(prop.getDeviceName()) + QLatin1Char('/') + QString::fromUtf8(prop.getName());
}

QString starStudioNumberText(double value)
{
    return QLocale().toString(value, 'f', std::abs(value) < 10 ? 2 : 1);
}

QString starStudioPropertyValueText(const INDI::Property &prop)
{
    QStringList values;

    switch (prop.getType())
    {
        case INDI_NUMBER:
            for (const auto &number : *prop.getNumber())
                values << i18nc("INDI number value", "%1 %2",
                                starStudioSafeLabel(number.getLabel(), number.getName()),
                                starStudioNumberText(number.getValue()));
            break;

        case INDI_TEXT:
            for (const auto &text : *prop.getText())
            {
                const QString value = QString::fromUtf8(text.getText());
                if (!value.isEmpty())
                    values << i18nc("INDI text value", "%1 %2",
                                    starStudioSafeLabel(text.getLabel(), text.getName()), value);
            }
            break;

        case INDI_SWITCH:
            for (const auto &oneSwitch : *prop.getSwitch())
            {
                if (oneSwitch.getState() == ISS_ON)
                    values << starStudioSafeLabel(oneSwitch.getLabel(), oneSwitch.getName());
            }
            if (values.isEmpty())
                values << i18n("Off");
            break;

        case INDI_LIGHT:
            for (const auto &light : *prop.getLight())
                values << i18nc("INDI light value", "%1 %2",
                                starStudioSafeLabel(light.getLabel(), light.getName()),
                                QString::fromUtf8(light.getStateAsString()));
            break;

        case INDI_BLOB:
            values << i18n("Binary data");
            break;

        case INDI_UNKNOWN:
            values << i18n("Unknown");
            break;
    }

    if (values.count() <= 2)
        return values.join(i18nc("INDI value separator", ", "));

    const QStringList visibleValues = values.mid(0, 2);
    return i18n("%1 and %2 more", visibleValues.join(i18nc("INDI value separator", ", ")), values.count() - 2);
}

QString starStudioPropertyStateText(IPState state)
{
    switch (state)
    {
        case IPS_OK:
            return i18n("Ready");
        case IPS_BUSY:
            return i18n("Working");
        case IPS_ALERT:
            return i18n("Needs attention");
        case IPS_IDLE:
            return i18n("Idle");
    }

    return i18n("Unknown");
}

QIcon starStudioSymbolicIcon(const QStringList &names, const QString &fallbackResource)
{
    for (const QString &name : names)
    {
        if (QIcon::hasThemeIcon(name))
            return QIcon::fromTheme(name);
    }

    return QIcon(fallbackResource);
}

QFrame *starStudioContainerFrame(QWidget *parent, const QString &objectName)
{
    auto *frame = new QFrame(parent);
    frame->setObjectName(objectName);
    frame->setFrameShape(QFrame::NoFrame);
    frame->setStyleSheet(QStringLiteral(
                             "QFrame#%1 {"
                             "border: 1px solid palette(mid);"
                             "border-radius: 8px;"
                             "background: palette(base);"
                             "}").arg(objectName));
    return frame;
}

QLabel *starStudioIconLabel(const QIcon &icon, QWidget *parent, const QString &accessibleName)
{
    auto *label = new QLabel(parent);
    label->setObjectName(QStringLiteral("starStudioDeviceIconL"));
    label->setAccessibleName(accessibleName);
    label->setFixedSize(20, 20);
    label->setAlignment(Qt::AlignCenter);
    label->setPixmap(icon.pixmap(16, 16));
    return label;
}

bool starStudioIsPriorityProperty(const INDI::Property &prop)
{
    static const QSet<QString> names
    {
        QStringLiteral("CCD_TEMPERATURE"),
        QStringLiteral("CCD_GAIN"),
        QStringLiteral("CCD_OFFSET"),
        QStringLiteral("CCD_COOLER"),
        QStringLiteral("CCD_EXPOSURE"),
        QStringLiteral("CCD_BINNING"),
        QStringLiteral("CCD_FRAME"),
        QStringLiteral("TELESCOPE_TRACK_STATE"),
        QStringLiteral("TELESCOPE_TRACK_MODE"),
        QStringLiteral("TELESCOPE_PARK"),
        QStringLiteral("ON_COORD_SET"),
        QStringLiteral("ABS_FOCUS_POSITION"),
        QStringLiteral("FOCUS_SPEED"),
        QStringLiteral("FOCUS_MOTION"),
        QStringLiteral("FILTER_SLOT"),
        QStringLiteral("FILTER_NAME"),
        QStringLiteral("GUIDER_SETTINGS"),
        QStringLiteral("GUIDER_EXPOSURE"),
    };

    return names.contains(QString::fromUtf8(prop.getName()));
}

QString starStudioDriverInterfaceText(uint32_t driverInterface)
{
    QStringList roles;

    if (driverInterface & INDI::BaseDevice::CCD_INTERFACE)
        roles << i18n("Camera");
    if (driverInterface & INDI::BaseDevice::TELESCOPE_INTERFACE)
        roles << i18n("Mount");
    if (driverInterface & INDI::BaseDevice::FOCUSER_INTERFACE)
        roles << i18n("Focuser");
    if (driverInterface & INDI::BaseDevice::FILTER_INTERFACE)
        roles << i18n("Filter Wheel");
    if (driverInterface & INDI::BaseDevice::ROTATOR_INTERFACE)
        roles << i18n("Rotator");
    if (driverInterface & INDI::BaseDevice::DOME_INTERFACE)
        roles << i18n("Dome");
    if (driverInterface & INDI::BaseDevice::WEATHER_INTERFACE)
        roles << i18n("Weather");
    if (driverInterface & INDI::BaseDevice::GPS_INTERFACE)
        roles << i18n("Site");
    if (driverInterface & INDI::BaseDevice::GUIDER_INTERFACE)
        roles << i18n("Guider");
    if (driverInterface & INDI::BaseDevice::DUSTCAP_INTERFACE)
        roles << i18n("Dust Cap");
    if (driverInterface & INDI::BaseDevice::LIGHTBOX_INTERFACE)
        roles << i18n("Light Box");

    return roles.isEmpty() ? i18n("Device") : roles.join(i18nc("device role separator", ", "));
}

QIcon starStudioInterfaceIcon(uint32_t driverInterface)
{
    if (driverInterface & INDI::BaseDevice::CCD_INTERFACE)
        return starStudioSymbolicIcon({QStringLiteral("camera-photo-symbolic")}, QStringLiteral(":/categories/camera.svg"));
    if (driverInterface & INDI::BaseDevice::TELESCOPE_INTERFACE)
        return starStudioSymbolicIcon({QStringLiteral("applications-science-symbolic")}, QStringLiteral(":/categories/mount.svg"));
    if (driverInterface & INDI::BaseDevice::FOCUSER_INTERFACE)
        return starStudioSymbolicIcon({QStringLiteral("preferences-system-symbolic")}, QStringLiteral(":/categories/focuser.svg"));
    if (driverInterface & INDI::BaseDevice::FILTER_INTERFACE)
        return starStudioSymbolicIcon({QStringLiteral("view-grid-symbolic")}, QStringLiteral(":/categories/filterwheel.svg"));
    if (driverInterface & INDI::BaseDevice::ROTATOR_INTERFACE)
        return starStudioSymbolicIcon({QStringLiteral("view-refresh-symbolic")}, QStringLiteral(":/categories/rotator.svg"));
    if (driverInterface & INDI::BaseDevice::DOME_INTERFACE)
        return starStudioSymbolicIcon({QStringLiteral("network-wired-symbolic")}, QStringLiteral(":/categories/dome.svg"));
    if (driverInterface & INDI::BaseDevice::WEATHER_INTERFACE)
        return starStudioSymbolicIcon({QStringLiteral("dialog-information-symbolic")}, QStringLiteral(":/categories/weather.svg"));
    if (driverInterface & INDI::BaseDevice::GPS_INTERFACE)
        return starStudioSymbolicIcon({QStringLiteral("network-wired-symbolic")},
                                      QStringLiteral(":/icons/star-studio-device-symbolic.svg"));
    if (driverInterface & INDI::BaseDevice::GUIDER_INTERFACE)
        return starStudioSymbolicIcon({QStringLiteral("camera-video-symbolic")},
                                      QStringLiteral(":/icons/star-studio-device-symbolic.svg"));

    return starStudioSymbolicIcon({QStringLiteral("document-properties-symbolic")},
                                  QStringLiteral(":/icons/star-studio-device-symbolic.svg"));
}

QIcon starStudioFamilyIcon(DeviceFamily family)
{
    switch (family)
    {
        case KSTARS_CCD:
            return starStudioSymbolicIcon({QStringLiteral("camera-photo-symbolic")}, QStringLiteral(":/categories/camera.svg"));
        case KSTARS_TELESCOPE:
            return starStudioSymbolicIcon({QStringLiteral("applications-science-symbolic")}, QStringLiteral(":/categories/mount.svg"));
        case KSTARS_FOCUSER:
            return starStudioSymbolicIcon({QStringLiteral("preferences-system-symbolic")}, QStringLiteral(":/categories/focuser.svg"));
        case KSTARS_FILTER:
            return starStudioSymbolicIcon({QStringLiteral("view-grid-symbolic")}, QStringLiteral(":/categories/filterwheel.svg"));
        case KSTARS_ROTATOR:
            return starStudioSymbolicIcon({QStringLiteral("view-refresh-symbolic")}, QStringLiteral(":/categories/rotator.svg"));
        case KSTARS_DOME:
            return starStudioSymbolicIcon({QStringLiteral("network-wired-symbolic")}, QStringLiteral(":/categories/dome.svg"));
        case KSTARS_WEATHER:
            return starStudioSymbolicIcon({QStringLiteral("dialog-information-symbolic")}, QStringLiteral(":/categories/weather.svg"));
        case KSTARS_POWER:
            return starStudioSymbolicIcon({QStringLiteral("network-wired-symbolic")}, QStringLiteral(":/categories/power.svg"));
        case KSTARS_ADAPTIVE_OPTICS:
            return starStudioSymbolicIcon({QStringLiteral("preferences-system-symbolic")},
                                          QStringLiteral(":/categories/adaptiveoptics.svg"));
        default:
            return starStudioSymbolicIcon({QStringLiteral("document-properties-symbolic")},
                                          QStringLiteral(":/icons/star-studio-device-symbolic.svg"));
    }
}

QIcon starStudioDeviceStateIcon(StarStudioDeviceRow::State state)
{
    switch (state)
    {
        case StarStudioDeviceRow::State::Connected:
            return starStudioSymbolicIcon({QStringLiteral("network-cellular-connected-symbolic")},
                                          QStringLiteral(":/icons/star-studio-device-symbolic.svg"));
        case StarStudioDeviceRow::State::Connecting:
            return starStudioSymbolicIcon({QStringLiteral("view-refresh-symbolic")},
                                          QStringLiteral(":/icons/star-studio-device-symbolic.svg"));
        case StarStudioDeviceRow::State::Problem:
            return starStudioSymbolicIcon({QStringLiteral("dialog-warning-symbolic")},
                                          QStringLiteral(":/icons/star-studio-device-symbolic.svg"));
        case StarStudioDeviceRow::State::Expected:
            return starStudioSymbolicIcon({QStringLiteral("view-list-symbolic")},
                                          QStringLiteral(":/icons/star-studio-device-symbolic.svg"));
    }

    return starStudioSymbolicIcon({QStringLiteral("document-properties-symbolic")},
                                  QStringLiteral(":/icons/star-studio-device-symbolic.svg"));
}

QString starStudioFamilyText(DeviceFamily family)
{
    return DeviceFamilyLabels.value(family, i18n("Device"));
}

bool starStudioMatchesDriver(const QSharedPointer<ISD::GenericDevice> &device, const QString &driverName)
{
    if (device == nullptr)
        return false;

    if (device->getDeviceName().compare(driverName, Qt::CaseInsensitive) == 0)
        return true;

    const auto &driverInfo = device->getDriverInfo();
    if (driverInfo == nullptr)
        return false;

    return driverInfo->getName().compare(driverName, Qt::CaseInsensitive) == 0 ||
           driverInfo->getLabel().compare(driverName, Qt::CaseInsensitive) == 0 ||
           driverInfo->getUniqueLabel().compare(driverName, Qt::CaseInsensitive) == 0;
}
}

Manager *Manager::_Manager = nullptr;

Manager *Manager::Instance()
{
    if (_Manager == nullptr)
        _Manager = new Manager(Options::independentWindowEkos() ? nullptr : KStars::Instance());

    return _Manager;
}

void Manager::release()
{
    ProfileSettings::release();
    OpticalTrainManager::release();
    OpticalTrainSettings::release();
    RotatorUtils::release();
    PushToAssistant::release();
    delete _Manager;
}

Manager::Manager(QWidget * parent) : QDialog(parent), m_networkManager(this)
{
#ifdef Q_OS_MACOS

    if (Options::independentWindowEkos())
        setWindowFlags(Qt::Window);
    else
    {
        setWindowFlags(Qt::Window | Qt::WindowStaysOnTopHint);
        connect(QApplication::instance(), SIGNAL(applicationStateChanged(Qt::ApplicationState)), this,
                SLOT(changeAlwaysOnTop(Qt::ApplicationState)));
    }
#else
    if (Options::independentWindowEkos())
        //setWindowFlags(Qt::Window | Qt::WindowStaysOnTopHint);
        setWindowFlags(Qt::Window);
#endif
    setupUi(this);
    setWindowTitle(i18nc("@title:window", "Star Studio"));
    setCursor(Qt::ArrowCursor);
    QTimer::singleShot(0, this, &Manager::clearStarStudioBusyCursor);
    m_workspaceSession = std::make_unique<WorkspaceSession>(this);
    // do not show empty targets
    capturePreview->targetLabel->setVisible(false);
    capturePreview->mountTarget->setVisible(false);
    capturePreview->captureStatusWidget->setVisible(false);
    capturePreview->shareWorkspaceSession(m_workspaceSession.get());

    connect(capturePreview, &CapturePreviewWidget::centerTargetRequested, this, &Manager::centerStarStudioTarget);

    connect(capturePreview, &CapturePreviewWidget::centerTargetSettingsRequested, this, []()
    {
        KConfigDialog * alignSettings = KConfigDialog::exists("alignsettings");
        if (alignSettings)
        {
            alignSettings->setEnabled(true);
            alignSettings->show();
            alignSettings->raise();
        }
    });

    connect(globalSearchB, &QPushButton::clicked, this, [this]()
    {
        if (FindDialog::Instance()->execWithParent(this) == QDialog::Accepted)
        {
            auto object = FindDialog::Instance()->targetObject();
            if (object != nullptr)
            {
                setStarStudioTarget(*object);
            }
        }
    });

    connect(goToTargetB, &QPushButton::clicked, this, &Manager::goToStarStudioTarget);
    connect(centerSelectedTargetB, &QPushButton::clicked, this, &Manager::centerStarStudioTarget);
    connect(addTargetPlanB, &QPushButton::clicked, this, &Manager::addStarStudioTargetToCapturePlan);
    connect(openSkyMapB, &QPushButton::clicked, this, &Manager::openStarStudioSkyMap);
    connect(advancedEkosB, &QPushButton::toggled, this, &Manager::setStarStudioAdvancedVisible);
    workspaceTitleL->setAccessibleName(i18n("Image Workspace"));
    workspaceTitleL->setAccessibleDescription(i18n("Primary workspace for capture preview and frame inspection."));
    globalSearchB->setAccessibleName(i18n("Find Target"));
    globalSearchB->setAccessibleDescription(i18n("Open Target Finder without leaving the capture workspace."));
    goToTargetB->setAccessibleName(i18n("Go To Target"));
    goToTargetB->setAccessibleDescription(i18n("Slew the mount to the selected target."));
    centerSelectedTargetB->setAccessibleName(i18n("Center Target"));
    centerSelectedTargetB->setAccessibleDescription(
        i18n("Capture, plate solve, and correct the mount for the selected target."));
    addTargetPlanB->setAccessibleName(i18n("Add to Capture Plan"));
    addTargetPlanB->setAccessibleDescription(i18n("Add the selected target to the capture plan."));
    openSkyMapB->setAccessibleName(i18n("Open Star Map"));
    openSkyMapB->setAccessibleDescription(i18n("Open the supporting sky map target-finding view."));
    advancedEkosB->setAccessibleName(i18n("Advanced Controls"));
    advancedEkosB->setAccessibleDescription(i18n("Show or hide expert module controls and diagnostics."));
    updateStarStudioHeaderForWidth();
    updateStarStudioTargetActions();
    updateStarStudioTargetSummary();

    // Lift the workspace shell out of the Setup tab so it remains visible while the user
    // switches between image-heavy modules.
    verticalLayout->removeWidget(deviceSplitter);
    splitter->insertWidget(0, deviceSplitter);
    deviceSplitter->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    toolsWidget->setSizePolicy(QSizePolicy::MinimumExpanding, QSizePolicy::Expanding);

    splitter->setStretchFactor(0, 5);
    splitter->setStretchFactor(1, 3);
    splitter->setStretchFactor(2, 1);
    splitter->setSizes(QList<int>({36000, 18000, 7000}));

    // Give the embedded workspace clear visual priority over the contextual side panel.
    deviceSplitter->setStretchFactor(0, 4);
    deviceSplitter->setStretchFactor(1, 1);
    deviceSplitter->setSizes(QList<int>({36000, 9000}));
    deviceSplitter->setChildrenCollapsible(false);
    rememberWorkspacePriorityRatio();
    connect(deviceSplitter, &QSplitter::splitterMoved, this, [this]()
    {
        rememberWorkspacePriorityRatio();
    });
    capturePreview->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    rightLayoutWidget->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Expanding);
    rightLayoutWidget->setMaximumWidth(480);
    initializeStarStudioSessionPanel();
    initializeStarStudioEquipmentPanel();

    qRegisterMetaType<Ekos::CommunicationStatus>("Ekos::CommunicationStatus");
    qDBusRegisterMetaType<Ekos::CommunicationStatus>();

    new EkosAdaptor(this);
    QDBusConnection::sessionBus().registerObject("/KStars/Ekos", this);

    setWindowIcon(QIcon::fromTheme("kstars_ekos"));

    profileModel.reset(new QStandardItemModel(0, 4));
    profileModel->setHorizontalHeaderLabels(QStringList() << "id"
                                            << "name"
                                            << "host"
                                            << "port");

    m_CountdownTimer.setInterval(1000);
    connect(&m_CountdownTimer, &QTimer::timeout, this, &Ekos::Manager::updateCaptureCountDown);

    toolsWidget->setIconSize(QSize(48, 48));
    connect(toolsWidget, &QTabWidget::currentChanged, this, &Ekos::Manager::processTabChange, Qt::UniqueConnection);

    // Enable scheduler Tab
    toolsWidget->setTabEnabled(1, false);

    // Enable analyze Tab
    toolsWidget->setTabEnabled(2, false);

    // Start/Stop INDI Server
    connect(processINDIB, &QPushButton::clicked, this, &Ekos::Manager::processINDI);
    processINDIB->setIcon(QIcon::fromTheme("media-playback-start"));
    processINDIB->setToolTip(i18n("Start"));

    // Connect/Disconnect INDI devices
    connect(connectB, &QPushButton::clicked, this, &Ekos::Manager::connectDevices);
    connect(disconnectB, &QPushButton::clicked, this, &Ekos::Manager::disconnectDevices);

    // Init EkosLive client
    ekosLiveB->setAttribute(Qt::WA_LayoutUsesWidgetRect);
    ekosLiveClient.reset(new EkosLive::Client(this));
    connect(ekosLiveClient.get(), &EkosLive::Client::connected, this, [this]()
    {
        Q_EMIT ekosLiveStatusChanged(true);
    });
    connect(ekosLiveClient.get(), &EkosLive::Client::disconnected, this, [this]()
    {
        Q_EMIT ekosLiveStatusChanged(false);
    });

    // INDI Control Panel
    //connect(controlPanelB, &QPushButton::clicked, GUIManager::Instance(), SLOT(show()));
    connect(ekosLiveB, &QPushButton::clicked, this, [&]()
    {
        ekosLiveClient.get()->show();
        ekosLiveClient.get()->raise();
    });

    connect(this, &Manager::ekosStatusChanged, ekosLiveClient.get()->message(), &EkosLive::Message::setEkosStatingStatus);
    connect(this, &Manager::indiStatusChanged, ekosLiveClient.get()->message(), &EkosLive::Message::setINDIStatus);
    connect(ekosLiveClient.get()->message(), &EkosLive::Message::connected, this, [&]()
    {
        ekosLiveB->setIcon(QIcon(":/icons/cloud-online.svg"));
    });
    connect(ekosLiveClient.get()->message(), &EkosLive::Message::disconnected, this, [&]()
    {
        ekosLiveB->setIcon(QIcon::fromTheme("folder-cloud"));
    });
    connect(ekosLiveClient.get()->media(), &EkosLive::Media::newBoundingRect, ekosLiveClient.get()->message(),
            &EkosLive::Message::setBoundingRect);
    connect(ekosLiveClient.get()->message(), &EkosLive::Message::resetPolarView, ekosLiveClient.get()->media(),
            &EkosLive::Media::resetPolarView);
    connect(KSMessageBox::Instance(), &KSMessageBox::newMessage, ekosLiveClient.get()->message(),
            &EkosLive::Message::sendDialog);

    auto tiles = KStarsData::Instance()->skyComposite()->mosaicComponent()->tiles();
    if (tiles)
    {
        tiles->setUpdateCallback([this](const QJsonObject & tiles)
        {
            if (ekosLiveClient && ekosLiveClient->message())
            {
                ekosLiveClient->message()->sendMosaicTiles(tiles);
            }
        });
    }

    // Port Selector
    m_PortSelectorTimer.setInterval(500);
    m_PortSelectorTimer.setSingleShot(true);
    connect(&m_PortSelectorTimer, &QTimer::timeout, this, [this]()
    {
        if (m_PortSelector && m_CurrentProfile->portSelector)
        {
            if (m_PortSelector->shouldShow())
            {
                m_PortSelector->show();
                m_PortSelector->raise();

                ekosLiveClient.get()->message()->requestPortSelection(true);
            }
            // If port selector is enabled, but we have zero ports to work with, let's proceed to connecting if it is enabled.
            else if (m_CurrentProfile->autoConnect)
                setPortSelectionComplete();
        }
        else if (m_CurrentProfile->autoConnect)
            setPortSelectionComplete();
    });
    connect(portSelectorB, &QPushButton::clicked, this, [&]()
    {
        if (m_PortSelector)
        {
            m_PortSelector->show();
            m_PortSelector->raise();
        }
    });

    connect(this, &Ekos::Manager::ekosStatusChanged, this, [&](Ekos::CommunicationStatus status)
    {
        indiControlPanelB->setEnabled(status == Ekos::Success);
        connectB->setEnabled(false);
        disconnectB->setEnabled(false);
        extensionB->setEnabled(false);
        extensionCombo->setEnabled(false);
        profileGroup->setEnabled(status == Ekos::Idle || status == Ekos::Error);
        m_isStarted = (status == Ekos::Success || status == Ekos::Pending);
        if (status == Ekos::Success)
        {
            processINDIB->setIcon(QIcon::fromTheme("media-playback-stop"));
            processINDIB->setToolTip(i18n("Stop"));
            setWindowTitle(i18nc("@title:window", "Star Studio - %1 Devices", m_CurrentProfile->name));
            setStarStudioAdvancedVisible(false);
        }
        else if (status == Ekos::Error || status == Ekos::Idle)
        {
            processINDIB->setIcon(QIcon::fromTheme("media-playback-start"));
            processINDIB->setToolTip(i18n("Start"));
            setStarStudioAdvancedVisible(false);
        }
        else
        {
            processINDIB->setIcon(QIcon::fromTheme("call-stop"));
            processINDIB->setToolTip(i18n("Connection in progress. Click to abort."));
        }
        updateStarStudioSessionPanel();
        updateStarStudioTargetActions();
    });
    connect(indiControlPanelB, &QPushButton::clicked, this, [&]()
    {
        KStars::Instance()->actionCollection()->action("show_control_panel")->trigger();
    });
    connect(optionsB, &QPushButton::clicked, this, [&]()
    {
        KStars::Instance()->actionCollection()->action("configure")->trigger();
    });
    // Save as above, but it appears in all modules
    connect(ekosOptionsB, &QPushButton::clicked, this, &Ekos::Manager::showEkosOptions);

    connect(helpB, &QPushButton::clicked, this, &Ekos::Manager::help);
    helpB->setIcon(QIcon::fromTheme("help-about"));

    // Clear Ekos Log
    connect(clearB, &QPushButton::clicked, this, &Ekos::Manager::clearLog);

    // Logs
    KConfigDialog * dialog = new KConfigDialog(this, "logssettings", Options::self());
    opsLogs = new Ekos::OpsLogs();
    KPageWidgetItem * page = dialog->addPage(opsLogs, i18n("Logging"));
    page->setIcon(QIcon::fromTheme("configure"));
    connect(logsB, &QPushButton::clicked, dialog, &KConfigDialog::show);
    connect(dialog->button(QDialogButtonBox::Apply), &QPushButton::clicked, this, &Ekos::Manager::updateDebugInterfaces);
    connect(dialog->button(QDialogButtonBox::Ok), &QPushButton::clicked, this, &Ekos::Manager::updateDebugInterfaces);

    // Profiles
    connect(addProfileB, &QPushButton::clicked, this, qOverload<>(&Ekos::Manager::addProfile));
    connect(editProfileB, &QPushButton::clicked, this, qOverload<>(&Ekos::Manager::editProfile));
    connect(deleteProfileB, &QPushButton::clicked, this, qOverload<>(&Ekos::Manager::deleteProfile));
    connect(profileCombo, static_cast<void(QComboBox::*)(const QString &)>(&QComboBox::currentTextChanged), this,
            [ = ](const QString & text)
    {
        Options::setProfile(text);
        if (m_starStudioProfileCB != nullptr && m_starStudioProfileCB->currentText() != text)
        {
            const QSignalBlocker blocker(m_starStudioProfileCB);
            m_starStudioProfileCB->setCurrentText(text);
        }
        if (text == "Simulators")
        {
            editProfileB->setEnabled(false);
            deleteProfileB->setEnabled(false);
        }
        else
        {
            editProfileB->setEnabled(true);
            deleteProfileB->setEnabled(true);
        }
        updateStarStudioSessionPanel();
    });

    // Settle timer
    // Debounce until property stream settles down for a second.
    settleTimer.setInterval(1000);
    connect(&settleTimer, &QTimer::timeout, this, [&]()
    {
        if (m_settleStatus != Ekos::Success)
        {
            m_settleStatus = Ekos::Success;
            Q_EMIT settleStatusChanged(m_settleStatus);
        }
    });

    // Ekos Wizard
    connect(wizardProfileB, &QPushButton::clicked, this, &Ekos::Manager::wizardProfile);

    addProfileB->setAttribute(Qt::WA_LayoutUsesWidgetRect);
    editProfileB->setAttribute(Qt::WA_LayoutUsesWidgetRect);
    deleteProfileB->setAttribute(Qt::WA_LayoutUsesWidgetRect);

    // Set Profile icons
    addProfileB->setIcon(QIcon::fromTheme("list-add"));
    addProfileB->setAttribute(Qt::WA_LayoutUsesWidgetRect);
    editProfileB->setIcon(QIcon::fromTheme("document-edit"));
    editProfileB->setAttribute(Qt::WA_LayoutUsesWidgetRect);
    deleteProfileB->setIcon(QIcon::fromTheme("list-remove"));
    deleteProfileB->setAttribute(Qt::WA_LayoutUsesWidgetRect);
    wizardProfileB->setIcon(QIcon::fromTheme("tools-wizard"));
    wizardProfileB->setAttribute(Qt::WA_LayoutUsesWidgetRect);
    customDriversB->setIcon(QIcon::fromTheme("roll"));
    customDriversB->setAttribute(Qt::WA_LayoutUsesWidgetRect);

    connect(customDriversB, &QPushButton::clicked, DriverManager::Instance(), &DriverManager::showCustomDrivers);

    // Load all drivers
    loadDrivers();

    // Load add driver profiles
    loadProfiles();

    // On startup, silently import any profiles that exist in the INDI Web Manager but
    // not yet in KStars.  We do this once per unique Web Manager endpoint (host:port)
    // so that a user who creates profiles on a remote StellarMate/INDI server sees them
    // appear here automatically.  The operation is non-blocking and KStars profiles
    // always win (existing ones are never overwritten).
    {
        // Allow test suites (or CI) to opt-out of the async Web Manager sync so that
        // a locally running INDI Web Manager does not inject profiles into the fresh
        // test database and prevent the ProfileWizard from appearing.
        if (qEnvironmentVariable("KSTARS_NO_WEB_MANAGER_SYNC") != "1")
        {
            QSet<QString> syncedManagers;
            for (const auto &pi : profiles)
            {
                if (pi->INDIWebManagerPort > 0)
                {
                    const QString key =
                        QString("%1:%2").arg(pi->host).arg(pi->INDIWebManagerPort);
                    if (!syncedManagers.contains(key))
                    {
                        syncedManagers.insert(key);
                        syncProfilesFromWebManager(pi);
                    }
                }
            }

            // Also probe the default local Web Manager endpoint (localhost:8624) so that
            // a fresh KStars with only the "Simulators" profile can still auto-import
            // profiles from a locally running INDI Web Manager.
            // syncProfilesFromWebManager() is fully async and silently no-ops if nothing
            // is listening on that port.
            if (!syncedManagers.contains("localhost:8624"))
            {
                QSharedPointer<ProfileInfo> localPI(new ProfileInfo(-1, "local-wm"));
                localPI->host               = "localhost";
                localPI->INDIWebManagerPort = 8624;
                syncProfilesFromWebManager(localPI);
            }
        }
    }

    // INDI Control Panel and Ekos Options
    optionsB->setIcon(QIcon::fromTheme("configure", QIcon(":/icons/ekos_setup.png")));
    optionsB->setAttribute(Qt::WA_LayoutUsesWidgetRect);

    // Setup Tab
    toolsWidget->tabBar()->setTabIcon(0, QIcon(":/icons/ekos_setup.png"));
    toolsWidget->tabBar()->setTabToolTip(0, i18n("Setup"));

    // Initialize Ekos Scheduler Module
    schedulerProcess.reset(new Scheduler());
    int index = addModuleTab(EkosModule::Scheduler, schedulerModule(), QIcon(":/icons/ekos_scheduler.png"));
    toolsWidget->tabBar()->setTabToolTip(index, i18n("Scheduler"));
    capturePreview->shareSchedulerModuleState(schedulerModule()->moduleState());
    connect(schedulerModule()->process().data(), &SchedulerProcess::newLog, this, &Ekos::Manager::updateLog);
    connect(schedulerModule(), &Ekos::Scheduler::newTarget, this, &Manager::setTarget);
    // Scheduler <---> EkosLive connections
    connect(schedulerModule(), &Ekos::Scheduler::jobsUpdated, ekosLiveClient.get()->message(),
            &EkosLive::Message::sendSchedulerJobs, Qt::UniqueConnection);
    connect(schedulerModule(), &Ekos::Scheduler::settingsUpdated, ekosLiveClient.get()->message(),
            &EkosLive::Message::sendSchedulerSettings, Qt::UniqueConnection);
    connect(schedulerModule()->process().data(), &SchedulerProcess::newLog, ekosLiveClient.get()->message(),
            [this]()
    {
        QJsonObject cStatus =
        {
            {"log", schedulerModule()->moduleState()->getLogText()}
        };

        ekosLiveClient.get()->message()->sendSchedulerStatus(cStatus);
    });
    connect(schedulerModule(), &Ekos::Scheduler::newStatus, ekosLiveClient.get()->message(),
            [this](Ekos::SchedulerState state)
    {
        QJsonObject cStatus =
        {
            {"status", state}
        };

        ekosLiveClient.get()->message()->sendSchedulerStatus(cStatus);
    });

    // Initialize Ekos Analyze Module
    analyzeProcess.reset(new Ekos::Analyze());
    connect(analyzeProcess.get(), &Ekos::Analyze::newLog, this, &Ekos::Manager::updateLog);

    index = addModuleTab(EkosModule::Analyze, analyzeProcess.get(), QIcon(":/icons/ekos_analyze.png"));
    toolsWidget->tabBar()->setTabToolTip(index, i18n("Analyze"));

    numPermanentTabs = index + 1;

    // Extensions
    extensionTimer.setSingleShot(true);
    groupBox_4->setHidden(true);
    extensionB->setIcon(QIcon::fromTheme("media-playback-start"));
    connect(extensionB, &QPushButton::clicked, this, [this]
    {
        if (extensionB->icon().name() == "media-playback-start")
        {
            extensionTimer.setInterval(1000);
            connect(&extensionTimer, &QTimer::timeout, this, [this]
            {
                appendLogText(i18n("Extension '%1' failed to start, aborting", extensionCombo->currentText()));
                m_extensions.kill();
            });
            extensionTimer.start();
            extensionAbort = false;
            m_extensions.run(extensionCombo->currentText());
        }
        else if (extensionB->icon().name() == "media-playback-stop")
        {
            if (!extensionAbort)
            {
                extensionTimer.setInterval(10000);
                connect(&extensionTimer, &QTimer::timeout, this, [this]
                {
                    appendLogText(i18n("Extension '%1' failed to stop, abort enabled", extensionCombo->currentText()));
                    extensionB->setEnabled(true);
                    extensionAbort = true;
                });
                extensionTimer.start();
                m_extensions.stop();
            }
            else
            {
                appendLogText(i18n("Extension '%1' aborting", extensionCombo->currentText()));
                m_extensions.kill();
            }
        }
    });
    connect(&m_extensions, &extensions::extensionStateChanged, this, [this](Ekos::ExtensionState state)
    {
        switch (state)
        {
            case EXTENSION_START_REQUESTED:
                appendLogText(i18n("Extension '%1' start requested", extensionCombo->currentText()));
                extensionB->setEnabled(false);
                extensionCombo->setEnabled(false);
                break;
            case EXTENSION_STARTED:
                appendLogText(i18n("Extension '%1' started", extensionCombo->currentText()));
                extensionB->setIcon(QIcon::fromTheme("media-playback-stop"));
                extensionB->setEnabled(true);
                extensionCombo->setEnabled(false);
                extensionTimer.stop();
                disconnect(&extensionTimer, &QTimer::timeout, this, nullptr);
                break;
            case EXTENSION_STOP_REQUESTED:
                appendLogText(i18n("Extension '%1' stop requested", extensionCombo->currentText()));
                extensionB->setEnabled(false);
                extensionCombo->setEnabled(false);
                break;
            case EXTENSION_STOPPED:
                appendLogText(i18n("Extension '%1' stopped", extensionCombo->currentText()));
                extensionB->setIcon(QIcon::fromTheme("media-playback-start"));
                extensionB->setEnabled(true);
                extensionCombo->setEnabled(true);
                extensionTimer.stop();
                disconnect(&extensionTimer, &QTimer::timeout, this, nullptr);
        }
        m_extensionStatus = state;
        Q_EMIT extensionStatusChanged();
    });
    connect(extensionCombo, &QComboBox::currentTextChanged, this, [this] (QString text)
    {
        extensionCombo->setToolTip(m_extensions.getTooltip(text));
    });
    connect(&m_extensions, &extensions::extensionOutput, this, [this] (QString message)
    {
        appendLogText(QString(i18n("Extension '%1': %2", extensionCombo->currentText(), message.trimmed())));
    });

    // Temporary fix. Not sure how to resize Ekos Dialog to fit contents of the various tabs in the QScrollArea which are added
    // dynamically. I used setMinimumSize() but it doesn't appear to make any difference.
    // Also set Layout policy to SetMinAndMaxSize as well. Any idea how to fix this?
    // FIXME
    //resize(1000,750);

    mountStatusLayout->setAlignment(Qt::AlignVCenter);

    if (Options::ekosLeftIcons())
    {
        toolsWidget->setTabPosition(QTabWidget::West);
        QTransform trans;
        trans.rotate(90);

        for (int i = 0; i < numPermanentTabs; ++i)
        {
            QIcon icon  = toolsWidget->tabIcon(i);
            QPixmap pix = icon.pixmap(QSize(48, 48));
            icon        = QIcon(pix.transformed(trans));
            toolsWidget->setTabIcon(i, icon);
        }
    }

    //Note:  This is to prevent a button from being called the default button
    //and then executing when the user hits the enter key such as when on a Text Box

    QList<QPushButton *> qButtons = findChildren<QPushButton *>();
    for (auto &button : qButtons)
        button->setAutoDefault(false);


    if (qgetenv("KDE_FULL_SESSION") != "true")
    {
        if (!Options::ekosGeometry().isEmpty())
            restoreGeometry(QByteArray::fromBase64(Options::ekosGeometry().toLatin1()));
        else
            resize(600, 600);
    }
    else
        resize(Options::ekosWindowWidth(), Options::ekosWindowHeight());

    setStarStudioAdvancedVisible(false);

}

void Manager::changeAlwaysOnTop(Qt::ApplicationState state)
{
    if (isVisible())
    {
        if (state == Qt::ApplicationActive)
            setWindowFlags(Qt::Window | Qt::WindowStaysOnTopHint);
        else
            setWindowFlags(windowFlags() & ~Qt::WindowStaysOnTopHint);
        show();
    }
}

Manager::~Manager()
{
    toolsWidget->disconnect(this);
}

void Manager::closeEvent(QCloseEvent * event)
{
    //    QAction * a = KStars::Instance()->actionCollection()->action("show_ekos");
    //    a->setChecked(false);

    if (qgetenv("KDE_FULL_SESSION") != "true")
        Options::setEkosGeometry(QString::fromLatin1(saveGeometry().toBase64()));

    if (qApp->property("starStudioEntrypoint").toBool())
    {
        event->accept();
        qApp->quit();
        return;
    }

    // 2019-02-14 JM: Close event, for some reason, make all the children disappear
    // when the widget is shown again. Applying a workaround here

    event->ignore();
    hide();
}

void Manager::hideEvent(QHideEvent * /*event*/)
{
    if (qgetenv("KDE_FULL_SESSION") != "true")
        Options::setEkosGeometry(QString::fromLatin1(saveGeometry().toBase64()));
    else
    {
        Options::setEkosWindowWidth(width());
        Options::setEkosWindowHeight(height());
    }

    QAction * a = KStars::Instance()->actionCollection()->action("show_ekos");
    a->setChecked(false);
}

// Returns true if the url will result in a successful get.
// Times out after 3 seconds.
bool Manager::checkIfPageExists(const QString &urlString)
{
    if (urlString.isEmpty())
        return false;

    QUrl url(urlString);
    QNetworkRequest request(url);
    QNetworkReply *reply = m_networkManager.get(request);

    QEventLoop loop;
    connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);

    QTimer timer;
    timer.setSingleShot(true);
    timer.setInterval(3000); // 3 seconds timeout

    connect(&timer, &QTimer::timeout, &loop, &QEventLoop::quit);
    timer.start();
    loop.exec();
    timer.stop();

    if (reply->error() == QNetworkReply::NoError)
    {
        reply->deleteLater();
        return true;
    }
    else if (timer.isActive() )
    {
        reply->deleteLater();
        return false;
    }
    else
    {
        reply->deleteLater();
        return false;
    }
}

void Manager::help()
{
    QString urlStr("https://kstars-docs.kde.org/%1/user_manual/ekos.html");
    QWidget *widget = toolsWidget->currentWidget();
    if (widget)
    {
        if (widget == alignModule())
            urlStr = "https://kstars-docs.kde.org/%1/user_manual/ekos-align.html";
        else if (widget == captureModule())
            urlStr = "https://kstars-docs.kde.org/%1/user_manual/ekos-capture.html";
        else if (widget == focusModule())
            urlStr = "https://kstars-docs.kde.org/%1/user_manual/ekos-focus.html";
        else if (widget == guideModule())
            urlStr = "https://kstars-docs.kde.org/%1/user_manual/ekos-guide.html";
        //else if (widget == mountModule())
        //    url = "https://kstars-docs.kde.org/%1/user_manual/ekos-mount.html";
        else if (widget == schedulerModule())
            urlStr = "https://kstars-docs.kde.org/%1/user_manual/ekos-scheduler.html";
        //else if (widget == observatoryProcess.get())
        //    url = "https://kstars-docs.kde.org/%1/user_manual/ekos-observatory.html";
        else if (widget == analyzeProcess.get())
            urlStr = "https://kstars-docs.kde.org/%1/user_manual/ekos-analyze.html";
    }
    QLocale locale;
    QString fullStr = QString(urlStr).arg(locale.name());
    if (!checkIfPageExists(fullStr))
    {
        const int underscoreIndex = locale.name().indexOf('_');
        QString firstPart = locale.name().mid(0, underscoreIndex);
        fullStr = QString(urlStr).arg(firstPart);
        if (!checkIfPageExists(fullStr))
            fullStr = QString(urlStr).arg("en");
    }
    if (!fullStr.isEmpty())
        QDesktopServices::openUrl(QUrl(fullStr));
}

void Manager::showEvent(QShowEvent * /*event*/)
{
    QAction * a = KStars::Instance()->actionCollection()->action("show_ekos");
    a->setChecked(true);

    // Keep the image workspace unobstructed on normal first launch. The wizard
    // remains available as an explicit action and only auto-opens when no
    // profiles exist at all.
    if (profileWizardLaunched == false && profiles.isEmpty())
    {
        profileWizardLaunched = true;
        wizardProfile();
    }
}

void Manager::resizeEvent(QResizeEvent *)
{
    if (qgetenv("KDE_FULL_SESSION") != "true")
        Options::setEkosGeometry(QString::fromLatin1(saveGeometry().toBase64()));

    if (m_workspaceRepairQueued == false)
    {
        m_workspaceRepairQueued = true;
        QTimer::singleShot(0, this, [this]()
        {
            m_workspaceRepairQueued = false;
            repairWorkspacePriorityAfterResize();
        });
    }

    focusProgressWidget->updateFocusDetailView();
    guideManager->updateGuideDetailView();
    updateStarStudioHeaderForWidth();
}

void Manager::rememberWorkspacePriorityRatio()
{
    const QList<int> sizes = deviceSplitter->sizes();
    if (sizes.size() != 2)
        return;

    const int totalWidth = sizes[0] + sizes[1];
    if (totalWidth <= 1 || sizes[0] <= sizes[1])
        return;

    m_workspacePriorityRatio = static_cast<double>(sizes[0]) / static_cast<double>(totalWidth);
}

void Manager::repairWorkspacePriorityAfterResize()
{
    const QList<int> sizes = deviceSplitter->sizes();
    if (sizes.size() != 2)
        return;

    const int totalWidth = sizes[0] + sizes[1];
    if (totalWidth <= 1)
        return;

    const int minimumWorkspaceWidth = totalWidth / 2 + 1;
    if (sizes[0] >= minimumWorkspaceWidth)
    {
        rememberWorkspacePriorityRatio();
        return;
    }

    const int preferredWorkspaceWidth = std::clamp(
                                            static_cast<int>(std::lround(totalWidth * m_workspacePriorityRatio)),
                                            minimumWorkspaceWidth,
                                            totalWidth - 1);

    QSignalBlocker blocker(deviceSplitter);
    deviceSplitter->setSizes(QList<int>({preferredWorkspaceWidth, totalWidth - preferredWorkspaceWidth}));
}

void Manager::loadProfiles()
{
    profiles.clear();
    KStarsData::Instance()->userdb()->GetAllProfiles(profiles);

    profileModel->clear();

    for (auto &pi : profiles)
    {
        QList<QStandardItem *> info;

        info << new QStandardItem(pi->id) << new QStandardItem(pi->name) << new QStandardItem(pi->host)
             << new QStandardItem(pi->port);
        profileModel->appendRow(info);
    }

    profileModel->sort(0);
    profileCombo->blockSignals(true);
    profileCombo->setModel(profileModel.get());
    profileCombo->setModelColumn(1);
    profileCombo->blockSignals(false);
    if (m_starStudioProfileCB != nullptr)
    {
        m_starStudioProfileCB->blockSignals(true);
        m_starStudioProfileCB->setModel(profileModel.get());
        m_starStudioProfileCB->setModelColumn(1);
        m_starStudioProfileCB->blockSignals(false);
    }

    // Load last used profile from options
    int index = profileCombo->findText(Options::profile());
    // If not found, set it to first item
    if (index == -1)
        index = 0;
    profileCombo->setCurrentIndex(index);
    if (m_starStudioProfileCB != nullptr)
        m_starStudioProfileCB->setCurrentIndex(index);
    updateStarStudioSessionPanel();
}

void Manager::syncProfilesFromWebManager(const QSharedPointer<ProfileInfo> &pi)
{
    // Build the set of profile names already in KStars so we can skip duplicates.
    // KStars profiles always take precedence over Web Manager profiles.
    QSet<QString> existingNames;
    for (const auto &p : profiles)
        existingNames.insert(p->name);

    const QString wmHost = pi->host;
    const int     wmPort = pi->INDIWebManagerPort;

    // Step 1: GET /api/profiles — list all profiles on the Web Manager.
    //
    // This uses the already-existing m_networkManager (a main-thread object) so
    // there is NO QtConcurrent thread, NO QEventLoop::exec(), and NO blocking of
    // any kind.  Every callback runs between normal event-loop iterations.
    const QUrl listUrl(QString("http://%1:%2/api/profiles").arg(wmHost).arg(wmPort));
    QNetworkReply *listReply = m_networkManager.get(QNetworkRequest(listUrl));

    connect(listReply, &QNetworkReply::finished, this,
            [this, listReply, wmHost, wmPort, existingNames]()
    {
        listReply->deleteLater();

        if (listReply->error() != QNetworkReply::NoError)
        {
            qCDebug(KSTARS_EKOS) << "Web Manager sync: failed to list profiles:"
                                 << listReply->errorString();
            return;
        }

        QJsonParseError parseError;
        const QJsonDocument doc =
            QJsonDocument::fromJson(listReply->readAll(), &parseError);
        if (parseError.error != QJsonParseError::NoError || !doc.isArray())
            return;

        // Collect only profile names that are new to KStars.
        QStringList toImport;
        for (const QJsonValue &val : doc.array())
        {
            const QString name = val.toObject()["name"].toString();
            if (!name.isEmpty() && !existingNames.contains(name))
                toImport.append(name);
        }

        if (toImport.isEmpty())
            return;

        // Step 2: For every new profile, chain two async GETs (info then labels)
        // and write the result to the KStars DB when both have returned.
        // A shared counter triggers a single loadProfiles() refresh at the end.
        auto remaining = std::make_shared<int>(toImport.size());
        auto anyAdded  = std::make_shared<bool>(false);

        for (const QString &profileName : toImport)
        {
            // 2a: GET /api/profiles/<name>
            const QUrl infoUrl(
                QString("http://%1:%2/api/profiles/%3").arg(wmHost).arg(wmPort).arg(profileName));
            QNetworkReply *infoReply = m_networkManager.get(QNetworkRequest(infoUrl));

            connect(infoReply, &QNetworkReply::finished, this,
                    [this, infoReply, wmHost, wmPort, profileName, remaining, anyAdded]()
            {
                infoReply->deleteLater();

                int       port      = 7624;
                bool      autoConn  = false;
                QString   driverSrc = "system";
                QByteArray scripts;


                if (infoReply->error() == QNetworkReply::NoError)
                {
                    const QJsonObject info =
                        QJsonDocument::fromJson(infoReply->readAll()).object();
                    port      = info["port"].toInt(7624);
                    autoConn  = info["autoconnect"].toInt(1) == 1;
                    driverSrc = info["driver_source"].toString("system");
                    if (info.contains("scripts") && info["scripts"].isArray())
                        scripts = QJsonDocument(info["scripts"].toArray())
                                  .toJson(QJsonDocument::Compact);
                }

                // 2b: GET /api/profiles/<name>/labels  — local driver labels
                const QUrl labelsUrl(
                    QString("http://%1:%2/api/profiles/%3/labels")
                    .arg(wmHost).arg(wmPort).arg(profileName));
                QNetworkReply *labelsReply =
                    m_networkManager.get(QNetworkRequest(labelsUrl));

                connect(labelsReply, &QNetworkReply::finished, this,
                        [this, labelsReply, wmHost, wmPort, profileName,
                         port, autoConn, driverSrc, scripts, remaining, anyAdded]()
                {
                    labelsReply->deleteLater();

                    QStringList driverLabels;
                    if (labelsReply->error() == QNetworkReply::NoError)
                    {
                        for (const QJsonValue &v :
                                QJsonDocument::fromJson(labelsReply->readAll()).array())
                        {
                            const QString lbl = v.toObject()["label"].toString();
                            if (!lbl.isEmpty())
                                driverLabels.append(lbl);
                        }
                    }

                    // 2c: GET /api/profiles/<name>/remote  — remote driver string
                    //     Returns a JSON-encoded string: "device@host:port,device2@host:port2"
                    const QUrl remoteUrl(
                        QString("http://%1:%2/api/profiles/%3/remote")
                        .arg(wmHost).arg(wmPort).arg(profileName));
                    QNetworkReply *remoteReply =
                        m_networkManager.get(QNetworkRequest(remoteUrl));

                    connect(remoteReply, &QNetworkReply::finished, this,
                            [this, remoteReply, wmHost, wmPort, profileName,
                             port, autoConn, driverSrc, scripts,
                             driverLabels, remaining, anyAdded]()
                    {
                        remoteReply->deleteLater();

                        QString remoteDrivers;
                        if (remoteReply->error() == QNetworkReply::NoError)
                        {
                            remoteDrivers = QString::fromUtf8(remoteReply->readAll()).trimmed();
                            // The web manager returns the driver string JSON-encoded (with surrounding quotes).
                            // Strip them to get the plain comma-separated driver string.
                            if (remoteDrivers.startsWith('"') && remoteDrivers.endsWith('"') && remoteDrivers.length() >= 2)
                                remoteDrivers = remoteDrivers.mid(1, remoteDrivers.length() - 2);
                        }

                        // 3: Import profile — runs on the main thread (this is a
                        //    signal/slot callback, not a worker thread).
                        //
                        // Re-query the DB right before inserting so that a concurrent
                        // callback (from another web manager sync) cannot create a
                        // duplicate entry for the same profile name.
                        {
                            QList<QSharedPointer<ProfileInfo>> currentProfiles;
                            KStarsData::Instance()->userdb()->GetAllProfiles(currentProfiles);
                            const bool alreadyExists = std::any_of(
                                                           currentProfiles.cbegin(), currentProfiles.cend(),
                                                           [&profileName](const QSharedPointer<ProfileInfo> &p)
                            {
                                return p->name == profileName;
                            });
                            if (alreadyExists)
                            {
                                qCDebug(KSTARS_EKOS)
                                        << "Web Manager sync: profile" << profileName
                                        << "already exists — skipping duplicate import";
                                if (--(*remaining) == 0 && *anyAdded)
                                    loadProfiles();
                                return;
                            }
                        }

                        const int newId =
                            KStarsData::Instance()->userdb()->AddProfile(profileName);
                        if (newId >= 0)
                        {
                            QSharedPointer<ProfileInfo> newPI(
                                new ProfileInfo(newId, profileName));
                            newPI->host              = wmHost;
                            newPI->port              = port;
                            newPI->INDIWebManagerPort = wmPort;
                            newPI->driverSource       = driverSrc;
                            newPI->scripts            = scripts;
                            newPI->autoConnect        = autoConn;

                            // Local drivers (matched by label)
                            for (const QString &label : driverLabels)
                            {
                                auto drv =
                                    DriverManager::Instance()->findDriverByLabel(label);
                                if (!drv.isNull())
                                    newPI->addDriver(drv->getType(), label);
                                else
                                    qCDebug(KSTARS_EKOS)
                                            << "Web Manager sync: label" << label
                                            << "not found locally for profile"
                                            << profileName << "— skipping";
                            }

                            // Remote drivers: comma-separated "device@host:port" specs
                            if (!remoteDrivers.isEmpty())
                                newPI->remotedrivers = remoteDrivers;

                            KStarsData::Instance()->userdb()->SaveProfile(newPI);
                            appendLogText(
                                i18n("Imported profile '%1' from INDI Web Manager.",
                                     profileName));
                            *anyAdded = true;
                        }
                        else
                        {
                            qCWarning(KSTARS_EKOS)
                                    << "Web Manager sync: failed to create profile" << profileName;
                        }

                        // Reload the profile combo once every import attempt is done.
                        if (--(*remaining) == 0 && *anyAdded)
                            loadProfiles();
                    }); // remoteReply finished
                }); // labelsReply finished
            }); // infoReply finished
        } // for each profile name
    }); // listReply finished
}

int Manager::addModuleTab(Manager::EkosModule module, QWidget *tab, const QIcon &icon)
{
    int index = 0;
    switch(module)
    {
        case EkosModule::Observatory:
            index += guideProcess ? 1 : 0; /* FALLTHRU */
        case EkosModule::Guide:
            index += alignProcess ? 1 : 0; /* FALLTHRU */
        case EkosModule::Align:
            index += mountProcess ? 1 : 0; /* FALLTHRU */
        case EkosModule::Mount:
            index += focusProcess ? 1 : 0; /* FALLTHRU */
        case EkosModule::Focus:
            index += captureProcess ? 1 : 0; /* FALLTHRU */
        case EkosModule::Capture:
            index += analyzeProcess ? 1 : 0; /* FALLTHRU */
        case EkosModule::Analyze:
            index += schedulerProcess ? 1 : 0; /* FALLTHRU */
        case EkosModule::Scheduler:
            index += 1; /* FALLTHRU */
        case EkosModule::Setup:
            // do nothing
            break;
        default:
            index = toolsWidget->count();
            break;
    }

    toolsWidget->insertTab(index, tab, icon, "");
    return index;
}

void Manager::loadDrivers()
{
    for (auto &dv : DriverManager::Instance()->getDrivers())
    {
        if (dv->getDriverSource() != HOST_SOURCE)
            driversList[dv->getLabel()] = dv;
    }
}

void Manager::reset()
{
    qCDebug(KSTARS_EKOS) << "Resetting Ekos Manager...";

    ProfileSettings::release();
    // 2025-06-29 <sterne-jaeger@openfuture.de>: Do not release the optical train manager, since the
    // scheduler has already registered for its updates
    // OpticalTrainManager::release();
    OpticalTrainSettings::release();
    RotatorUtils::release();

    m_DriverDevicesCount = 0;
    m_syncedDevices.clear();
    m_ProfileManagedDevices.clear();

    capturePreview->shareCaptureModule(nullptr);
    capturePreview->shareMountModule(nullptr);
    capturePreview->shareSchedulerModuleState(nullptr);
    removeTabs();

    captureProcess.reset();
    focusProcess.reset();
    guideProcess.reset();
    alignProcess.reset();
    mountProcess.reset();
    observatoryProcess.reset();

    for (auto &oneManger : m_FilterManagers)
        oneManger.reset();
    m_FilterManagers.clear();

    for (auto &oneController : m_RotatorControllers)
        oneController.reset();
    m_RotatorControllers.clear();

    DarkLibrary::Release();
    m_PortSelector.reset();
    m_PortSelectorTimer.stop();

    Ekos::CommunicationStatus previousStatus;

    previousStatus = m_settleStatus;
    m_settleStatus = Ekos::Idle;
    if (previousStatus != m_settleStatus)
        Q_EMIT settleStatusChanged(m_settleStatus);

    previousStatus = m_ekosStatus;
    m_ekosStatus   = Ekos::Idle;
    if (previousStatus != m_ekosStatus)
        Q_EMIT ekosStatusChanged(m_ekosStatus);

    previousStatus = m_indiStatus;
    m_indiStatus = Ekos::Idle;
    if (previousStatus != m_indiStatus)
        Q_EMIT indiStatusChanged(m_indiStatus);

    connectB->setEnabled(false);
    disconnectB->setEnabled(false);
    extensionB->setEnabled(false);
    extensionCombo->setEnabled(false);
    //controlPanelB->setEnabled(false);
    processINDIB->setEnabled(true);

    mountGroup->setEnabled(false);
    capturePreview->setEnabled(false);
    capturePreview->reset();
    mountStatus->setStatus(i18n("Idle"), Qt::gray);
    mountStatus->setStyleSheet(QString());
    focusProgressWidget->reset();
    guideManager->reset();

    m_isStarted = false;

    processINDIB->setIcon(QIcon::fromTheme("media-playback-start"));
    processINDIB->setToolTip(i18n("Start"));
}

void Manager::processINDI()
{
    if (m_isStarted == false)
        start();
    else
        stop();
}

void Manager::stop()
{
    cleanDevices();
    m_PortSelector.reset();
    m_PortSelectorTimer.stop();
    m_CountdownTimer.stop();
    portSelectorB->setEnabled(false);

    profileGroup->setEnabled(true);

    setWindowTitle(i18nc("@title:window", "Star Studio"));

    // Clear extensions list ready for rediscovery if start is called again
    extensionCombo->clear();
    m_extensions.found->clear();
    groupBox_4->setHidden(true);
}

void Manager::start()
{
    if (analyzeProcess && Options::analyzeRestartWithEkos())
        analyzeProcess->restart();

    // Don't start if it is already started before
    if (m_ekosStatus == Ekos::Pending || m_ekosStatus == Ekos::Success)
    {
        qCWarning(KSTARS_EKOS) << "Ekos Manager start called but current Ekos Status is" << m_ekosStatus << "Ignoring request.";
        return;
    }

    managedDrivers.clear();

    // Set clock to realtime mode
    if (!Options::dontSyncToRealTime())
        KStarsData::Instance()->clock()->setRealTime(true);

    // Reset Ekos Manager
    reset();

    // Get Current Profile
    getCurrentProfile(m_CurrentProfile);
    m_LocalMode      = m_CurrentProfile->isLocal();

    ProfileSettings::Instance()->setProfile(m_CurrentProfile);

    // Load profile location if one exists
    updateProfileLocation(m_CurrentProfile);

    bool haveCamera = false;

    // If external guide is specified in the profile, set the
    // corresponding options
    if (m_CurrentProfile->guidertype == Ekos::Guide::GUIDE_PHD2)
    {
        Options::setPHD2Host(m_CurrentProfile->guiderhost);
        Options::setPHD2Port(m_CurrentProfile->guiderport);
    }
    else if (m_CurrentProfile->guidertype == Ekos::Guide::GUIDE_LINGUIDER)
    {
        Options::setLinGuiderHost(m_CurrentProfile->guiderhost);
        Options::setLinGuiderPort(m_CurrentProfile->guiderport);
    }

    // Parse script, if any
    QJsonParseError jsonError;
    QJsonArray profileScripts;
    QJsonDocument doc = QJsonDocument::fromJson(m_CurrentProfile->scripts, &jsonError);

    if (jsonError.error == QJsonParseError::NoError)
        profileScripts = doc.array();

    ekosLiveClient->message()->setPendingPropertiesEnabled(true);

    // For locally running INDI server
    if (m_LocalMode)
    {
        for (auto it = m_CurrentProfile->drivers.constBegin(); it != m_CurrentProfile->drivers.constEnd(); ++it)
        {
            for (const QString &driver : it.value())
            {
                auto drv = driversList.value(driver);
                if (!drv.isNull())
                {
                    bool isDuplicate = false;
                    for (auto &existingDriver : managedDrivers)
                    {
                        if (checkUniqueBinaryDriver(existingDriver, drv))
                        {
                            isDuplicate = true;
                            break;
                        }
                    }

                    if (isDuplicate)
                        continue;

                    if (it.key() == KSTARS_CCD)
                        haveCamera = true;
                    managedDrivers.append(drv->clone());
                }
            }
        }
        Options::setGuiderType(m_CurrentProfile->guidertype);

        // Add remote drivers if we have any
        if (m_CurrentProfile->remotedrivers.isEmpty() == false && m_CurrentProfile->remotedrivers.contains("@"))
        {
            for (auto remoteDriver : m_CurrentProfile->remotedrivers.split(","))
            {
                QString name, label, host("localhost"), port("7624"), hostport(host + ':' + port);

                // Possible configurations:
                // - device
                // - device@host
                // - device@host:port
                // - @host
                // - @host:port

                {
                    QStringList device_location = remoteDriver.split('@');

                    // device or device@host:port
                    if (device_location.length() > 0)
                        name = device_location[0];

                    // device@host:port or @host:port
                    if (device_location.length() > 1)
                        hostport = device_location[1];
                }

                {
                    QStringList location = hostport.split(':');

                    // host or host:port
                    if (location.length() > 0)
                        host = location[0];

                    // host:port
                    if (location.length() > 1)
                        port = location[1];
                }

                QSharedPointer<DriverInfo> dv(new DriverInfo(name));
                dv->setRemoteHost(host);
                dv->setRemotePort(port);

                label = name;
                // Remove extra quotes
                label.remove("\"");
                dv->setLabel(label);
                dv->setUniqueLabel(label);
                managedDrivers.append(dv);
            }
        }


        if (haveCamera == false && m_CurrentProfile->remotedrivers.isEmpty())
        {
            KSNotification::error(i18n("Ekos requires at least one Camera to operate."));
            managedDrivers.clear();
            m_ekosStatus = Ekos::Error;
            Q_EMIT ekosStatusChanged(m_ekosStatus);
            return;
        }

        m_DriverDevicesCount = managedDrivers.count();
    }
    else
    {
        QSharedPointer<DriverInfo> remote_indi(new DriverInfo(QString("Ekos Remote Host")));

        remote_indi->setHostParameters(m_CurrentProfile->host, m_CurrentProfile->port);

        remote_indi->setDriverSource(GENERATED_SOURCE);

        managedDrivers.append(remote_indi);

        haveCamera = m_CurrentProfile->drivers.contains(KSTARS_CCD);

        Options::setGuiderType(m_CurrentProfile->guidertype);

        if (m_CurrentProfile->drivers.empty() == false && haveCamera == false && m_CurrentProfile->remotedrivers.isEmpty())
        {
            KSNotification::error(i18n("Ekos requires at least one Camera to operate."));
            m_DriverDevicesCount = 0;
            m_ekosStatus = Ekos::Error;
            Q_EMIT ekosStatusChanged(m_ekosStatus);
            return;
        }

        m_DriverDevicesCount = m_CurrentProfile->count();
    }


    // Prioritize profile script drivers over other drivers
    QList<QSharedPointer<DriverInfo >> sortedList;
    for (const auto &oneRule : std::as_const(profileScripts))
    {
        auto driver = oneRule.toObject()["Driver"].toString();
        auto matchingDriver = std::find_if(managedDrivers.begin(), managedDrivers.end(), [oneRule, driver](const auto & oneDriver)
        {
            // Account for both local and remote drivers
            return oneDriver->getLabel() == driver || (driver.startsWith("@") && !oneDriver->getRemoteHost().isEmpty());
        });

        if (matchingDriver != managedDrivers.end())
        {
            (*matchingDriver)->setStartupShutdownRule(oneRule.toObject());
            sortedList.append(*matchingDriver);
        }
    }

    // If we have any profile scripts drivers, let's re-sort managed drivers
    // so that profile script drivers
    if (!sortedList.isEmpty())
    {
        for (auto &oneDriver : managedDrivers)
        {
            if (sortedList.contains(oneDriver) == false)
                sortedList.append(oneDriver);
        }

        managedDrivers = sortedList;
    }

    connect(DriverManager::Instance(), &DriverManager::serverStarted, this,
            &Manager::setServerStarted, Qt::UniqueConnection);
    connect(DriverManager::Instance(), &DriverManager::serverFailed, this,
            &Manager::setServerFailed, Qt::UniqueConnection);
    connect(DriverManager::Instance(), &DriverManager::clientStarted, this,
            &Manager::setClientStarted, Qt::UniqueConnection);
    connect(DriverManager::Instance(), &DriverManager::clientFailed, this,
            &Manager::setClientFailed, Qt::UniqueConnection);
    connect(DriverManager::Instance(), &DriverManager::clientTerminated, this,
            &Manager::setClientTerminated, Qt::UniqueConnection);

    connect(INDIListener::Instance(), &INDIListener::newDevice, this, &Ekos::Manager::processNewDevice);
    connect(INDIListener::Instance(), &INDIListener::deviceRemoved, this, &Ekos::Manager::removeDevice, Qt::DirectConnection);


#ifdef Q_OS_MACOS
    if (m_LocalMode || m_CurrentProfile->host == "localhost")
    {
        if (isRunning("PTPCamera"))
        {
            if (KMessageBox::Continue == KMessageBox::warningContinueCancel(nullptr,
                    i18n("Ekos detected that PTP Camera is running and may prevent a Canon or Nikon camera from connecting to Ekos. Do you want to quit PTP Camera now?"),
                    i18n("PTP Camera")))
            {
                //TODO is there a better way to do this.
                QProcess p;
                p.start("killall PTPCamera");
                p.waitForFinished();
            }
        }
    }
#endif
    if (m_LocalMode)
    {
        auto executeStartINDIServices = [this]()
        {
            appendLogText(i18n("Starting INDI services..."));

            m_ekosStatus = Ekos::Pending;
            Q_EMIT ekosStatusChanged(m_ekosStatus);

            DriverManager::Instance()->startDevices(managedDrivers);
        };

        // If INDI server is already running, let's see if we need to shut it down first
        if (isRunning("indiserver"))
        {
            connect(KSMessageBox::Instance(), &KSMessageBox::accepted, this, [this, executeStartINDIServices]()
            {
                KSMessageBox::Instance()->disconnect(this);
                DriverManager::Instance()->stopAllDevices();
                //TODO is there a better way to do this.
                QProcess p;
                const QString program = "pkill";
                QStringList arguments;
                arguments << "indiserver";
                p.start(program, arguments);
                p.waitForFinished();

                QTimer::singleShot(1000, this, executeStartINDIServices);
            });
            connect(KSMessageBox::Instance(), &KSMessageBox::rejected, this, [this, executeStartINDIServices]()
            {
                KSMessageBox::Instance()->disconnect(this);
                executeStartINDIServices();
            });

            KSMessageBox::Instance()->questionYesNo(i18n("Ekos detected an instance of INDI server running. Do you wish to "
                                                         "shut down the existing instance before starting a new one?"),
                                                    i18n("INDI Server"), 5);
        }
        else
            executeStartINDIServices();

    }
    else
    {
        auto runConnection = [this]()
        {
            // If it got cancelled by the user, return immediately.
            if (m_ekosStatus != Ekos::Pending)
                return;

            appendLogText(
                i18n("Connecting to remote INDI server at %1 on port %2 ...", m_CurrentProfile->host,
                     QString::number(m_CurrentProfile->port)));

            DriverManager::Instance()->connectRemoteHost(managedDrivers.first());
        };

        auto runProfile = [this, runConnection]()
        {
            // If it got cancelled by the user, return immediately.
            if (m_ekosStatus != Ekos::Pending)
                return;

            INDI::WebManager::syncCustomDrivers(m_CurrentProfile);
            INDI::WebManager::checkVersion(m_CurrentProfile);

            if (INDI::WebManager::areDriversRunning(m_CurrentProfile) == false)
            {
                INDI::WebManager::stopProfile(m_CurrentProfile);

                if (INDI::WebManager::startProfile(m_CurrentProfile) == false)
                {
                    appendLogText(i18n("Failed to start profile on remote INDI Web Manager."));
                    return;
                }

                appendLogText(i18n("Starting profile on remote INDI Web Manager..."));
                m_RemoteManagerStart = true;
            }

            runConnection();
        };

        m_ekosStatus = Ekos::Pending;
        Q_EMIT ekosStatusChanged(m_ekosStatus);

        // If we need to use INDI Web Manager
        if (m_CurrentProfile->INDIWebManagerPort > 0)
        {
            appendLogText(i18n("Establishing communication with remote INDI Web Manager..."));
            m_RemoteManagerStart = false;
            QFutureWatcher<bool> *watcher = new QFutureWatcher<bool>();
            connect(watcher, &QFutureWatcher<bool>::finished, this, [this, runConnection, runProfile, watcher]()
            {
                watcher->deleteLater();

                // If it got cancelled by the user, return immediately.
                if (m_ekosStatus != Ekos::Pending)
                    return;

                // If web manager is online, try to run the profile in it
                if (watcher->result())
                {
                    runProfile();
                }
                // If web manager was explicitly configured but is not online, fail instead of bypassing it
                else
                {
                    auto message = i18n("Error: INDI Web Manager is not online at %1:%2", m_CurrentProfile->host,
                                        QString::number(m_CurrentProfile->INDIWebManagerPort));
                    appendLogText(message);
                    KSNotification::event(QLatin1String("IndiServerMessage"), message, KSNotification::General, KSNotification::Alert);
                    m_ekosStatus = Ekos::Error;
                    Q_EMIT ekosStatusChanged(m_ekosStatus);
                }

            });

            QFuture<bool> result = INDI::AsyncWebManager::isOnline(m_CurrentProfile);
            watcher->setFuture(result);
        }
        else
        {
            runConnection();
        }
    }

    // Search for extensions
    if (m_extensions.discover())
    {
        for (auto extension : m_extensions.found->keys())
        {
            extensions::extDetails m_ext = m_extensions.found->value(extension);
            extensionCombo->addItem(m_ext.icon, extension);
        }
    }
    if (extensionCombo->count() > 0)
    {
        groupBox_4->setHidden(false);
    }
}

void Manager::setClientStarted(const QString &host, int port)
{
    if (managedDrivers.size() > 0)
    {
        if (m_LocalMode)
        {
            if (m_CurrentProfile->autoConnect)
                appendLogText(i18n("INDI services started on port %1.", QString::number(port)));
            else
                appendLogText(
                    i18n("INDI services started on port %1. Please connect devices.", QString::number(port)));
        }
        else
        {
            appendLogText(
                i18n("INDI services started. Connection to remote INDI server %1:%2 is successful. Waiting for devices...", host,
                     QString::number(port)));
        }
    }

    auto maxTimeout = MAX_LOCAL_INDI_TIMEOUT;

    // Parse script, if any
    QJsonParseError jsonError;
    QJsonArray profileScripts;
    QJsonDocument doc = QJsonDocument::fromJson(m_CurrentProfile->scripts, &jsonError);

    // If we have any rules that delay startup of drivers, we need to take that into account
    // otherwise Ekos would prematurely declare that drivers failed to connect.
    if (jsonError.error == QJsonParseError::NoError)
    {
        profileScripts = doc.array();
        for (const auto &oneRule : std::as_const(profileScripts))
        {
            const auto &oneRuleObj = oneRule.toObject();
            auto totalDelay = (oneRuleObj["PreDelay"].toDouble(0) + oneRuleObj["PostDelay"].toDouble(0)) * 1000;
            if (totalDelay >= maxTimeout)
                maxTimeout = totalDelay + MAX_LOCAL_INDI_TIMEOUT;
        }
    }

    QTimer::singleShot(maxTimeout, this, &Ekos::Manager::checkINDITimeout);
}

void Manager::setClientFailed(const QString &host, int port, const QString &errorMessage)
{
    if (m_LocalMode)
        appendLogText(i18n("Failed to connect to local INDI server %1:%2", host, QString::number(port)));
    else
        appendLogText(i18n("Failed to connect to remote INDI server %1:%2", host, QString::number(port)));

    //INDIListener::Instance()->disconnect(this);
    //    qDeleteAll(managedDrivers);
    //    managedDrivers.clear();
    m_ekosStatus = Ekos::Error;
    Q_EMIT ekosStatusChanged(m_ekosStatus);
    KSNotification::error(errorMessage, i18n("Error"), 15);
}

void Manager::setClientTerminated(const QString &host, int port, const QString &errorMessage)
{
    if (m_LocalMode)
        appendLogText(i18n("Lost connection to local INDI server %1:%2", host, QString::number(port)));
    else
        appendLogText(i18n("Lost connection to remote INDI server %1:%2", host, QString::number(port)));

    //INDIListener::Instance()->disconnect(this);
    //    qDeleteAll(managedDrivers);
    //    managedDrivers.clear();
    m_ekosStatus = Ekos::Error;
    Q_EMIT ekosStatusChanged(m_ekosStatus);
    KSNotification::error(errorMessage, i18n("Error"), 15);
}

void Manager::setServerStarted(const QString &host, int port)
{
    Q_UNUSED(host)
    Q_UNUSED(port)
}

void Manager::setServerFailed(const QString &host, int port, const QString &message)
{
    Q_UNUSED(host)
    Q_UNUSED(port)
    managedDrivers.clear();
    m_ekosStatus = Ekos::Error;
    Q_EMIT ekosStatusChanged(m_ekosStatus);
    KSNotification::error(message, i18n("Error"), 15);
}

//void Manager::setServerTerminated(const QString &host, int port, const QString &message)
//{
//    if ((m_LocalMode && managedDrivers.first()->getPort() == port) ||
//            (currentProfile->host == host && currentProfile->port == port))
//    {
//        cleanDevices(false);
//        if (indiHubAgent)
//            indiHubAgent->terminate();
//    }

//    INDIListener::Instance()->disconnect(this);
//    qDeleteAll(managedDrivers);
//    managedDrivers.clear();
//    m_ekosStatus = Ekos::Error;
//    emit ekosStatusChanged(m_ekosStatus);
//    KSNotification::error(message, i18n("Error"), 15);
//}

void Manager::checkINDITimeout()
{
    // Don't check anything unless we're still pending
    if (m_ekosStatus != Ekos::Pending)
    {
        // All devices are connected already, nothing to do.
        if (m_indiStatus != Ekos::Pending || m_CurrentProfile->portSelector || m_CurrentProfile->autoConnect == false)
            return;

        QStringList disconnectedDevices;
        for (auto &oneDevice : INDIListener::devices())
        {
            if (oneDevice->isConnected() == false)
                disconnectedDevices << oneDevice->getDeviceName();
        }

        // If all devices are connected, nothing to report
        if (disconnectedDevices.isEmpty())
            return;

        QString message;

        if (disconnectedDevices.count() == 1)
            message = i18n("Failed to connect to %1. Please ensure device is connected and powered on.", disconnectedDevices.first());
        else
            message = i18n("Failed to connect to \n%1\nPlease ensure each device is connected and powered on.",
                           disconnectedDevices.join("\n"));

        appendLogText(message);
        KSNotification::event(QLatin1String("IndiServerMessage"), message, KSNotification::General, KSNotification::Warn);
        updateStarStudioDevicePanel();
        return;
    }


    if (m_DriverDevicesCount <= 0)
    {
        m_ekosStatus = Ekos::Success;
        Q_EMIT ekosStatusChanged(m_ekosStatus);
        return;
    }

    if (m_LocalMode)
    {
        QStringList remainingDevices;
        for (auto &drv : managedDrivers)
        {
            if (drv->getDevices().count() == 0)
                remainingDevices << QString("+ %1").arg(
                                     drv->getUniqueLabel().isEmpty() == false ? drv->getUniqueLabel() : drv->getName());
        }

        if (remainingDevices.count() == 1)
        {
            QString message = i18n("Unable to establish:\n%1\nPlease ensure the device is connected and powered on.",
                                   remainingDevices.at(0));
            appendLogText(message);
            KSNotification::event(QLatin1String("IndiServerMessage"), message, KSNotification::General, KSNotification::Warn);
            KNotification::beep(i18n("Ekos startup error"));
            updateStarStudioDevicePanel();
        }
        else
        {
            QString message = i18n("Unable to establish the following devices:\n%1\nPlease ensure each device is connected "
                                   "and powered on.", remainingDevices.join("\n"));
            appendLogText(message);
            KSNotification::event(QLatin1String("IndiServerMessage"), message, KSNotification::General, KSNotification::Warn);
            KNotification::beep(i18n("Ekos startup error"));
            updateStarStudioDevicePanel();
        }
    }
    else
    {
        QStringList remainingDevices;

        for (auto &drivers : m_CurrentProfile->drivers)
        {
            for (auto &driver : drivers)
            {
                bool driverFound = false;

                for (auto &device : INDIListener::devices())
                {
                    if (device->getBaseDevice().getDriverName() == driver)
                    {
                        driverFound = true;
                        break;
                    }
                }

                if (driverFound == false)
                    remainingDevices << QString("+ %1").arg(driver);
            }
        }

        if (remainingDevices.count() == 1)
        {
            QString message = i18n("Unable to remotely establish:\n%1\nPlease ensure the device is connected and powered on.",
                                   remainingDevices.at(0));
            appendLogText(message);
            KSNotification::event(QLatin1String("IndiServerMessage"), message, KSNotification::General, KSNotification::Warn);
            KNotification::beep(i18n("Ekos startup error"));
            updateStarStudioDevicePanel();
        }
        else
        {
            QString message = i18n("Unable to remotely establish the following devices:\n%1\nPlease ensure each device is connected "
                                   "and powered on.", remainingDevices.join("\n"));
            appendLogText(message);
            KSNotification::event(QLatin1String("IndiServerMessage"), message, KSNotification::General, KSNotification::Warn);
            KNotification::beep(i18n("Ekos startup error"));
            updateStarStudioDevicePanel();
        }
    }

    m_ekosStatus = Ekos::Error;
    updateStarStudioDevicePanel();
}

bool Manager::isINDIReady()
{
    // Check if already connected
    int nConnected = 0;

    Ekos::CommunicationStatus previousStatus = m_indiStatus;

    auto devices = INDIListener::devices();
    for (auto &device : devices)
    {
        // Make sure we're not only connected, but also ready (i.e. all properties have already been defined).
        if (device->isConnected() && device->isReady())
            nConnected++;
    }
    if (devices.count() == nConnected)
    {
        m_indiStatus = Ekos::Success;
        Q_EMIT indiStatusChanged(m_indiStatus);
        return true;
    }

    m_indiStatus = Ekos::Pending;
    if (previousStatus != m_indiStatus)
        Q_EMIT indiStatusChanged(m_indiStatus);

    return false;
}

void Manager::connectDevices()
{
    if (isINDIReady())
        return;

    auto devices = INDIListener::devices();

    for (auto &device : devices)
    {
        qCDebug(KSTARS_EKOS) << "Connecting " << device->getDeviceName();
        device->Connect();
    }

    connectB->setEnabled(false);
    disconnectB->setEnabled(true);
    extensionCombo->setEnabled(true);
    if (extensionCombo->currentText() != "")
        extensionB->setEnabled(true);

    appendLogText(i18n("Connecting INDI devices..."));
}

void Manager::disconnectDevices()
{
    for (auto &device : INDIListener::devices())
    {
        // Only disconnect devices that were started by this profile
        if (m_ProfileManagedDevices.contains(device->getDeviceName()))
        {
            qCDebug(KSTARS_EKOS) << "Disconnecting " << device->getDeviceName();
            device->Disconnect();
        }
        else
        {
            qCDebug(KSTARS_EKOS) << "Skipping disconnect for non-managed device: " << device->getDeviceName();
        }
    }

    appendLogText(i18n("Disconnecting INDI devices..."));
}

void Manager::cleanDevices(bool stopDrivers)
{
    if (m_ekosStatus == Ekos::Idle)
        return;

    if (mountModule())
        mountModule()->stopTimers();

    ekosLiveClient->message()->setPendingPropertiesEnabled(false);

    INDIListener::Instance()->disconnect(this);
    DriverManager::Instance()->disconnect(this);

    if (managedDrivers.isEmpty() == false)
    {
        if (m_LocalMode)
        {
            if (stopDrivers)
                DriverManager::Instance()->stopDevices(managedDrivers);
        }
        else
        {
            if (stopDrivers)
            {
                DriverManager::Instance()->disconnectRemoteHost(managedDrivers.first());

                if (m_RemoteManagerStart && m_CurrentProfile->INDIWebManagerPort != -1)
                    INDI::WebManager::stopProfile(m_CurrentProfile);
            }
            m_RemoteManagerStart = false;
        }
    }

    reset();

    profileGroup->setEnabled(true);

    appendLogText(i18n("INDI services stopped."));
}

void Manager::processNewDevice(const QSharedPointer<ISD::GenericDevice> &device)
{
    qCInfo(KSTARS_EKOS) << "Ekos received a new device: " << device->getDeviceName();

    // Track this device as managed by the current profile
    m_ProfileManagedDevices.insert(device->getDeviceName());

    Ekos::CommunicationStatus previousStatus = m_indiStatus;

    //    for(auto &oneDevice : INDIListener::devices())
    //    {
    //        if (oneDevice->getDeviceName() == device->getDeviceName())
    //        {
    //            qCWarning(KSTARS_EKOS) << "Found duplicate device, ignoring...";
    //            return;
    //        }
    //    }

    // Always reset INDI Connection status if we receive a new device
    m_indiStatus = Ekos::Idle;
    if (previousStatus != m_indiStatus)
        Q_EMIT indiStatusChanged(m_indiStatus);

    m_DriverDevicesCount--;

    connect(device.get(), &ISD::GenericDevice::ready, this, &Ekos::Manager::setDeviceReady, Qt::UniqueConnection);
    connect(device.get(), &ISD::GenericDevice::newMount, this, &Ekos::Manager::addMount, Qt::UniqueConnection);
    connect(device.get(), &ISD::GenericDevice::newCamera, this, &Ekos::Manager::addCamera, Qt::UniqueConnection);
    connect(device.get(), &ISD::GenericDevice::newGuider, this, &Ekos::Manager::addGuider, Qt::UniqueConnection);
    connect(device.get(), &ISD::GenericDevice::newFilterWheel, this, &Ekos::Manager::addFilterWheel, Qt::UniqueConnection);
    connect(device.get(), &ISD::GenericDevice::newFocuser, this, &Ekos::Manager::addFocuser, Qt::UniqueConnection);
    connect(device.get(), &ISD::GenericDevice::newDome, this, &Ekos::Manager::addDome, Qt::UniqueConnection);
    connect(device.get(), &ISD::GenericDevice::newRotator, this, &Ekos::Manager::addRotator, Qt::UniqueConnection);
    connect(device.get(), &ISD::GenericDevice::newPAC, this, &Ekos::Manager::addPAC, Qt::UniqueConnection);
    connect(device.get(), &ISD::GenericDevice::newWeather, this, &Ekos::Manager::addWeather, Qt::UniqueConnection);
    connect(device.get(), &ISD::GenericDevice::newDustCap, this, &Ekos::Manager::addDustCap, Qt::UniqueConnection);
    connect(device.get(), &ISD::GenericDevice::newLightBox, this, &Ekos::Manager::addLightBox, Qt::UniqueConnection);
    connect(device.get(), &ISD::GenericDevice::newGPS, this, &Ekos::Manager::addGPS, Qt::UniqueConnection);

    connect(device.get(), &ISD::GenericDevice::Connected, this, &Ekos::Manager::deviceConnected, Qt::UniqueConnection);
    connect(device.get(), &ISD::GenericDevice::Disconnected, this, &Ekos::Manager::deviceDisconnected, Qt::UniqueConnection);
    connect(device.get(), &ISD::GenericDevice::propertyDefined, this, &Ekos::Manager::processNewProperty, Qt::UniqueConnection);
    connect(device.get(), &ISD::GenericDevice::propertyDeleted, this, &Ekos::Manager::processDeleteProperty,
            Qt::UniqueConnection);
    connect(device.get(), &ISD::GenericDevice::propertyUpdated, this, &Ekos::Manager::processUpdateProperty,
            Qt::UniqueConnection);
    connect(device.get(), &ISD::GenericDevice::messageUpdated, this, &Ekos::Manager::processMessage, Qt::UniqueConnection);

    updateStarStudioDevicePanel();

    if (m_DriverDevicesCount <= 0)
    {
        m_ekosStatus = Ekos::Success;
        Q_EMIT ekosStatusChanged(m_ekosStatus);

        connectB->setEnabled(true);
        disconnectB->setEnabled(false);
        extensionCombo->setEnabled(false);
        extensionB->setEnabled(false);

        if (m_LocalMode == false && m_DriverDevicesCount == 0)
        {
            if (m_CurrentProfile->autoConnect)
            {
                connectB->setEnabled(false);
                disconnectB->setEnabled(true);
                appendLogText(i18n("Remote devices established."));
            }
            else
                appendLogText(i18n("Remote devices established. Please connect devices."));
        }
    }

    updateStarStudioDevicePanel();
}

void Manager::deviceConnected()
{
    connectB->setEnabled(false);
    disconnectB->setEnabled(true);
    processINDIB->setEnabled(false);
    extensionCombo->setEnabled(true);
    if (extensionCombo->currentText() != "")
        extensionB->setEnabled(true);

    auto device = qobject_cast<ISD::GenericDevice *>(sender());

    if (Options::verboseLogging())
    {
        qCInfo(KSTARS_EKOS) << device->getDeviceName()
                            << "Version:" << device->getDriverVersion()
                            << "Interface:" << device->getDriverInterface()
                            << "is connected.";
    }

    if (Options::neverLoadConfig() == false && device && device->wasConfigLoaded() == false)
    {
        INDIConfig tConfig = Options::loadConfigOnConnection() ? LOAD_LAST_CONFIG : LOAD_DEFAULT_CONFIG;

        for (auto &oneDevice : INDIListener::devices())
        {
            if (oneDevice == device)
            {
                connect(device, &ISD::GenericDevice::propertyUpdated, this, &Ekos::Manager::watchDebugProperty, Qt::UniqueConnection);

                auto configProp = device->getBaseDevice().getSwitch("CONFIG_PROCESS");
                if (configProp && configProp.getState() == IPS_IDLE)
                    device->setConfig(tConfig);
                break;
            }
        }
    }

    updateStarStudioDevicePanel();
}

void Manager::deviceDisconnected()
{
    ISD::GenericDevice * dev = static_cast<ISD::GenericDevice *>(sender());

    Ekos::CommunicationStatus previousStatus = m_indiStatus;

    if (dev != nullptr)
    {
        if (dev->getState("CONNECTION") == IPS_ALERT)
            m_indiStatus = Ekos::Error;
        else if (dev->getState("CONNECTION") == IPS_BUSY)
            m_indiStatus = Ekos::Pending;
        else
            m_indiStatus = Ekos::Idle;

        if (Options::verboseLogging())
            qCDebug(KSTARS_EKOS) << dev->getDeviceName() << " is disconnected.";

        // In case a device fails to connect, display and log a useful message for the user.
        if (m_indiStatus == Ekos::Error)
        {
            QString message = i18n("%1 failed to connect.\nPlease ensure the device is connected and powered on.",
                                   dev->getDeviceName());
            appendLogText(message);
            KSNotification::event(QLatin1String("IndiServerMessage"), message, KSNotification::General, KSNotification::Warn);
        }
        else if (m_indiStatus == Ekos::Idle)
        {
            QString message = i18n("%1 is disconnected.", dev->getDeviceName());
            appendLogText(message);
        }
    }
    else
        m_indiStatus = Ekos::Idle;

    if (previousStatus != m_indiStatus)
        Q_EMIT indiStatusChanged(m_indiStatus);

    connectB->setEnabled(true);
    disconnectB->setEnabled(false);
    processINDIB->setEnabled(true);
    extensionCombo->setEnabled(false);
    extensionB->setEnabled(false);
    updateStarStudioDevicePanel();
}

void Manager::addMount(ISD::Mount *device)
{
    ekosLiveClient->message()->sendScopes();

    appendLogText(i18n("%1 is online.", device->getDeviceName()));

    Q_EMIT newDevice(device->getDeviceName(), device->getDriverInterface());
}

void Manager::addCamera(ISD::Camera * device)
{
    ekosLiveClient.get()->media()->registerCameras();

    appendLogText(i18n("%1 is online.", device->getDeviceName()));

    Q_EMIT newDevice(device->getDeviceName(), device->getDriverInterface());
}

void Manager::addFilterWheel(ISD::FilterWheel * device)
{
    QString name = device->getDeviceName();
    appendLogText(i18n("%1 filter is online.", name));

    createFilterManager(device);

    Q_EMIT newDevice(name, device->getDriverInterface());
}

void Manager::addFocuser(ISD::Focuser *device)
{
    appendLogText(i18n("%1 focuser is online.", device->getDeviceName()));

    Q_EMIT newDevice(device->getDeviceName(), device->getDriverInterface());
}

void Manager::addRotator(ISD::Rotator *device)
{
    appendLogText(i18n("Rotator %1 is online.", device->getDeviceName()));

    // createRotatorControl(device);

    Q_EMIT newDevice(device->getDeviceName(), device->getDriverInterface());
}

void Manager::addDome(ISD::Dome * device)
{
    appendLogText(i18n("%1 is online.", device->getDeviceName()));

    Q_EMIT newDevice(device->getDeviceName(), device->getDriverInterface());
}

void Manager::addWeather(ISD::Weather * device)
{
    appendLogText(i18n("%1 Weather is online.", device->getDeviceName()));

    Q_EMIT newDevice(device->getDeviceName(), device->getDriverInterface());
}

void Manager::addGPS(ISD::GPS * device)
{
    appendLogText(i18n("%1 GPS is online.", device->getDeviceName()));

    Q_EMIT newDevice(device->getDeviceName(), device->getDriverInterface());
}

void Manager::addPAC(ISD::PAC * device)
{
    appendLogText(i18n("%1 PAC is online.", device->getDeviceName()));

    Q_EMIT newDevice(device->getDeviceName(), device->getDriverInterface());
}

void Manager::addDustCap(ISD::DustCap * device)
{
    OpticalTrainManager::Instance()->syncDevices();

    appendLogText(i18n("%1 Dust cap is online.", device->getDeviceName()));

    Q_EMIT newDevice(device->getDeviceName(), device->getDriverInterface());
}

void Manager::addLightBox(ISD::LightBox * device)
{
    appendLogText(i18n("%1 Light box is online.", device->getDeviceName()));

    Q_EMIT newDevice(device->getDeviceName(), device->getDriverInterface());
}

void Manager::bindDeviceToModules(const QSharedPointer<ISD::GenericDevice> &device)
{
    qCDebug(KSTARS_EKOS) << "Binding device to modules:" << device->getDeviceName();

    // This function ONLY performs device-to-module binding.
    // Module creation is handled separately by createModulesForDevice().
    // It is safe to call multiple times — all setters are idempotent and the
    // downstream "add" functions guard against duplicate entries.

    ////////////////////////////////////////////////////////////////////////////////////////////////////
    /// Cameras
    ////////////////////////////////////////////////////////////////////////////////////////////////////
    auto camera = device->getCamera();
    if (camera && focusProcess)
    {
        if (camera->hasCooler())
        {
            QSharedPointer<ISD::GenericDevice> generic;
            if (INDIListener::findDevice(camera->getDeviceName(), generic))
                focusModule()->addTemperatureSource(generic);
        }
    }

    ////////////////////////////////////////////////////////////////////////////////////////////////////
    /// Mount
    ////////////////////////////////////////////////////////////////////////////////////////////////////
    auto mount = device->getMount();
    if (mount && mountProcess)
    {
        QSharedPointer<ISD::GenericDevice> generic;
        if (INDIListener::findDevice(mount->getDeviceName(), generic))
        {
            mountModule()->addTimeSource(generic);
            mountModule()->addLocationSource(generic);
        }
    }

    ////////////////////////////////////////////////////////////////////////////////////////////////////
    /// Focuser
    ////////////////////////////////////////////////////////////////////////////////////////////////////
    auto focuser = device->getFocuser();
    if (focuser && focusProcess)
    {
        QSharedPointer<ISD::GenericDevice> generic;
        if (INDIListener::findDevice(focuser->getDeviceName(), generic))
            focusModule()->addTemperatureSource(generic);
    }

    ////////////////////////////////////////////////////////////////////////////////////////////////////
    /// Filter Wheel
    ////////////////////////////////////////////////////////////////////////////////////////////////////

    ////////////////////////////////////////////////////////////////////////////////////////////////////
    /// Rotators
    ////////////////////////////////////////////////////////////////////////////////////////////////////

    ////////////////////////////////////////////////////////////////////////////////////////////////////
    /// Domes
    ////////////////////////////////////////////////////////////////////////////////////////////////////
    auto dome = device->getDome();
    if (dome)
    {
        if (captureProcess)
            captureProcess->setDome(dome);
        if (alignProcess)
            alignProcess->setDome(dome);
        if (observatoryProcess)
            observatoryProcess->setDome(dome);
    }

    ////////////////////////////////////////////////////////////////////////////////////////////////////
    /// Weather
    ////////////////////////////////////////////////////////////////////////////////////////////////////
    auto weather = device->getWeather();
    if (weather)
    {
        if (observatoryProcess)
            observatoryProcess->addWeatherSource(weather);

        if (focusProcess)
        {
            QSharedPointer<ISD::GenericDevice> generic;
            if (INDIListener::findDevice(weather->getDeviceName(), generic))
                focusModule()->addTemperatureSource(generic);
        }
    }

    ////////////////////////////////////////////////////////////////////////////////////////////////////
    /// GPS
    ////////////////////////////////////////////////////////////////////////////////////////////////////
    auto gps = device->getGPS();
    if (gps && mountProcess)
    {
        QSharedPointer<ISD::GenericDevice> generic;
        if (INDIListener::findDevice(gps->getDeviceName(), generic))
        {
            mountModule()->addTimeSource(generic);
            mountModule()->addLocationSource(generic);
        }
    }

    ////////////////////////////////////////////////////////////////////////////////////////////////////
    /// PAC (Polar Alignment Corrector)
    ////////////////////////////////////////////////////////////////////////////////////////////////////
    auto pac = device->getPAC();
    if (pac && alignProcess)
        alignProcess->setPAC(pac);
}

void Manager::removeDevice(const QSharedPointer<ISD::GenericDevice> &device)
{
    if (alignProcess)
        alignModule()->removeDevice(device);
    if (captureProcess)
        captureProcess->removeDevice(device);
    if (focusProcess)
        focusModule()->removeDevice(device);
    if (mountProcess)
        mountModule()->removeDevice(device);
    if (guideProcess)
        guideProcess->removeDevice(device);
    if (observatoryProcess)
        observatoryProcess->removeDevice(device);
    if (m_PortSelector)
        m_PortSelector->removeDevice(device->getDeviceName());

    DarkLibrary::Instance()->removeDevice(device);

    // Remove from filter managers
    for (auto &oneManager : m_FilterManagers)
    {
        oneManager->removeDevice(device);
    }

    // Remove from rotator controllers
    for (auto &oneController : m_RotatorControllers)
    {
        oneController->close();
    }

    const QString defaultPrefix = device->getDeviceName() + QLatin1Char('/');
    for (auto it = m_starStudioDeviceDefaultValues.begin(); it != m_starStudioDeviceDefaultValues.end();)
    {
        if (it.key().startsWith(defaultPrefix))
            it = m_starStudioDeviceDefaultValues.erase(it);
        else
            ++it;
    }

    appendLogText(i18n("%1 is offline.", device->getDeviceName()));
    updateStarStudioDevicePanel();


    if (INDIListener::devices().isEmpty())
    {
        cleanDevices();
        removeTabs();
    }
}

void Manager::processDeleteProperty(INDI::Property prop)
{
    ekosLiveClient.get()->message()->processDeleteProperty(prop);
    updateStarStudioDevicePanel();
}

void Manager::processMessage(int id)
{
    auto origin = static_cast<ISD::GenericDevice *>(sender());
    // Shouldn't happen
    if (!origin)
        return;
    QSharedPointer<ISD::GenericDevice> device;
    if (!INDIListener::findDevice(origin->getDeviceName(), device))
        return;

    ekosLiveClient.get()->message()->processMessage(device, id);
    updateStarStudioDevicePanel();
}

void Manager::processUpdateProperty(INDI::Property prop)
{
    ekosLiveClient.get()->message()->processUpdateProperty(prop);
    if (prop.isValid() && !m_starStudioDeviceDefaultValues.contains(starStudioPropertyKey(prop)))
        m_starStudioDeviceDefaultValues.insert(starStudioPropertyKey(prop), starStudioPropertyValueText(prop));

    if (prop.isNameMatch("CONNECTION") ||
            (m_starStudioOpenINDIPanelB != nullptr && m_starStudioOpenINDIPanelB->isChecked()))
        updateStarStudioDevicePanel();

    if (prop.isNameMatch("CCD_INFO") ||
            prop.isNameMatch("GUIDER_INFO") ||
            prop.isNameMatch("CCD_FRAME") ||
            prop.isNameMatch("GUIDER_FRAME"))
    {
        if (focusModule() != nullptr)
            focusModule()->syncCameraInfo(prop.getDeviceName());

        if (guideModule() != nullptr && guideModule()->camera() == prop.getDeviceName())
            guideModule()->syncCameraInfo();

        if (alignModule() != nullptr && alignModule()->camera() == prop.getDeviceName())
            alignModule()->syncCameraInfo();

        return;
    }
}

void Manager::processNewProperty(INDI::Property prop)
{
    QSharedPointer<ISD::GenericDevice> device;
    if (!INDIListener::findDevice(prop.getDeviceName(), device))
        return;

    settleTimer.start();

    ekosLiveClient.get()->message()->processNewProperty(prop);
    if (prop.isValid() && !m_starStudioDeviceDefaultValues.contains(starStudioPropertyKey(prop)))
        m_starStudioDeviceDefaultValues.insert(starStudioPropertyKey(prop), starStudioPropertyValueText(prop));
    updateStarStudioDevicePanel();

    if (prop.isNameMatch("DEVICE_PORT_SCAN") || prop.isNameMatch("CONNECTION_TYPE"))
    {
        if (!m_PortSelector)
        {
            m_PortSelector.reset(new Selector::Dialog(KStars::Instance()));
            connect(m_PortSelector.get(), &Selector::Dialog::accepted, this, &Manager::setPortSelectionComplete);
        }
        m_PortSelectorTimer.start();
        portSelectorB->setEnabled(true);
        m_PortSelector->addDevice(device);
        return;
    }

    // Check if we need to turn on DEBUG for logging purposes
    if (prop.isNameMatch("DEBUG"))
    {
        uint16_t interface = device->getDriverInterface();
        if ( opsLogs->getINDIDebugInterface() & interface )
        {
            // Check if we need to enable debug logging for the INDI drivers.
            auto debugSP = prop.getSwitch();
            debugSP->at(0)->setState(ISS_ON);
            debugSP->at(1)->setState(ISS_OFF);
            device->sendNewProperty(debugSP);
        }
        return;
    }

    // Handle debug levels for logging purposes
    if (prop.isNameMatch("DEBUG_LEVEL"))
    {
        uint16_t interface = device->getDriverInterface();
        // Check if the logging option for the specific device class is on and if the device interface matches it.
        if ( opsLogs->getINDIDebugInterface() & interface )
        {
            // Turn on everything
            auto debugLevel = prop.getSwitch();
            for (auto &it : *debugLevel)
                it.setState(ISS_ON);

            device->sendNewProperty(debugLevel);
        }
        return;
    }

    if (prop.isNameMatch("ASTROMETRY_SOLVER"))
    {
        for (auto &oneDevice : INDIListener::devices())
        {
            if (oneDevice->getDeviceName() == prop.getDeviceName())
            {
                initAlign();
                alignModule()->setAstrometryDevice(oneDevice);
                break;
            }
        }

        // initAlign() may have just created the align module outside the normal
        // setDeviceReady() flow.  Sweep all already-connected devices through
        // bindDeviceToModules() so that PAC, Dome, etc. get properly assigned
        // to the new module.
        for (auto &oneDevice : INDIListener::devices())
        {
            if (oneDevice->isConnected() && oneDevice->isReady())
                bindDeviceToModules(oneDevice);
        }

        return;
    }

    if (focusModule() != nullptr && strstr(prop.getName(), "FOCUS_"))
    {
        focusModule()->checkFocusers();
        return;
    }
}

void Manager::processTabChange()
{
    auto * const currentWidget = toolsWidget->currentWidget();
    auto * const summaryPreview = getSummaryPreview();

    if (m_workspaceSession != nullptr && summaryPreview != nullptr)
    {
        if (const auto previousSource = m_workspaceSession->activeSource();
                previousSource.has_value() &&
                m_workspaceSession->frame(*previousSource) == summaryPreview->imageData())
            m_workspaceSession->captureViewport(*previousSource, summaryPreview);

        if (const auto currentSource = workspaceSourceForWidget(currentWidget); currentSource.has_value())
        {
            m_workspaceSession->activateSource(*currentSource);
            m_workspaceSession->applyTo(*currentSource, summaryPreview);
        }
    }

    if (alignProcess && alignModule() == currentWidget)
    {
        auto alignReady = alignModule()->isEnabled() == false && alignModule()->isParserOK();
        auto captureReady = captureProcess && captureModule()->isEnabled();
        auto mountReady = mountProcess && mountModule()->isEnabled();
        if (alignReady && captureReady && mountReady)
            alignModule()->setEnabled(true);

        alignModule()->checkCamera();
    }
    else if (captureProcess && currentWidget == captureModule())
    {
        captureModule()->process()->checkCamera();
    }
    else if (focusProcess && currentWidget == focusModule())
    {
        focusModule()->checkCameras();
    }
    else if (guideProcess && currentWidget == guideModule())
    {
        guideModule()->checkCamera();
    }

    updateLog();
}

void Manager::updateLog()
{
    QWidget * currentWidget = toolsWidget->currentWidget();

    if (currentWidget == setupTab)
        ekosLogOut->setPlainText(m_LogText.join("\n"));
    else if (currentWidget == alignModule())
        ekosLogOut->setPlainText(alignModule()->getLogText());
    else if (currentWidget == captureModule())
        ekosLogOut->setPlainText(captureModule()->getLogText());
    else if (currentWidget == focusModule())
        ekosLogOut->setPlainText(focusModule()->getLogText());
    else if (currentWidget == guideModule())
        ekosLogOut->setPlainText(guideModule()->getLogText());
    else if (currentWidget == mountModule())
        ekosLogOut->setPlainText(mountModule()->getLogText());
    else if (currentWidget == schedulerModule())
        ekosLogOut->setPlainText(schedulerModule()->moduleState()->getLogText());
    else if (currentWidget == observatoryProcess.get())
        ekosLogOut->setPlainText(observatoryProcess->getLogText());
    else if (currentWidget == analyzeProcess.get())
        ekosLogOut->setPlainText(analyzeProcess->getLogText());

#ifdef Q_OS_MACOS
    repaint(); //This is a band-aid for a bug in QT 5.10.0
#endif
}

void Manager::appendLogText(const QString &text)
{
    m_LogText.insert(0, i18nc("log entry; %1 is the date, %2 is the text", "%1 %2",
                              KStarsData::Instance()->lt().toString("yyyy-MM-ddThh:mm:ss"), text));

    qCInfo(KSTARS_EKOS) << text;

    Q_EMIT newLog(text);

    updateLog();
}

void Manager::clearLog()
{
    QWidget * currentWidget = toolsWidget->currentWidget();

    if (currentWidget == setupTab)
    {
        m_LogText.clear();
        updateLog();
    }
    else if (currentWidget == alignModule())
        alignModule()->clearLog();
    else if (currentWidget == captureModule())
        captureModule()->clearLog();
    else if (currentWidget == focusModule())
        focusModule()->clearLog();
    else if (currentWidget == guideModule())
        guideModule()->clearLog();
    else if (currentWidget == mountModule())
        mountModule()->clearLog();
    else if (currentWidget == schedulerModule())
        schedulerModule()->process()->clearLog();
    else if (currentWidget == observatoryProcess.get())
        observatoryProcess->clearLog();
    else if (currentWidget == analyzeProcess.get())
        analyzeProcess->clearLog();
}

void Manager::initCapture()
{
    if (captureModule() != nullptr)
        return;

    captureProcess.reset(new Capture());

    Q_EMIT newModule("Capture");

    // retrieve the meridian flip state machine from the mount module if the module is already present
    if (mountModule() != nullptr)
        captureModule()->setMeridianFlipState(mountModule()->getMeridianFlipState());

    capturePreview->shareCaptureModule(captureModule());
    int index = addModuleTab(EkosModule::Capture, captureModule(), QIcon(":/icons/ekos_ccd.png"));
    toolsWidget->tabBar()->setTabToolTip(index, i18n("Camera"));
    if (Options::ekosLeftIcons())
    {
        QTransform trans;
        trans.rotate(90);
        QIcon icon  = toolsWidget->tabIcon(index);
        QPixmap pix = icon.pixmap(QSize(48, 48));
        icon        = QIcon(pix.transformed(trans));
        toolsWidget->setTabIcon(index, icon);
    }
    connect(captureModule(), &Ekos::Capture::newLog, this, &Ekos::Manager::updateLog);
    connect(captureModule(), &Ekos::Capture::newLog, this, [this]()
    {
        QJsonObject cStatus =
        {
            {"log", captureModule()->getLogText()}
        };

        ekosLiveClient.get()->message()->updateCaptureStatus(cStatus);
    });
    connect(captureModule(), &Ekos::Capture::newStatus, this, &Ekos::Manager::updateCaptureStatus);
    connect(captureModule(), &Ekos::Capture::newImage, this, &Ekos::Manager::updateCaptureProgress);
    connect(captureModule(), &Ekos::Capture::driverTimedout, this, &Ekos::Manager::restartDriver);
    connect(captureModule(), &Ekos::Capture::newExposureProgress, this, &Ekos::Manager::updateExposureProgress);
    capturePreview->setEnabled(true);

    // display capture status changes
    connect(captureModule(), &Ekos::Capture::newFilterStatus, capturePreview->captureStatusWidget,
            &LedStatusWidget::setFilterState);

    // display target drift
    connect(schedulerModule(), &Ekos::Scheduler::targetDistance,
            captureModule(), &Ekos::Capture::updateTargetDistance,  Qt::UniqueConnection);
    connect(schedulerModule(), &Ekos::Scheduler::targetDistance, this, [this](double distance)
    {
        capturePreview->updateTargetDistance(distance);
    });


    connectModules();
}

void Manager::initAlign()
{
    if (alignModule() != nullptr)
        return;

    alignProcess.reset(new Ekos::Align(m_CurrentProfile));

    Q_EMIT newModule("Align");

    int index = addModuleTab(EkosModule::Align, alignModule(), QIcon(":/icons/ekos_align.png"));
    toolsWidget->tabBar()->setTabToolTip(index, i18n("Align"));
    connect(alignModule(), &Ekos::Align::newLog, this, &Ekos::Manager::updateLog);
    connect(alignModule(), &Ekos::Align::newImage, this, [this](const QSharedPointer<FITSView> &view)
    {
        publishWorkspaceView(WorkspaceSession::Source::Align, view);
    });
    connect(alignModule(), &Ekos::Align::newLog, this, [this]()
    {
        QJsonObject cStatus =
        {
            {"log", alignModule()->getLogText()}
        };

        ekosLiveClient.get()->message()->updateAlignStatus(cStatus);
    });
    connect(alignModule(), &Ekos::Align::newDownloadProgress, this, [this](QString info)
    {
        QJsonObject cStatus =
        {
            {"downloadProgress", info}
        };

        ekosLiveClient.get()->message()->updateAlignStatus(cStatus);
    });
    if (Options::ekosLeftIcons())
    {
        QTransform trans;
        trans.rotate(90);
        QIcon icon  = toolsWidget->tabIcon(index);
        QPixmap pix = icon.pixmap(QSize(48, 48));
        icon        = QIcon(pix.transformed(trans));
        toolsWidget->setTabIcon(index, icon);
    }

    connectModules();
}

void Manager::initFocus()
{
    if (focusModule() != nullptr)
        return;

    focusProcess.reset(new Ekos::FocusModule());

    Q_EMIT newModule("Focus");

    int index    = addModuleTab(EkosModule::Focus, focusModule(), QIcon(":/icons/ekos_focus.png"));

    toolsWidget->tabBar()->setTabToolTip(index, i18n("Focus"));

    // Focus <---> Manager connections (restricted to the main focuser)
    connect(focusModule()->mainFocuser().get(), &Ekos::Focus::newStatus, this, &Ekos::Manager::updateFocusStatus);
    connect(focusModule()->mainFocuser().get(), &Ekos::Focus::newImage, this, [this](const QSharedPointer<FITSView> &view)
    {
        publishWorkspaceView(WorkspaceSession::Source::Focus, view);
    });
    connect(focusModule()->mainFocuser().get(), &Ekos::Focus::newStarPixmap, focusProgressWidget,
            &Ekos::FocusProgressWidget::updateFocusStarPixmap);
    connect(focusModule()->mainFocuser().get(), &Ekos::Focus::newHFR, this, &Ekos::Manager::updateCurrentHFR);
    connect(focusModule()->mainFocuser().get(), &Ekos::Focus::focuserTimedout, this, &Ekos::Manager::restartDriver);
    connect(focusModule(), &Ekos::FocusModule::newLog, this, [this]()
    {
        // update the logging in the client
        updateLog();

        QJsonObject cStatus =
        {
            {"log", focusModule()->getLogText()}
        };

        ekosLiveClient.get()->message()->updateFocusStatus(cStatus);
    });
    connect(focusModule()->mainFocuser().get(), &Ekos::Focus::newFocusAdvisorMessage, this, [this](const QString & message)
    {
        QJsonObject cStatus =
        {
            {"focusAdvisorMessage", message}
        };

        ekosLiveClient.get()->message()->updateFocusStatus(cStatus);
    });
    connect(focusModule()->mainFocuser().get(), &Ekos::Focus::newFocusAdvisorStage, ekosLiveClient.get()->message(),
            [this](int stage)
    {
        QJsonObject cStatus =
        {
            {"focusAdvisorStage", stage}
        };

        ekosLiveClient.get()->message()->updateFocusStatus(cStatus);
    });


    // connect HFR plot widget
    connect(focusModule()->mainFocuser().get(), &Ekos::Focus::initHFRPlot, [this](QString str, double starUnits, bool minimum,
            bool useWeights,
            bool showPosition)
    {
        focusProgressWidget->hfrVPlot->init(str, starUnits, minimum, useWeights, showPosition);
        QJsonObject cStatus =
        {
            {"focusinitHFRPlot", true}
        };

        ekosLiveClient.get()->message()->updateFocusStatus(cStatus);
    });

    // Update title
    connect(focusModule()->mainFocuser().get(), &Ekos::Focus::setTitle, [this](const QString & title, bool plot)
    {
        focusProgressWidget->hfrVPlot->setTitle(title, plot);
        QJsonObject cStatus =
        {
            {"title", title}
        };

        ekosLiveClient.get()->message()->updateFocusStatus(cStatus);
    });
    connect(focusModule()->mainFocuser().get(), &Ekos::Focus::setTitle, focusProgressWidget->hfrVPlot,
            &FocusHFRVPlot::setTitle);
    connect(focusModule()->mainFocuser().get(), &Ekos::Focus::redrawHFRPlot, focusProgressWidget->hfrVPlot,
            &FocusHFRVPlot::redraw);
    connect(focusModule()->mainFocuser().get(), &Ekos::Focus::newHFRPlotPosition, focusProgressWidget->hfrVPlot,
            &FocusHFRVPlot::addPosition);
    connect(focusModule()->mainFocuser().get(), &Ekos::Focus::drawPolynomial, focusProgressWidget->hfrVPlot,
            &FocusHFRVPlot::drawPolynomial);
    connect(focusModule()->mainFocuser().get(), &Ekos::Focus::finalUpdates, focusProgressWidget->hfrVPlot,
            &FocusHFRVPlot::finalUpdates);
    connect(focusModule()->mainFocuser().get(), &Ekos::Focus::minimumFound, focusProgressWidget->hfrVPlot,
            &FocusHFRVPlot::drawMinimum);
    // setup signal/slots for Linear 1 Pass focus algo
    connect(focusModule()->mainFocuser().get(), &Ekos::Focus::drawCurve, focusProgressWidget->hfrVPlot,
            &FocusHFRVPlot::drawCurve);
    connect(focusModule()->mainFocuser().get(), &Ekos::Focus::drawCFZ, focusProgressWidget->hfrVPlot, &FocusHFRVPlot::drawCFZ);

    if (Options::ekosLeftIcons())
    {
        QTransform trans;
        trans.rotate(90);
        QIcon icon  = toolsWidget->tabIcon(index);
        QPixmap pix = icon.pixmap(QSize(48, 48));
        icon        = QIcon(pix.transformed(trans));
        toolsWidget->setTabIcon(index, icon);
    }

    focusProgressWidget->init();
    focusProgressWidget->setEnabled(true);

    for (auto &oneDevice : INDIListener::devices())
    {
        auto prop1  = oneDevice->getProperty("CCD_TEMPERATURE");
        auto prop2  = oneDevice->getProperty("FOCUSER_TEMPERATURE");
        auto prop3  = oneDevice->getProperty("WEATHER_PARAMETERS");
        if (prop1 || prop2 || prop3)
            focusModule()->addTemperatureSource(oneDevice);
    }

    connectModules();
}

void Manager::updateCurrentHFR(double newHFR, int position, bool inAutofocus)
{
    Q_UNUSED(inAutofocus);
    focusProgressWidget->updateCurrentHFR(newHFR);

    QJsonObject cStatus =
    {
        {"hfr", newHFR},
        {"pos", position}
    };

    ekosLiveClient.get()->message()->updateFocusStatus(cStatus);
}

void Manager::updateSigmas(double ra, double de)
{
    guideManager->updateSigmas(ra, de);

    QJsonObject cStatus = { {"rarms", ra}, {"derms", de} };

    ekosLiveClient.get()->message()->updateGuideStatus(cStatus);
}

void Manager::initMount()
{
    if (mountModule() != nullptr)
        return;

    mountProcess.reset(new Ekos::Mount());

    // share the meridian flip state with capture if the module is already present
    if (captureModule() != nullptr)
        captureModule()->setMeridianFlipState(mountModule()->getMeridianFlipState());

    Q_EMIT newModule("Mount");

    int index    = addModuleTab(EkosModule::Mount, mountModule(), QIcon(":/icons/ekos_mount.png"));

    toolsWidget->tabBar()->setTabToolTip(index, i18n("Mount"));
    connect(mountModule(), &Ekos::Mount::newLog, this, &Ekos::Manager::updateLog);
    connect(mountModule(), &Ekos::Mount::newCoords, this, &Ekos::Manager::updateMountCoords);
    connect(mountModule(), &Ekos::Mount::newStatus, this, &Ekos::Manager::updateMountStatus);
    connect(mountModule(), &Ekos::Mount::newTargetName, this, [this](const QString & name)
    {
        setTarget(name);
    });
    connect(mountModule(), &Ekos::Mount::pierSideChanged, this, [&](ISD::Mount::PierSide side)
    {
        ekosLiveClient.get()->message()->updateMountStatus(QJsonObject({{"pierSide", side}}));
    });
    connect(mountModule()->getMeridianFlipState().get(),
            &Ekos::MeridianFlipState::newMountMFStatus, [&](MeridianFlipState::MeridianFlipMountState status)
    {
        ekosLiveClient.get()->message()->updateMountStatus(QJsonObject(
        {
            {"meridianFlipStatus", status},
        }));
    });
    connect(mountModule()->getMeridianFlipState().get(),
            &Ekos::MeridianFlipState::newMeridianFlipMountStatusText, [&](const QString & text)
    {
        // Throttle this down
        ekosLiveClient.get()->message()->updateMountStatus(QJsonObject(
        {
            {"meridianFlipText", text},
        }), mountModule()->getMeridianFlipState()->getMeridianFlipMountState() == MeridianFlipState::MOUNT_FLIP_NONE);
        meridianFlipStatusWidget->setStatus(text);
    });
    connect(mountModule(), &Ekos::Mount::autoParkCountdownUpdated, this, [&](const QString & text)
    {
        ekosLiveClient.get()->message()->updateMountStatus(QJsonObject({{"autoParkCountdown", text}}), true);
    });

    connect(mountModule(), &Ekos::Mount::trainChanged, ekosLiveClient.get()->message(),
            &EkosLive::Message::sendTrainProfiles, Qt::UniqueConnection);

    connect(mountModule(), &Ekos::Mount::slewRateChanged, this, [&](int slewRate)
    {
        QJsonObject status = { { "slewRate", slewRate} };
        ekosLiveClient.get()->message()->updateMountStatus(status);
    });

    if (Options::ekosLeftIcons())
    {
        QTransform trans;
        trans.rotate(90);
        QIcon icon  = toolsWidget->tabIcon(index);
        QPixmap pix = icon.pixmap(QSize(48, 48));
        icon        = QIcon(pix.transformed(trans));
        toolsWidget->setTabIcon(index, icon);
    }

    mountGroup->setEnabled(true);
    capturePreview->shareMountModule(mountModule());

    connectModules();
}

void Manager::initGuide()
{
    if (guideModule() == nullptr)
    {
        guideProcess.reset(new Ekos::Guide());

        Q_EMIT newModule("Guide");
    }

    if (toolsWidget->indexOf(guideModule()) == -1)
    {
        // if (managedDevices.contains(KSTARS_TELESCOPE) && managedDevices.value(KSTARS_TELESCOPE)->isConnected())
        // guideProcess->addMount(managedDevices.value(KSTARS_TELESCOPE));

        int index = addModuleTab(EkosModule::Guide, guideModule(), QIcon(":/icons/ekos_guide.png"));
        toolsWidget->tabBar()->setTabToolTip(index, i18n("Guide"));
        connect(guideModule(), &Ekos::Guide::newLog, this, &Ekos::Manager::updateLog);
        connect(guideModule(), &Ekos::Guide::newImage, this, [this](const QSharedPointer<FITSView> &view)
        {
            publishWorkspaceView(WorkspaceSession::Source::Guide, view);
        });
        connect(guideModule(), &Ekos::Guide::driverTimedout, this, &Ekos::Manager::restartDriver);

        guideManager->setEnabled(true);

        connect(guideModule(), &Ekos::Guide::newStatus, this, &Ekos::Manager::updateGuideStatus);
        connect(guideModule(), &Ekos::Guide::newStarPixmap, guideManager, &Ekos::GuideManager::updateGuideStarPixmap);
        connect(guideModule(), &Ekos::Guide::newAxisSigma, this, &Ekos::Manager::updateSigmas);
        connect(guideModule(), &Ekos::Guide::newAxisDelta, [&](double ra, double de)
        {
            QJsonObject status = { { "drift_ra", ra}, {"drift_de", de} };
            ekosLiveClient.get()->message()->updateGuideStatus(status);
        });
        connect(guideModule(), &Ekos::Guide::newLog, ekosLiveClient.get()->message(),
                [this]()
        {
            QJsonObject cStatus =
            {
                {"log", guideModule()->getLogText()}
            };

            ekosLiveClient.get()->message()->updateGuideStatus(cStatus);
        });

        if (Options::ekosLeftIcons())
        {
            QTransform trans;
            trans.rotate(90);
            QIcon icon  = toolsWidget->tabIcon(index);
            QPixmap pix = icon.pixmap(QSize(48, 48));
            icon        = QIcon(pix.transformed(trans));
            toolsWidget->setTabIcon(index, icon);
        }
        guideManager->init(guideModule());
    }

    connectModules();
}

void Manager::initObservatory()
{
    if (observatoryProcess.get() == nullptr)
    {
        // Initialize the Observatory Module
        observatoryProcess.reset(new Ekos::Observatory());

        Q_EMIT newModule("Observatory");

        int index = addModuleTab(EkosModule::Observatory, observatoryProcess.get(), QIcon(":/icons/ekos_observatory.png"));
        toolsWidget->tabBar()->setTabToolTip(index, i18n("Observatory"));
        connect(observatoryProcess.get(), &Ekos::Observatory::newLog, this, &Ekos::Manager::updateLog);

        if (Options::ekosLeftIcons())
        {
            QTransform trans;
            trans.rotate(90);
            QIcon icon  = toolsWidget->tabIcon(index);
            QPixmap pix = icon.pixmap(QSize(48, 48));
            icon        = QIcon(pix.transformed(trans));
            toolsWidget->setTabIcon(index, icon);
        }
    }
}

void Manager::addGuider(ISD::Guider * device)
{
    appendLogText(i18n("Guider port from %1 is ready.", device->getDeviceName()));
}

void Manager::removeTabs()
{
    disconnect(toolsWidget, &QTabWidget::currentChanged, this, &Ekos::Manager::processTabChange);

    for (int i = numPermanentTabs; i < toolsWidget->count(); i++)
        toolsWidget->removeTab(i);

    alignProcess.reset();
    captureProcess.reset();
    focusProcess.reset();
    guideProcess.reset();
    mountProcess.reset();
    observatoryProcess.reset();

    connect(toolsWidget, &QTabWidget::currentChanged, this, &Ekos::Manager::processTabChange, Qt::UniqueConnection);
}

bool Manager::isRunning(const QString &process)
{
    QProcess ps;
#ifdef Q_OS_MACOS
    ps.start("pgrep", QStringList() << process);
    ps.waitForFinished();
    QString output = ps.readAllStandardOutput();
    return output.length() > 0;
#else
    ps.start("ps", QStringList() << "-o"
             << "comm"
             << "--no-headers"
             << "-C" << process);
    ps.waitForFinished();
    QString output = ps.readAllStandardOutput();
    return output.contains(process);
#endif
}

void Manager::addObjectToScheduler(SkyObject * object)
{
    if (schedulerModule() != nullptr)
        schedulerModule()->addObject(object);
}

QString Manager::getCurrentJobName()
{
    return schedulerModule()->getCurrentJobName();
}

bool Manager::setProfile(const QString &profileName)
{
    int index = profileCombo->findText(profileName);

    if (index < 0)
        return false;

    profileCombo->setCurrentIndex(index);

    return true;
}

void Manager::editNamedProfile(const QJsonObject &profileInfo)
{
    ProfileEditor editor(this);
    setProfile(profileInfo["name"].toString());
    if (getCurrentProfile(m_CurrentProfile))
    {
        editor.setPi(m_CurrentProfile);
        editor.setSettings(profileInfo);
        editor.saveProfile();
    }
}

void Manager::addNamedProfile(const QJsonObject &profileInfo)
{
    ProfileEditor editor(this);

    editor.setSettings(profileInfo);
    editor.saveProfile();
    profiles.clear();
    loadProfiles();
    profileCombo->setCurrentIndex(profileCombo->count() - 1);
    getCurrentProfile(m_CurrentProfile);
}

void Manager::deleteNamedProfile(const QString &name)
{
    if (!getCurrentProfile(m_CurrentProfile))
        return;

    for (auto &pi : profiles)
    {
        // Do not delete an actively running profile
        // Do not delete simulator profile
        if (pi->name == "Simulators" || pi->name != name || (pi.get() == m_CurrentProfile && ekosStatus() != Idle))
            continue;

        // If the profile is linked to a Web Manager, delete it there first so it
        // cannot be re-imported on the next startup sync.
        if (pi->INDIWebManagerPort > 0)
        {
            QFutureWatcher<bool> *watcher = new QFutureWatcher<bool>();
            connect(watcher, &QFutureWatcher<bool>::finished, this, [this, pi, watcher]()
            {
                watcher->deleteLater();

                if (watcher->result() == false)
                {
                    qCWarning(KSTARS_EKOS) << "Failed to delete profile" << pi->name << "from Web Manager";
                }

                // Proceed to delete from local DB regardless of Web Manager result
                KStarsData::Instance()->userdb()->PurgeProfile(pi);
                profiles.clear();
                loadProfiles();
                getCurrentProfile(m_CurrentProfile);
            });

            QFuture<bool> result = INDI::AsyncWebManager::deleteProfile(pi, pi->name);
            watcher->setFuture(result);
        }
        else
        {
            KStarsData::Instance()->userdb()->PurgeProfile(pi);
            profiles.clear();
            loadProfiles();
            getCurrentProfile(m_CurrentProfile);
        }
        return;
    }
}

QJsonObject Manager::getNamedProfile(const QString &name)
{
    QJsonObject profileInfo;

    // Get current profile
    for (auto &pi : profiles)
    {
        if (name == pi->name)
            return pi->toJson();
    }

    return QJsonObject();
}

void Manager::addProfile(const QString &profileJSON)
{
    addNamedProfile(QJsonDocument::fromJson(profileJSON.toUtf8()).object());
}

void Manager::editProfile(const QString &profileJSON)
{
    editNamedProfile(QJsonDocument::fromJson(profileJSON.toUtf8()).object());
}

void Manager::deleteProfile(const QString &name)
{
    deleteNamedProfile(name);
}

QString Manager::getProfile(const QString &name)
{
    return QJsonDocument(getNamedProfile(name)).toJson(QJsonDocument::Compact);
}

QStringList Manager::getProfiles()
{
    QStringList profiles;

    for (int i = 0; i < profileCombo->count(); i++)
        profiles << profileCombo->itemText(i);

    return profiles;
}

void Manager::addProfile()
{
    ProfileEditor editor(this);

    if (editor.exec() == QDialog::Accepted)
    {
        profiles.clear();
        loadProfiles();
        profileCombo->setCurrentIndex(profileCombo->count() - 1);
    }

    getCurrentProfile(m_CurrentProfile);
}

void Manager::editProfile()
{
    ProfileEditor editor(this);

    if (getCurrentProfile(m_CurrentProfile))
    {

        editor.setPi(m_CurrentProfile);

        if (editor.exec() == QDialog::Accepted)
        {
            int currentIndex = profileCombo->currentIndex();

            profiles.clear();
            loadProfiles();
            profileCombo->setCurrentIndex(currentIndex);
        }

        getCurrentProfile(m_CurrentProfile);
    }
}

void Manager::deleteProfile()
{
    if (!getCurrentProfile(m_CurrentProfile))
        return;

    if (m_CurrentProfile->name == "Simulators")
        return;

    auto executeDeleteProfile = [this]()
    {
        // If the profile is linked to a Web Manager, delete it there first so it
        // cannot be re-imported on the next startup sync.
        if (m_CurrentProfile->INDIWebManagerPort > 0)
        {
            QFutureWatcher<bool> *watcher = new QFutureWatcher<bool>();
            connect(watcher, &QFutureWatcher<bool>::finished, this, [this, watcher]()
            {
                watcher->deleteLater();

                if (watcher->result() == false)
                {
                    qCWarning(KSTARS_EKOS) << "Failed to delete profile" << m_CurrentProfile->name << "from Web Manager";
                }

                // Proceed to delete from local DB regardless of Web Manager result
                KStarsData::Instance()->userdb()->PurgeProfile(m_CurrentProfile);
                profiles.clear();
                loadProfiles();
                getCurrentProfile(m_CurrentProfile);
            });

            QFuture<bool> result = INDI::AsyncWebManager::deleteProfile(m_CurrentProfile, m_CurrentProfile->name);
            watcher->setFuture(result);
        }
        else
        {
            KStarsData::Instance()->userdb()->PurgeProfile(m_CurrentProfile);
            profiles.clear();
            loadProfiles();
            getCurrentProfile(m_CurrentProfile);
        }
    };

    connect(KSMessageBox::Instance(), &KSMessageBox::accepted, this, [this, executeDeleteProfile]()
    {
        //QObject::disconnect(KSMessageBox::Instance(), &KSMessageBox::accepted, this, nullptr);
        KSMessageBox::Instance()->disconnect(this);
        executeDeleteProfile();
    });

    KSMessageBox::Instance()->questionYesNo(i18n("Are you sure you want to delete the profile?"),
                                            i18n("Confirm Delete"));

}

void Manager::wizardProfile()
{
    ProfileWizard wz;
    if (wz.exec() != QDialog::Accepted)
        return;

    ProfileEditor editor(this);

    editor.setProfileName(wz.profileName);
    editor.setAuxDrivers(wz.selectedAuxDrivers());
    if (wz.useInternalServer == false)
        editor.setHostPort(wz.host, wz.port);
    editor.setWebManager(wz.useWebManager);
    editor.setGuiderType(wz.selectedExternalGuider());
    // Disable connection options
    editor.setConnectionOptionsEnabled(false);

    if (editor.exec() == QDialog::Accepted)
    {
        profiles.clear();
        loadProfiles();
        profileCombo->setCurrentIndex(profileCombo->count() - 1);
    }

    getCurrentProfile(m_CurrentProfile);
}

bool Manager::getCurrentProfile(QSharedPointer<ProfileInfo> &profile) const
{
    // Get current profile
    for (auto &pi : profiles)
    {
        if (profileCombo->currentText() == pi->name)
        {
            profile = pi;
            return true;
        }
    }

    return false;
}

void Manager::updateProfileLocation(const QSharedPointer<ProfileInfo> &profile)
{
    if (profile->city.isEmpty() == false)
    {
        bool cityFound = KStars::Instance()->setGeoLocation(profile->city, profile->province, profile->country);
        if (cityFound)
            appendLogText(i18n("Site location updated to %1.", KStarsData::Instance()->geo()->fullName()));
        else
            appendLogText(i18n("Failed to update site location to %1. City not found.",
                               KStarsData::Instance()->geo()->fullName()));
    }
}

void Manager::updateMountStatus(ISD::Mount::Status status)
{
    static ISD::Mount::Status lastStatus = ISD::Mount::MOUNT_IDLE;

    if (status == lastStatus)
        return;

    lastStatus = status;

    mountStatus->setMountState(mountModule()->statusString(), status);
    mountStatus->setStyleSheet(QString());

    QJsonObject cStatus =
    {
        {"status", mountModule()->statusString(false)}
    };

    ekosLiveClient.get()->message()->updateMountStatus(cStatus);
}

void Manager::updateMountCoords(const SkyPoint position, ISD::Mount::PierSide pierSide, const dms &ha)
{
    Q_UNUSED(pierSide)
    raOUT->setText(position.ra().toHMSString());
    decOUT->setText(position.dec().toDMSString());
    azOUT->setText(position.az().toDMSString());
    altOUT->setText(position.alt().toDMSString());

    QJsonObject cStatus =
    {
        {"ra", dms::fromString(raOUT->text(), false).Degrees()},
        {"de", dms::fromString(decOUT->text(), true).Degrees()},
        {"ra0", position.ra0().Degrees()},
        {"de0", position.dec0().Degrees()},
        {"az", dms::fromString(azOUT->text(), true).Degrees()},
        {"at", dms::fromString(altOUT->text(), true).Degrees()},
        {"ha", ha.Degrees()},
    };

    ekosLiveClient.get()->message()->updateMountStatus(cStatus, true);
}

void Manager::updateCaptureStatus(Ekos::CaptureState status, const QString &trainname)
{
    if (captureModule() == nullptr)
        return;

    capturePreview->updateCaptureStatus(status, captureModule()->isActiveJobPreview(), trainname);

    switch (status)
    {
        case Ekos::CAPTURE_IDLE:
        /* Fall through */
        case Ekos::CAPTURE_ABORTED:
        /* Fall through */
        case Ekos::CAPTURE_COMPLETE:
            m_CountdownTimer.stop();
            break;
        case Ekos::CAPTURE_CAPTURING:
            m_CountdownTimer.start();
            break;
        default:
            break;
    }

    QJsonObject cStatus =
    {
        {"status", QString::fromLatin1(captureStates[status].untranslatedText())},
        {"seqt", capturePreview->captureCountsWidget->sequenceRemainingTime->text()},
        {"ovt", capturePreview->captureCountsWidget->overallRemainingTime->text()},
        {"train", trainname}
    };

    ekosLiveClient.get()->message()->updateCaptureStatus(cStatus);
}

void Manager::updateCaptureProgress(const QSharedPointer<SequenceJob> &job, const QSharedPointer<FITSData> &data,
                                    const QString &trainname)
{
    if (captureModule() == nullptr)
        return;

    if (m_workspaceSession != nullptr &&
            workspaceSourceForWidget(toolsWidget->currentWidget()) == WorkspaceSession::Source::Capture)
        m_workspaceSession->activateSource(WorkspaceSession::Source::Capture);

    capturePreview->updateJobProgress(job, data, trainname);
    if (m_workspaceSession != nullptr && data)
        m_workspaceSession->publishFrame(WorkspaceSession::Source::Capture, data);

    QJsonObject status =
    {
        {"seqv", job->getCompleted()},
        {"seqr", job->getCoreProperty(SequenceJob::SJ_Count).toInt()},
        {"seql", capturePreview->captureCountsWidget->sequenceRemainingTime->text()}
    };

    ekosLiveClient.get()->message()->updateCaptureStatus(status);

    if (data && job->getStatus() == JOB_BUSY)
    {
        // Normally FITS Viewer would trigger an upload
        // If off, then rely on summary view or raw data
        if (Options::useFITSViewer() == false)
            ekosLiveClient.get()->media()->sendData(data, data->objectName());

        if (job->jobType() != SequenceJob::JOBTYPE_PREVIEW)
            ekosLiveClient.get()->cloud()->sendData(data, data->objectName());
    }
}

void Manager::updateExposureProgress(const QSharedPointer<SequenceJob> &job, const QString &trainname)
{
    QJsonObject status
    {
        {"expv", job->getExposeLeft()},
        {"expr", job->getCoreProperty(SequenceJob::SJ_Exposure).toDouble()},
        {"train", trainname}
    };

    ekosLiveClient.get()->message()->updateCaptureStatus(status);
}

void Manager::updateCaptureCountDown()
{
    capturePreview->updateCaptureCountDown(-1);

    QJsonObject status =
    {
        {"seqt", capturePreview->captureCountsWidget->sequenceRemainingTime->text()},
        {"ovt", capturePreview->captureCountsWidget->overallRemainingTime->text()},
        {"ovp", capturePreview->captureCountsWidget->gr_overallProgressBar->value()},
        {"ovl", capturePreview->captureCountsWidget->gr_overallLabel->text()}
    };

    ekosLiveClient.get()->message()->updateCaptureStatus(status);
}


void Manager::updateFocusStatus(Ekos::FocusState status)
{
    focusProgressWidget->updateFocusStatus(status);

    QJsonObject cStatus =
    {
        {"status", getFocusStatusString(status, false)}
    };

    ekosLiveClient.get()->message()->updateFocusStatus(cStatus);
}

void Manager::updateGuideStatus(Ekos::GuideState status)
{
    guideManager->updateGuideStatus(status);
    QJsonObject cStatus =
    {
        {"status", getGuideStatusString(status, false)}
    };

    ekosLiveClient.get()->message()->updateGuideStatus(cStatus);
}

void Manager::setTarget(const QString &name)
{
    capturePreview->targetLabel->setVisible(!name.isEmpty());
    capturePreview->mountTarget->setVisible(!name.isEmpty());
    capturePreview->mountTarget->setText(name);
    ekosLiveClient.get()->message()->updateMountStatus(QJsonObject({{"target", name}}));
    // forward it to the mount tab
    if (mountModule())
        mountModule()->setTargetName(name);
}

void Manager::setStarStudioTarget(const SkyObject &object)
{
    m_starStudioTarget.reset(object.clone());
    if (m_starStudioTarget == nullptr)
        return;

    auto const data = KStarsData::Instance();
    m_starStudioTarget->updateCoords(data->updateNum(), true, data->geo()->lat(), data->lst(), false);
    m_starStudioTarget->EquatorialToHorizontal(data->lst(), data->geo()->lat());

    const QString targetName = m_starStudioTarget->name();
    updateStarStudioHeaderForWidth();
    setTarget(targetName);

    if (captureModule())
        captureModule()->setTargetName(targetName);

    if (alignModule())
        alignModule()->setTarget(*m_starStudioTarget);

    updateStarStudioTargetActions();
    updateStarStudioTargetSummary();
    updateStarStudioSessionPanel();
}

bool Manager::selectStarStudioTarget(const QString &name)
{
    SkyObject *object = KStarsData::Instance()->objectNamed(name);
    if (object == nullptr && name.compare(QStringLiteral("North America Nebula"), Qt::CaseInsensitive) == 0)
        object = KStarsData::Instance()->objectNamed(QStringLiteral("NGC 7000"));
    if (object == nullptr)
        return false;

    setStarStudioTarget(*object);
    return true;
}

void Manager::updateStarStudioTargetActions()
{
    const bool hasTarget = m_starStudioTarget != nullptr && !m_starStudioTarget->name().isEmpty();
    const bool devicesConnected = ekosStatus() == Ekos::Success;
    const bool targetVisible = !hasTarget || m_starStudioTarget->alt().Degrees() > 0;
    const bool canCenterTarget = hasTarget && targetVisible && alignModule() != nullptr && devicesConnected;

    goToTargetB->setEnabled(hasTarget && mountModule() != nullptr && devicesConnected);
    centerSelectedTargetB->setEnabled(canCenterTarget);
    addTargetPlanB->setEnabled(hasTarget && schedulerModule() != nullptr);
    capturePreview->setCenterTargetAvailable(canCenterTarget);

    if (!hasTarget)
        starStudioCenterStatusL->setText(devicesConnected ? i18n("Find target") : i18n("Connect devices"));
    else if (!devicesConnected)
        starStudioCenterStatusL->setText(i18n("Connect devices"));
    else if (!targetVisible)
    {
        m_workspaceSession->setCenterTargetState(Ekos::WorkspaceSession::CenterTargetState::TargetNotVisible);
        starStudioCenterStatusL->setText(i18n("Target too low"));
    }
    else if (canCenterTarget)
        starStudioCenterStatusL->setText(i18n("Ready"));
}

void Manager::updateStarStudioTargetSummary()
{
    if (m_starStudioTarget == nullptr)
    {
        starStudioTargetStatusL->setText(i18n("No target selected"));
        return;
    }

    const double altitude = m_starStudioTarget->alt().Degrees();
    const QString visibility = altitude > 0 ? i18n("Ready") : i18n("Low");
    m_workspaceSession->setTargetContext(Ekos::WorkspaceSession::TargetContext
    {
        m_starStudioTarget->name(),
        altitude,
        altitude > 0,
        altitude > 0,
    });
    const QString altitudeText = QString::number(altitude, 'f', 1);
    starStudioTargetStatusL->setText(width() < 1100
                                     ? i18n("%1 Alt %2", m_starStudioTarget->name(), altitudeText)
                                     : i18n("%1 - Alt %2 %3", m_starStudioTarget->name(), altitudeText, visibility));
}

void Manager::handleStarStudioAlignStatus(Ekos::AlignState state)
{
    switch (state)
    {
        case ALIGN_COMPLETE:
        case ALIGN_SUCCESSFUL:
            m_workspaceSession->setCenterTargetState(Ekos::WorkspaceSession::CenterTargetState::Complete);
            starStudioCenterStatusL->setText(i18n("Center complete"));
            break;
        case ALIGN_FAILED:
            m_workspaceSession->setCenterTargetState(Ekos::WorkspaceSession::CenterTargetState::Failed);
            starStudioCenterStatusL->setText(i18n("Center failed"));
            break;
        case ALIGN_ABORTED:
            m_workspaceSession->setCenterTargetState(Ekos::WorkspaceSession::CenterTargetState::Aborted);
            starStudioCenterStatusL->setText(i18n("Center aborted"));
            break;
        case ALIGN_PROGRESS:
        case ALIGN_SYNCING:
        case ALIGN_SLEWING:
        case ALIGN_ROTATING:
        case ALIGN_SUSPENDED:
            m_workspaceSession->setCenterTargetState(Ekos::WorkspaceSession::CenterTargetState::Running);
            starStudioCenterStatusL->setText(i18n("Center: %1", getAlignStatusString(state)));
            break;
        case ALIGN_IDLE:
            m_workspaceSession->setCenterTargetState(Ekos::WorkspaceSession::CenterTargetState::Idle);
            updateStarStudioTargetActions();
            break;
    }
}

void Manager::goToStarStudioTarget()
{
    if (m_starStudioTarget == nullptr)
        return;

    setTarget(m_starStudioTarget->name());

    if (captureModule())
        captureModule()->setTargetName(m_starStudioTarget->name());

    if (mountModule())
        mountModule()->gotoTarget(m_starStudioTarget->name());
}

void Manager::centerStarStudioTarget()
{
    if (m_starStudioTarget == nullptr)
    {
        m_workspaceSession->setCenterTargetState(Ekos::WorkspaceSession::CenterTargetState::NeedsTarget);
        starStudioCenterStatusL->setText(i18n("Find target"));
        return;
    }

    const std::optional targetContext = m_workspaceSession->targetContext();
    if (targetContext.has_value() && !targetContext->visible)
    {
        m_workspaceSession->setCenterTargetState(Ekos::WorkspaceSession::CenterTargetState::TargetNotVisible);
        starStudioCenterStatusL->setText(i18n("Target too low"));
        return;
    }

    if (alignModule() == nullptr)
    {
        m_workspaceSession->setCenterTargetState(Ekos::WorkspaceSession::CenterTargetState::Unavailable);
        starStudioCenterStatusL->setText(i18n("Center unavailable"));
        return;
    }

    alignModule()->setTarget(*m_starStudioTarget);

    starStudioCenterStatusL->setText(i18n("Centering"));
    m_workspaceSession->setCenterTargetState(Ekos::WorkspaceSession::CenterTargetState::Running);
    alignModule()->setSolverAction(Ekos::Align::GOTO_SLEW);
    alignModule()->captureAndSolve(true);
}

void Manager::addStarStudioTargetToCapturePlan()
{
    if (m_starStudioTarget == nullptr)
        return;

    addObjectToScheduler(m_starStudioTarget.get());
}

void Manager::openStarStudioSkyMap()
{
    auto * const kstars = KStars::Instance();
    if (kstars == nullptr)
        return;

    kstars->setWindowTitle(i18nc("@title:window", "Star Map"));
    kstars->showNormal();
    kstars->raise();
    kstars->activateWindow();
}

void Manager::clearStarStudioBusyCursor()
{
    while (QApplication::overrideCursor() != nullptr)
        QApplication::restoreOverrideCursor();

    setCursor(Qt::ArrowCursor);
    if (capturePreview != nullptr)
        capturePreview->setCursor(Qt::ArrowCursor);
}

void Manager::initializeStarStudioSessionPanel()
{
    if (m_starStudioSessionPanel != nullptr)
        return;

    auto *panel = new QFrame(rightLayoutWidget);
    panel->setObjectName(QStringLiteral("starStudioSessionPanel"));
    panel->setAccessibleName(i18n("Star Studio Devices"));
    panel->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);

    auto *layout = new QVBoxLayout(panel);
    layout->setContentsMargins(0, 0, 0, 10);
    layout->setSpacing(6);

    auto *title = new QLabel(i18n("Devices"), panel);
    title->setObjectName(QStringLiteral("starStudioSessionTitleL"));
    QFont titleFont = title->font();
    titleFont.setBold(true);
    title->setFont(titleFont);
    layout->addWidget(title);

    m_starStudioConnectionStateL = new QLabel(panel);
    m_starStudioConnectionStateL->setObjectName(QStringLiteral("starStudioConnectionStateL"));
    m_starStudioConnectionStateL->setWordWrap(true);
    layout->addWidget(m_starStudioConnectionStateL);

    auto *profileLayout = new QHBoxLayout();
    profileLayout->setContentsMargins(0, 0, 0, 0);
    profileLayout->setSpacing(6);
    auto *profileLabel = new QLabel(i18n("Saved List"), panel);
    profileLabel->setObjectName(QStringLiteral("starStudioDeviceProfileLabelL"));
    profileLayout->addWidget(profileLabel);

    m_starStudioProfileCB = new QComboBox(panel);
    m_starStudioProfileCB->setObjectName(QStringLiteral("starStudioDeviceProfileCB"));
    m_starStudioProfileCB->setAccessibleName(i18n("Saved Device List"));
    m_starStudioProfileCB->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    m_starStudioProfileCB->setMinimumContentsLength(14);
    profileLayout->addWidget(m_starStudioProfileCB, 1);
    layout->addLayout(profileLayout);

    auto *listButtonLayout = new QHBoxLayout();
    listButtonLayout->setContentsMargins(0, 0, 0, 0);
    listButtonLayout->setSpacing(6);

    m_starStudioAddDeviceListB = new QPushButton(i18n("Add Devices..."), panel);
    m_starStudioAddDeviceListB->setObjectName(QStringLiteral("starStudioAddDeviceListB"));
    m_starStudioAddDeviceListB->setAccessibleName(i18n("Add Devices to a Saved List"));
    m_starStudioAddDeviceListB->setIcon(starStudioSymbolicIcon({QStringLiteral("list-add-symbolic")},
                                        QStringLiteral(":/icons/star-studio-device-symbolic.svg")));
    m_starStudioAddDeviceListB->setIconSize(QSize(16, 16));
    listButtonLayout->addWidget(m_starStudioAddDeviceListB);

    m_starStudioEditDeviceListB = new QPushButton(i18n("Edit List..."), panel);
    m_starStudioEditDeviceListB->setObjectName(QStringLiteral("starStudioEditDeviceListB"));
    m_starStudioEditDeviceListB->setAccessibleName(i18n("Edit Saved Device List"));
    m_starStudioEditDeviceListB->setIcon(starStudioSymbolicIcon({QStringLiteral("document-edit-symbolic")},
                                         QStringLiteral(":/icons/star-studio-setting-symbolic.svg")));
    m_starStudioEditDeviceListB->setIconSize(QSize(16, 16));
    listButtonLayout->addWidget(m_starStudioEditDeviceListB);
    layout->addLayout(listButtonLayout);

    m_starStudioConnectB = new QPushButton(panel);
    m_starStudioConnectB->setObjectName(QStringLiteral("starStudioConnectDevicesB"));
    m_starStudioConnectB->setAccessibleName(i18n("Connect Devices"));
    m_starStudioConnectB->setIconSize(QSize(16, 16));
    layout->addWidget(m_starStudioConnectB);

    m_starStudioDeviceSummaryL = new QLabel(panel);
    m_starStudioDeviceSummaryL->setObjectName(QStringLiteral("starStudioDeviceSummaryL"));
    m_starStudioDeviceSummaryL->setWordWrap(true);
    layout->addWidget(m_starStudioDeviceSummaryL);

    m_starStudioDeviceListSA = new QScrollArea(panel);
    m_starStudioDeviceListSA->setObjectName(QStringLiteral("starStudioDeviceListSA"));
    m_starStudioDeviceListSA->setAccessibleName(i18n("INDI Device Status"));
    m_starStudioDeviceListSA->setWidgetResizable(true);
    m_starStudioDeviceListSA->setFrameShape(QFrame::NoFrame);
    m_starStudioDeviceListSA->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_starStudioDeviceListSA->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    m_starStudioDeviceListSA->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);

    m_starStudioDeviceListW = new QWidget(m_starStudioDeviceListSA);
    m_starStudioDeviceListW->setObjectName(QStringLiteral("starStudioDeviceListW"));
    m_starStudioDeviceListW->setAccessibleName(i18n("INDI Device Status"));
    m_starStudioDeviceListW->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    m_starStudioDeviceListLayout = new QVBoxLayout(m_starStudioDeviceListW);
    m_starStudioDeviceListLayout->setContentsMargins(0, 0, 0, 0);
    m_starStudioDeviceListLayout->setSpacing(4);
    m_starStudioDeviceListSA->setWidget(m_starStudioDeviceListW);
    layout->addWidget(m_starStudioDeviceListSA);

    m_starStudioDeviceDiagnosticsTitleL = new QLabel(i18n("Device Details"), panel);
    m_starStudioDeviceDiagnosticsTitleL->setObjectName(QStringLiteral("starStudioDeviceDiagnosticsTitleL"));
    QFont diagnosticsFont = m_starStudioDeviceDiagnosticsTitleL->font();
    diagnosticsFont.setBold(true);
    m_starStudioDeviceDiagnosticsTitleL->setFont(diagnosticsFont);
    layout->addWidget(m_starStudioDeviceDiagnosticsTitleL);

    m_starStudioDeviceDiagnosticsFrame = starStudioContainerFrame(panel, QStringLiteral("starStudioDeviceDiagnosticsFrame"));
    m_starStudioDeviceDiagnosticsFrame->setMinimumHeight(104);
    auto *diagnosticsLayout = new QHBoxLayout(m_starStudioDeviceDiagnosticsFrame);
    diagnosticsLayout->setContentsMargins(8, 6, 8, 6);
    diagnosticsLayout->setSpacing(8);
    diagnosticsLayout->setAlignment(Qt::AlignTop);
    diagnosticsLayout->addWidget(starStudioIconLabel(starStudioSymbolicIcon({QStringLiteral("dialog-information-symbolic")},
                                 QStringLiteral(":/icons/star-studio-setting-symbolic.svg")),
                                 m_starStudioDeviceDiagnosticsFrame, i18n("Device diagnostics")));

    m_starStudioDeviceDetailL = new QLabel(m_starStudioDeviceDiagnosticsFrame);
    m_starStudioDeviceDetailL->setObjectName(QStringLiteral("starStudioDeviceDetailL"));
    m_starStudioDeviceDetailL->setWordWrap(true);
    m_starStudioDeviceDetailL->setTextFormat(Qt::PlainText);
    m_starStudioDeviceDetailL->setAlignment(Qt::AlignLeft | Qt::AlignTop);
    m_starStudioDeviceDetailL->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Minimum);
    diagnosticsLayout->addWidget(m_starStudioDeviceDetailL, 1);
    layout->addWidget(m_starStudioDeviceDiagnosticsFrame);

    m_starStudioDeviceDetailsSA = new QScrollArea(panel);
    m_starStudioDeviceDetailsSA->setObjectName(QStringLiteral("starStudioDeviceDetailsSA"));
    m_starStudioDeviceDetailsSA->setAccessibleName(i18n("Device Setting Changes"));
    m_starStudioDeviceDetailsSA->setWidgetResizable(true);
    m_starStudioDeviceDetailsSA->setFrameShape(QFrame::NoFrame);
    m_starStudioDeviceDetailsSA->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_starStudioDeviceDetailsSA->setMaximumHeight(420);
    m_starStudioDeviceDetailsSA->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);

    m_starStudioDeviceDetailsW = new QWidget(m_starStudioDeviceDetailsSA);
    m_starStudioDeviceDetailsW->setObjectName(QStringLiteral("starStudioDeviceDetailsW"));
    m_starStudioDeviceDetailsW->setAccessibleName(i18n("Device Setting Changes"));
    m_starStudioDeviceDetailsLayout = new QVBoxLayout(m_starStudioDeviceDetailsW);
    m_starStudioDeviceDetailsLayout->setContentsMargins(0, 0, 0, 0);
    m_starStudioDeviceDetailsLayout->setSpacing(4);
    m_starStudioDeviceDetailsSA->setWidget(m_starStudioDeviceDetailsW);
    layout->addWidget(m_starStudioDeviceDetailsSA);

    m_starStudioOpenINDIPanelB = new QPushButton(i18n("Show Device Details"), panel);
    m_starStudioOpenINDIPanelB->setObjectName(QStringLiteral("starStudioOpenINDIPanelB"));
    m_starStudioOpenINDIPanelB->setAccessibleName(i18n("Show Device Details in Star Studio"));
    m_starStudioOpenINDIPanelB->setCheckable(true);
    m_starStudioOpenINDIPanelB->setIcon(starStudioSymbolicIcon({QStringLiteral("document-properties-symbolic"),
                                        QStringLiteral("view-list-symbolic")},
                                        QStringLiteral(":/icons/star-studio-setting-symbolic.svg")));
    m_starStudioOpenINDIPanelB->setIconSize(QSize(16, 16));
    layout->addWidget(m_starStudioOpenINDIPanelB);

    m_starStudioWorkflowL = new QLabel(panel);
    m_starStudioWorkflowL->setObjectName(QStringLiteral("starStudioWorkflowL"));
    m_starStudioWorkflowL->setWordWrap(true);
    layout->addWidget(m_starStudioWorkflowL);

    connect(m_starStudioProfileCB, &QComboBox::currentTextChanged, this, [this](const QString & text)
    {
        if (profileCombo->currentText() != text)
            profileCombo->setCurrentText(text);
    });
    connect(m_starStudioConnectB, &QPushButton::clicked, this, &Manager::processINDI);
    connect(m_starStudioAddDeviceListB, &QPushButton::clicked, this, qOverload<>(&Manager::addProfile));
    connect(m_starStudioEditDeviceListB, &QPushButton::clicked, this, qOverload<>(&Manager::editProfile));
    connect(m_starStudioOpenINDIPanelB, &QPushButton::toggled, this, [this]()
    {
        updateStarStudioDevicePanel();
    });

    rightLayout->insertWidget(0, panel);
    rightLayout->setAlignment(panel, Qt::AlignTop);
    m_starStudioSessionPanel = panel;
    updateStarStudioSessionPanel();
}

void Manager::updateStarStudioSessionPanel()
{
    if (m_starStudioConnectionStateL == nullptr || m_starStudioConnectB == nullptr || m_starStudioProfileCB == nullptr ||
            m_starStudioWorkflowL == nullptr || m_starStudioAddDeviceListB == nullptr || m_starStudioEditDeviceListB == nullptr)
        return;

    const bool hasProfile = profileCombo->currentIndex() >= 0 && !profileCombo->currentText().isEmpty();
    const bool hasTarget = m_starStudioTarget != nullptr && !m_starStudioTarget->name().isEmpty();
    const Ekos::CommunicationStatus status = ekosStatus();

    switch (status)
    {
        case Ekos::Success:
            m_starStudioConnectionStateL->setText(i18n("Saved device list connected"));
            m_starStudioConnectB->setText(i18n("Disconnect Devices"));
            m_starStudioConnectB->setIcon(starStudioSymbolicIcon({QStringLiteral("media-playback-stop-symbolic"),
                                          QStringLiteral("process-stop-symbolic")},
                                          QStringLiteral(":/icons/star-studio-device-symbolic.svg")));
            m_starStudioConnectB->setEnabled(true);
            m_starStudioProfileCB->setEnabled(false);
            m_starStudioAddDeviceListB->setEnabled(true);
            m_starStudioEditDeviceListB->setEnabled(false);
            break;
        case Ekos::Pending:
            m_starStudioConnectionStateL->setText(i18n("Connecting devices"));
            m_starStudioConnectB->setText(i18n("Cancel Connection"));
            m_starStudioConnectB->setIcon(starStudioSymbolicIcon({QStringLiteral("process-stop-symbolic")},
                                          QStringLiteral(":/icons/star-studio-device-symbolic.svg")));
            m_starStudioConnectB->setEnabled(true);
            m_starStudioProfileCB->setEnabled(false);
            m_starStudioAddDeviceListB->setEnabled(false);
            m_starStudioEditDeviceListB->setEnabled(false);
            break;
        case Ekos::Error:
            m_starStudioConnectionStateL->setText(i18n("Device connection failed"));
            m_starStudioConnectB->setText(i18n("Retry Device Connection"));
            m_starStudioConnectB->setIcon(starStudioSymbolicIcon({QStringLiteral("view-refresh-symbolic")},
                                          QStringLiteral(":/icons/star-studio-device-symbolic.svg")));
            m_starStudioConnectB->setEnabled(hasProfile);
            m_starStudioProfileCB->setEnabled(true);
            m_starStudioAddDeviceListB->setEnabled(true);
            m_starStudioEditDeviceListB->setEnabled(hasProfile);
            break;
        case Ekos::Idle:
            m_starStudioConnectionStateL->setText(hasProfile
                                                  ? i18n("Choose saved devices, then connect")
                                                  : i18n("Add devices to connect"));
            m_starStudioConnectB->setText(i18n("Connect Devices"));
            m_starStudioConnectB->setIcon(starStudioSymbolicIcon({QStringLiteral("media-playback-start-symbolic")},
                                          QStringLiteral(":/icons/star-studio-device-symbolic.svg")));
            m_starStudioConnectB->setEnabled(hasProfile);
            m_starStudioProfileCB->setEnabled(true);
            m_starStudioAddDeviceListB->setEnabled(true);
            m_starStudioEditDeviceListB->setEnabled(hasProfile);
            break;
    }

    if (status != Ekos::Success)
        m_starStudioWorkflowL->setText(i18n("Next: connect devices, then find a target."));
    else if (!hasTarget)
        m_starStudioWorkflowL->setText(i18n("Next: find a target, then rough solve and focus."));
    else
        m_starStudioWorkflowL->setText(i18n("Next: rough solve, polar align, focus, then go to target."));

    updateStarStudioDevicePanel();
}

void Manager::updateStarStudioDevicePanel()
{
    if (m_starStudioDeviceSummaryL == nullptr || m_starStudioDeviceDiagnosticsTitleL == nullptr ||
            m_starStudioDeviceDiagnosticsFrame == nullptr || m_starStudioDeviceDetailL == nullptr ||
            m_starStudioDeviceListLayout == nullptr ||
            m_starStudioDeviceListSA == nullptr || m_starStudioOpenINDIPanelB == nullptr ||
            m_starStudioDeviceDetailsLayout == nullptr || m_starStudioDeviceDetailsW == nullptr ||
            m_starStudioDeviceDetailsSA == nullptr)
        return;

    while (QLayoutItem *item = m_starStudioDeviceListLayout->takeAt(0))
    {
        delete item->widget();
        delete item;
    }
    while (QLayoutItem *item = m_starStudioDeviceDetailsLayout->takeAt(0))
    {
        delete item->widget();
        delete item;
    }

    const QString profileName = profileCombo->currentText();
    QSharedPointer<ProfileInfo> selectedProfile = m_CurrentProfile;
    if (selectedProfile == nullptr || selectedProfile->name != profileName)
    {
        selectedProfile.clear();
        for (const auto &oneProfile : profiles)
        {
            if (oneProfile->name == profileName)
            {
                selectedProfile = oneProfile;
                break;
            }
        }
    }

    QList<QPair<QString, DeviceFamily>> expectedDevices;
    if (selectedProfile != nullptr)
    {
        for (auto it = selectedProfile->drivers.cbegin(); it != selectedProfile->drivers.cend(); ++it)
        {
            for (const QString &driverName : it.value())
                expectedDevices.append({driverName, it.key()});
        }
    }

    const auto connectedDevices = INDIListener::devices();
    QList<StarStudioDeviceRow> rows;
    QSet<QString> matchedDeviceNames;

    const auto deviceRow = [this](const QSharedPointer<ISD::GenericDevice> &device)
    {
        StarStudioDeviceRow row;
        row.name = device->getDeviceName();
        row.role = starStudioDriverInterfaceText(device->getDriverInterface());
        row.icon = starStudioInterfaceIcon(device->getDriverInterface());

        const IPState connectionState = device->getState("CONNECTION");
        if (connectionState == IPS_ALERT)
        {
            row.state = StarStudioDeviceRow::State::Problem;
            row.status = i18n("Needs attention");
            row.detail =
                i18n("The connection property reported an error. Check power, cable, USB/network mapping, and the selected driver.");
        }
        else if (device->isConnected() && device->isReady())
        {
            row.state = StarStudioDeviceRow::State::Connected;
            row.status = i18n("Connected");
            row.driverName = device->getDriverInfo() != nullptr ? device->getDriverInfo()->getName() : row.name;
            row.driverVersion = device->getDriverVersion().isEmpty() ? i18n("unknown") : device->getDriverVersion();
            row.propertyCount = device->getProperties().size();
            row.detail = i18n("Driver %1, version %2, %3 properties loaded.",
                              row.driverName, row.driverVersion, row.propertyCount);
        }
        else if (device->isConnected() || connectionState == IPS_BUSY || ekosStatus() == Ekos::Pending)
        {
            row.state = StarStudioDeviceRow::State::Connecting;
            row.status = i18n("Connecting");
            row.detail = i18n("Waiting for the driver to finish loading properties and become ready.");
        }
        else
        {
            row.state = StarStudioDeviceRow::State::Problem;
            row.status = i18n("Disconnected");
            row.detail = i18n("The device is known to INDI but is not connected. Try reconnecting it or check the device port.");
        }

        row.statusIcon = starStudioDeviceStateIcon(row.state);
        return row;
    };

    for (const auto &expectedDevice : expectedDevices)
    {
        QSharedPointer<ISD::GenericDevice> matchedDevice;
        for (const auto &device : connectedDevices)
        {
            if (starStudioMatchesDriver(device, expectedDevice.first))
            {
                matchedDevice = device;
                break;
            }
        }

        if (matchedDevice != nullptr)
        {
            rows << deviceRow(matchedDevice);
            matchedDeviceNames.insert(matchedDevice->getDeviceName());
            continue;
        }

        StarStudioDeviceRow row;
        row.name = expectedDevice.first;
        row.role = starStudioFamilyText(expectedDevice.second);
        row.icon = starStudioFamilyIcon(expectedDevice.second);
        row.state = ekosStatus() == Ekos::Error ? StarStudioDeviceRow::State::Problem : StarStudioDeviceRow::State::Expected;
        row.status = ekosStatus() == Ekos::Error ? i18n("Missing") : i18n("Ready to connect");
        row.detail = i18n("Saved in this device list. Check whether this is the device you meant to connect.");
        row.statusIcon = starStudioDeviceStateIcon(row.state);
        rows << row;
    }

    for (const auto &device : connectedDevices)
    {
        if (!matchedDeviceNames.contains(device->getDeviceName()))
            rows << deviceRow(device);
    }

    const int expectedCount = expectedDevices.count();
    int connectedCount = 0;
    int problemCount = 0;
    int connectingCount = 0;
    for (const auto &row : rows)
    {
        if (row.state == StarStudioDeviceRow::State::Connected)
            connectedCount++;
        else if (row.state == StarStudioDeviceRow::State::Problem)
            problemCount++;
        else if (row.state == StarStudioDeviceRow::State::Connecting)
            connectingCount++;
    }

    if (rows.isEmpty())
        m_starStudioDeviceSummaryL->setText(i18n("No devices are saved in this list."));
    else if (connectingCount > 0)
        m_starStudioDeviceSummaryL->setText(i18n("%1 connected · %2 connecting · %3 need attention · %4 saved",
                                            connectedCount, connectingCount, problemCount, expectedCount));
    else
        m_starStudioDeviceSummaryL->setText(i18n("%1 connected · %2 need attention · %3 saved",
                                            connectedCount, problemCount, expectedCount));

    const int maximumRows = m_starStudioOpenINDIPanelB->isChecked() ? 1 : 3;
    const int visibleRows = std::min<int>(rows.count(), maximumRows);
    m_starStudioDeviceListSA->setVerticalScrollBarPolicy(m_starStudioOpenINDIPanelB->isChecked() ? Qt::ScrollBarAlwaysOff
            : Qt::ScrollBarAsNeeded);
    m_starStudioDeviceListSA->setMinimumHeight(visibleRows > 0 ? visibleRows * 68 : 0);
    m_starStudioDeviceListSA->setMaximumHeight(visibleRows > 0 ? visibleRows * 72 : 0);
    m_starStudioDeviceListSA->updateGeometry();
    m_starStudioDeviceListW->setMinimumHeight(visibleRows > 0 ? visibleRows * 68 : 0);
    m_starStudioDeviceListW->updateGeometry();
    for (int rowIndex = 0; rowIndex < visibleRows; ++rowIndex)
    {
        const auto &row = rows.at(rowIndex);
        auto *rowFrame = starStudioContainerFrame(m_starStudioDeviceListW, QStringLiteral("starStudioDeviceRow"));
        rowFrame->setMinimumHeight(56);
        rowFrame->setMaximumHeight(64);
        rowFrame->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);

        auto *rowLayout = new QHBoxLayout(rowFrame);
        rowLayout->setContentsMargins(8, 6, 8, 6);
        rowLayout->setSpacing(8);
        rowLayout->addWidget(starStudioIconLabel(row.icon, rowFrame, i18n("Device type")));

        auto *textLayout = new QVBoxLayout();
        textLayout->setContentsMargins(0, 0, 0, 0);
        textLayout->setSpacing(1);

        auto *nameLabel = new QLabel(row.name, rowFrame);
        QFont nameFont = nameLabel->font();
        nameFont.setBold(true);
        nameLabel->setFont(nameFont);
        nameLabel->setWordWrap(false);
        textLayout->addWidget(nameLabel);

        auto *stateLabel = new QLabel(row.role, rowFrame);
        stateLabel->setWordWrap(false);
        textLayout->addWidget(stateLabel);

        rowLayout->addLayout(textLayout, 1);

        rowLayout->addWidget(starStudioIconLabel(row.statusIcon, rowFrame, i18n("Device status")));

        auto *statusLabel = new QLabel(row.status, rowFrame);
        statusLabel->setObjectName(QStringLiteral("starStudioDeviceStatusL"));
        statusLabel->setAlignment(Qt::AlignRight | Qt::AlignTop);
        statusLabel->setSizePolicy(QSizePolicy::Minimum, QSizePolicy::Preferred);
        statusLabel->setVisible(!m_starStudioOpenINDIPanelB->isChecked());
        rowLayout->addWidget(statusLabel);

        rowFrame->setToolTip(row.detail);
        m_starStudioDeviceListLayout->addWidget(rowFrame);
        rowFrame->show();
    }

    QList<StarStudioDeviceSettingRow> settingRows;
    for (const auto &device : connectedDevices)
    {
        for (const INDI::Property &prop : device->getProperties())
        {
            if (!prop.isValid() || prop.getType() == INDI_BLOB || prop.isNameMatch("CONNECTION"))
                continue;

            const QString key = starStudioPropertyKey(prop);
            const QString value = starStudioPropertyValueText(prop);
            if (!m_starStudioDeviceDefaultValues.contains(key))
                m_starStudioDeviceDefaultValues.insert(key, value);

            const QString defaultValue = m_starStudioDeviceDefaultValues.value(key);
            const bool changed = value != defaultValue;
            const bool priority = starStudioIsPriorityProperty(prop);
            if (!priority)
                continue;

            settingRows << StarStudioDeviceSettingRow
            {
                device->getDeviceName(),
                starStudioSafeLabel(prop.getLabel(), prop.getName()),
                value,
                defaultValue,
                starStudioPropertyStateText(prop.getState()),
                changed,
            };
        }
    }

    std::stable_sort(settingRows.begin(), settingRows.end(),
                     [](const StarStudioDeviceSettingRow & left, const StarStudioDeviceSettingRow & right)
    {
        if (left.changed != right.changed)
            return left.changed;
        return left.deviceName.localeAwareCompare(right.deviceName) < 0;
    });

    const int changedSettingCount = std::count_if(settingRows.cbegin(), settingRows.cend(),
                                    [](const StarStudioDeviceSettingRow & row)
    {
        return row.changed;
    });

    QList<StarStudioDeviceRow> diagnosticRows;
    const auto appendDiagnostics = [&diagnosticRows](const QList<StarStudioDeviceRow> &allRows,
                                   StarStudioDeviceRow::State state)
    {
        for (const auto &row : allRows)
        {
            if (row.state == state)
                diagnosticRows << row;
            if (diagnosticRows.count() >= 3)
                return;
        }
    };

    appendDiagnostics(rows, StarStudioDeviceRow::State::Problem);
    if (diagnosticRows.isEmpty())
        appendDiagnostics(rows, StarStudioDeviceRow::State::Connecting);
    if (diagnosticRows.isEmpty())
        appendDiagnostics(rows, StarStudioDeviceRow::State::Connected);
    if (diagnosticRows.isEmpty())
        appendDiagnostics(rows, StarStudioDeviceRow::State::Expected);

    const bool hasDetails = !diagnosticRows.isEmpty();

    auto *settingSummary = new QLabel(m_starStudioDeviceDetailsW);
    settingSummary->setObjectName(QStringLiteral("starStudioDeviceDefaultSummaryL"));
    settingSummary->setWordWrap(true);
    const auto changedSetting = std::find_if(settingRows.cbegin(), settingRows.cend(),
                                [](const StarStudioDeviceSettingRow & row)
    {
        return row.changed;
    });
    settingSummary->setText(changedSetting != settingRows.cend()
                            ? i18n("%1 changed from driver default: %2, default %3.",
                                   changedSetting->name, changedSetting->value, changedSetting->defaultValue)
                            : i18n("Visible settings are using driver defaults."));
    m_starStudioDeviceDetailsLayout->addWidget(settingSummary);

    QStringList details;
    for (const auto &row : diagnosticRows)
        details << i18nc("device diagnostics row", "%1: %2", row.name, row.status);

    const bool hasProblems = problemCount > 0;
    m_starStudioDeviceDetailL->setText(hasDetails
                                       ? details.join(QLatin1Char('\n'))
                                       : i18n("Add devices, save the list, then connect."));
    m_starStudioDeviceDiagnosticsTitleL->setVisible(hasProblems || m_starStudioOpenINDIPanelB->isChecked());
    m_starStudioDeviceDiagnosticsFrame->setVisible(hasProblems || m_starStudioOpenINDIPanelB->isChecked());
    m_starStudioDeviceDetailL->setVisible(hasProblems || m_starStudioOpenINDIPanelB->isChecked());
    m_starStudioDeviceDetailsSA->setMinimumHeight(m_starStudioOpenINDIPanelB->isChecked()
            ? changedSettingCount > 0 ? 72 : 44
            : 0);
    m_starStudioDeviceDetailsSA->setMaximumHeight(m_starStudioOpenINDIPanelB->isChecked() ? 420 : 0);
    m_starStudioDeviceDetailsSA->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_starStudioDeviceDetailsSA->setVisible(m_starStudioOpenINDIPanelB->isChecked());
    m_starStudioOpenINDIPanelB->setEnabled(hasDetails);
    m_starStudioOpenINDIPanelB->setText(m_starStudioOpenINDIPanelB->isChecked()
                                        ? i18n("Hide Device Details")
                                        : i18n("Show Device Details"));
}

void Manager::initializeStarStudioEquipmentPanel()
{
    if (m_starStudioEquipmentPanel != nullptr)
        return;

    auto *panel = new QFrame(rightLayoutWidget);
    panel->setObjectName(QStringLiteral("essentialSimulatorPanel"));
    panel->setFrameShape(QFrame::NoFrame);
    panel->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    panel->setAccessibleName(i18n("Star Studio Equipment"));
    panel->setAccessibleDescription(i18n("Session equipment controls for the image workspace."));

    auto *outerLayout = new QVBoxLayout(panel);
    outerLayout->setContentsMargins(0, 6, 0, 6);
    outerLayout->setSpacing(6);

    auto *title = new QLabel(i18n("Session Setup"), panel);
    title->setObjectName(QStringLiteral("essentialSimulatorTitleL"));
    QFont titleFont = title->font();
    titleFont.setBold(true);
    title->setFont(titleFont);
    title->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
    outerLayout->addWidget(title);

    auto *summaryLayout = new QVBoxLayout();
    summaryLayout->setContentsMargins(0, 0, 0, 0);
    summaryLayout->setSpacing(4);
    outerLayout->addLayout(summaryLayout);

    m_simulatorControlsB = new QPushButton(i18n("Adjust Simulator"), panel);
    m_simulatorControlsB->setObjectName(QStringLiteral("essentialSimulatorControlsB"));
    m_simulatorControlsB->setAccessibleName(i18n("Adjust Simulator Settings"));
    m_simulatorControlsB->setIcon(starStudioSymbolicIcon({QStringLiteral("document-edit-symbolic")},
                                  QStringLiteral(":/icons/star-studio-setting-symbolic.svg")));
    m_simulatorControlsB->setIconSize(QSize(16, 16));
    m_simulatorControlsB->setCheckable(true);
    outerLayout->addWidget(m_simulatorControlsB);

    m_simulatorControlsW = new QWidget(panel);
    m_simulatorControlsW->setObjectName(QStringLiteral("essentialSimulatorControlsW"));
    m_simulatorControlsW->setAccessibleName(i18n("Simulator Settings"));
    m_simulatorControlsW->setVisible(false);
    outerLayout->addWidget(m_simulatorControlsW);

    auto *layout = new QGridLayout(m_simulatorControlsW);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setHorizontalSpacing(0);
    layout->setVerticalSpacing(6);

    const auto sectionLabel = [panel](const QString & text, const QString & objectName)
    {
        auto *label = new QLabel(text, panel);
        label->setObjectName(objectName);
        label->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
        return label;
    };

    const auto fieldLabel = [panel](const QString & text, const QString & objectName)
    {
        auto *label = new QLabel(text, panel);
        label->setObjectName(objectName);
        label->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
        return label;
    };

    const auto stateLabel = [panel](const QString & objectName)
    {
        auto *label = new QLabel(panel);
        label->setObjectName(objectName);
        QFont stateFont = label->font();
        stateFont.setBold(true);
        label->setFont(stateFont);
        label->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
        return label;
    };

    const auto summaryRow = [panel](const QIcon & icon, QLabel * titleLabel, QLabel * subtitleLabel, const QString & objectName)
    {
        auto *frame = starStudioContainerFrame(panel, objectName);
        frame->setMinimumHeight(64);
        frame->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);

        auto *rowLayout = new QHBoxLayout(frame);
        rowLayout->setContentsMargins(8, 6, 8, 6);
        rowLayout->setSpacing(8);
        rowLayout->addWidget(starStudioIconLabel(icon, frame, titleLabel->text()));

        auto *textLayout = new QVBoxLayout();
        textLayout->setContentsMargins(0, 0, 0, 0);
        textLayout->setSpacing(1);

        QFont titleFont = titleLabel->font();
        titleFont.setBold(true);
        titleLabel->setFont(titleFont);
        titleLabel->setWordWrap(false);
        titleLabel->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        textLayout->addWidget(titleLabel);

        subtitleLabel->setWordWrap(true);
        subtitleLabel->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        textLayout->addWidget(subtitleLabel);

        rowLayout->addLayout(textLayout, 1);
        return frame;
    };

    m_simulatorCameraStateL = stateLabel(QStringLiteral("essentialSimulatorCameraStateL"));

    m_simulatorCoolerCB = new QCheckBox(i18n("Cool sensor"), panel);
    m_simulatorCoolerCB->setObjectName(QStringLiteral("essentialSimulatorCoolerCB"));
    m_simulatorCoolerCB->setChecked(true);
    m_simulatorCoolerCB->setToolTip(i18n("Cool the simulated camera sensor toward the target temperature."));

    m_simulatorCameraTargetTempSB = new QDoubleSpinBox(panel);
    m_simulatorCameraTargetTempSB->setObjectName(QStringLiteral("essentialSimulatorCameraTargetTempSB"));
    m_simulatorCameraTargetTempSB->setRange(-40.0, 20.0);
    m_simulatorCameraTargetTempSB->setDecimals(1);
    m_simulatorCameraTargetTempSB->setSingleStep(1.0);
    m_simulatorCameraTargetTempSB->setValue(-10.0);
    m_simulatorCameraTargetTempSB->setSuffix(i18n(" C"));
    m_simulatorCameraTargetTempSB->setMaximumWidth(92);
    m_simulatorCameraTargetTempSB->setAccessibleName(i18n("Camera Target Temperature"));
    m_simulatorCameraTargetTempSB->setToolTip(i18n("Target sensor temperature for the simulated camera."));

    m_simulatorGainSB = new QSpinBox(panel);
    m_simulatorGainSB->setObjectName(QStringLiteral("essentialSimulatorGainSB"));
    m_simulatorGainSB->setRange(0, 30);
    m_simulatorGainSB->setMaximumWidth(72);
    m_simulatorGainSB->setAccessibleName(i18n("Camera Gain"));
    m_simulatorGainSB->setToolTip(i18n("Camera gain used for the simulated frame."));

    m_simulatorFocusSB = new QSpinBox(panel);
    m_simulatorFocusSB->setObjectName(QStringLiteral("essentialSimulatorFocusSB"));
    m_simulatorFocusSB->setRange(0, 100);
    m_simulatorFocusSB->setValue(50);
    m_simulatorFocusSB->setMaximumWidth(72);
    m_simulatorFocusSB->setAccessibleName(i18n("Focuser Position"));
    m_simulatorFocusSB->setToolTip(i18n("Focuser position used for the simulated frame."));

    m_simulatorCameraStatusL = new QLabel(panel);
    m_simulatorCameraStatusL->setObjectName(QStringLiteral("essentialSimulatorCameraStatusL"));
    m_simulatorCameraStatusL->setWordWrap(true);
    m_simulatorCameraStatusL->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);

    m_simulatorMountStateL = stateLabel(QStringLiteral("essentialSimulatorMountStateL"));

    m_simulatorTrackingCB = new QCheckBox(i18n("Track sky"), panel);
    m_simulatorTrackingCB->setObjectName(QStringLiteral("essentialSimulatorTrackingCB"));
    m_simulatorTrackingCB->setChecked(true);
    m_simulatorTrackingCB->setToolTip(i18n("Keep the simulated mount tracking the sky."));

    m_simulatorMountModeCB = new QComboBox(panel);
    m_simulatorMountModeCB->setObjectName(QStringLiteral("essentialSimulatorMountModeCB"));
    m_simulatorMountModeCB->addItems(QStringList { i18n("Sidereal"), i18n("Manual Move"), i18n("Go To"), i18n("Parked") });
    m_simulatorMountModeCB->setAccessibleName(i18n("Mount Mode"));

    m_simulatorMountStatusL = new QLabel(panel);
    m_simulatorMountStatusL->setObjectName(QStringLiteral("essentialSimulatorMountStatusL"));
    m_simulatorMountStatusL->setWordWrap(true);
    m_simulatorMountStatusL->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);

    m_simulatorTrainCB = new QComboBox(panel);
    m_simulatorTrainCB->setObjectName(QStringLiteral("essentialSimulatorTrainCB"));
    m_simulatorTrainCB->addItems(QStringList
    {
        i18n("Wide refractor + reducer"),
        i18n("Main OTA native"),
        i18n("SCT + reducer"),
        i18n("Guide scope"),
        i18n("Lens + filter wheel"),
        i18n("Flat calibration"),
    });
    m_simulatorTrainCB->setCurrentText(i18n("Wide refractor + reducer"));
    m_simulatorTrainCB->setAccessibleName(i18n("Imaging Optics"));

    m_simulatorTrainStatusL = new QLabel(panel);
    m_simulatorTrainStatusL->setObjectName(QStringLiteral("essentialSimulatorTrainStatusL"));
    m_simulatorTrainStatusL->setWordWrap(true);
    m_simulatorTrainStatusL->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);

    m_simulatorSiteStateL = stateLabel(QStringLiteral("essentialSimulatorSiteStateL"));

    m_simulatorGpsdCB = new QCheckBox(i18n("Use site fix"), panel);
    m_simulatorGpsdCB->setObjectName(QStringLiteral("essentialSimulatorGpsdCB"));
    m_simulatorGpsdCB->setChecked(true);
    m_simulatorGpsdCB->setToolTip(i18n("Use the simulated GPS site and time source."));

    m_simulatorGpsdStatusL = new QLabel(panel);
    m_simulatorGpsdStatusL->setObjectName(QStringLiteral("essentialSimulatorGpsdStatusL"));
    m_simulatorGpsdStatusL->setWordWrap(true);
    m_simulatorGpsdStatusL->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);

    m_simulatorGuideStateL = stateLabel(QStringLiteral("essentialSimulatorGuideStateL"));

    m_simulatorGuideCB = new QCheckBox(i18n("Use guide corrections"), panel);
    m_simulatorGuideCB->setObjectName(QStringLiteral("essentialSimulatorGuideCB"));
    m_simulatorGuideCB->setChecked(true);
    m_simulatorGuideCB->setToolTip(i18n("Use simulated external guiding corrections."));

    m_simulatorGuideModeCB = new QComboBox(panel);
    m_simulatorGuideModeCB->setObjectName(QStringLiteral("essentialSimulatorGuideModeCB"));
    m_simulatorGuideModeCB->addItems(QStringList { i18n("Looping"), i18n("Guiding"), i18n("Dither") });
    m_simulatorGuideModeCB->setCurrentText(i18n("Guiding"));
    m_simulatorGuideModeCB->setAccessibleName(i18n("Guiding Mode"));

    m_simulatorGuideStatusL = new QLabel(panel);
    m_simulatorGuideStatusL->setObjectName(QStringLiteral("essentialSimulatorGuideStatusL"));
    m_simulatorGuideStatusL->setWordWrap(true);
    m_simulatorGuideStatusL->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);

    auto *cameraControls = new QWidget(m_simulatorControlsW);
    auto *cameraControlsLayout = new QGridLayout(cameraControls);
    cameraControlsLayout->setContentsMargins(0, 0, 0, 0);
    cameraControlsLayout->setHorizontalSpacing(6);
    cameraControlsLayout->setVerticalSpacing(4);
    cameraControlsLayout->addWidget(m_simulatorCoolerCB, 0, 0, 1, 2);
    cameraControlsLayout->addWidget(fieldLabel(i18n("Target temp"), QStringLiteral("essentialSimulatorTargetTempLabelL")), 0,
                                    2);
    cameraControlsLayout->addWidget(m_simulatorCameraTargetTempSB, 0, 3);
    cameraControlsLayout->addWidget(fieldLabel(i18n("Gain"), QStringLiteral("essentialSimulatorGainLabelL")), 1, 0);
    cameraControlsLayout->addWidget(m_simulatorGainSB, 1, 1);
    cameraControlsLayout->addWidget(fieldLabel(i18n("Focus"), QStringLiteral("essentialSimulatorFocusLabelL")), 1, 2);
    cameraControlsLayout->addWidget(m_simulatorFocusSB, 1, 3);

    auto *mountControls = new QWidget(m_simulatorControlsW);
    auto *mountControlsLayout = new QHBoxLayout(mountControls);
    mountControlsLayout->setContentsMargins(0, 0, 0, 0);
    mountControlsLayout->setSpacing(6);
    mountControlsLayout->addWidget(m_simulatorTrackingCB);
    mountControlsLayout->addWidget(m_simulatorMountModeCB, 1);

    auto *guideControls = new QWidget(m_simulatorControlsW);
    auto *guideControlsLayout = new QHBoxLayout(guideControls);
    guideControlsLayout->setContentsMargins(0, 0, 0, 0);
    guideControlsLayout->setSpacing(6);
    guideControlsLayout->addWidget(m_simulatorGuideCB);
    guideControlsLayout->addWidget(m_simulatorGuideModeCB, 1);

    auto *trainTitleL = sectionLabel(i18n("Imaging Optics"), QStringLiteral("essentialSimulatorTrainSectionL"));

    summaryLayout->addWidget(summaryRow(starStudioSymbolicIcon({QStringLiteral("camera-photo-symbolic")},
                                        QStringLiteral(":/categories/camera.svg")),
                                        m_simulatorCameraStateL, m_simulatorCameraStatusL,
                                        QStringLiteral("essentialSimulatorCameraRow")));
    summaryLayout->addWidget(summaryRow(starStudioSymbolicIcon({QStringLiteral("applications-science-symbolic")},
                                        QStringLiteral(":/categories/mount.svg")),
                                        m_simulatorMountStateL, m_simulatorMountStatusL,
                                        QStringLiteral("essentialSimulatorMountRow")));
    summaryLayout->addWidget(summaryRow(starStudioSymbolicIcon({QStringLiteral("view-grid-symbolic")},
                                        QStringLiteral(":/categories/filterwheel.svg")),
                                        trainTitleL, m_simulatorTrainStatusL,
                                        QStringLiteral("essentialSimulatorTrainRow")));
    summaryLayout->addWidget(summaryRow(starStudioSymbolicIcon({QStringLiteral("network-wired-symbolic")},
                                        QStringLiteral(":/icons/star-studio-device-symbolic.svg")),
                                        m_simulatorSiteStateL, m_simulatorGpsdStatusL,
                                        QStringLiteral("essentialSimulatorSiteRow")));
    summaryLayout->addWidget(summaryRow(starStudioSymbolicIcon({QStringLiteral("camera-video-symbolic")},
                                        QStringLiteral(":/icons/star-studio-device-symbolic.svg")),
                                        m_simulatorGuideStateL, m_simulatorGuideStatusL,
                                        QStringLiteral("essentialSimulatorGuideRow")));

    layout->addWidget(sectionLabel(i18n("Camera"), QStringLiteral("essentialSimulatorCameraSectionL")), 0, 0);
    layout->addWidget(cameraControls, 2, 0);
    layout->addWidget(sectionLabel(i18n("Mount"), QStringLiteral("essentialSimulatorMountSectionL")), 4, 0);
    layout->addWidget(mountControls, 6, 0);
    layout->addWidget(sectionLabel(i18n("Imaging Optics"), QStringLiteral("essentialSimulatorTrainControlsSectionL")), 8, 0);
    layout->addWidget(m_simulatorTrainCB, 9, 0);
    layout->addWidget(sectionLabel(i18n("Site"), QStringLiteral("essentialSimulatorSiteSectionL")), 11, 0);
    layout->addWidget(m_simulatorGpsdCB, 13, 0);
    layout->addWidget(sectionLabel(i18n("Guiding"), QStringLiteral("essentialSimulatorGuideSectionL")), 15, 0);
    layout->addWidget(guideControls, 17, 0);
    layout->setColumnStretch(0, 1);

    rightLayout->insertWidget(m_starStudioSessionPanel == nullptr ? 0 : 1, panel);
    rightLayout->setAlignment(panel, Qt::AlignTop);
    m_starStudioEquipmentPanel = panel;

    const auto refresh = [this]
    {
        updateStarStudioEquipmentPanel();
    };
    connect(m_simulatorCoolerCB, &QCheckBox::toggled, this, refresh);
    connect(m_simulatorCameraTargetTempSB, qOverload<double>(&QDoubleSpinBox::valueChanged), this, refresh);
    connect(m_simulatorGainSB, qOverload<int>(&QSpinBox::valueChanged), this, refresh);
    connect(m_simulatorFocusSB, qOverload<int>(&QSpinBox::valueChanged), this, refresh);
    connect(m_simulatorTrackingCB, &QCheckBox::toggled, this, refresh);
    connect(m_simulatorMountModeCB, &QComboBox::currentTextChanged, this, refresh);
    connect(m_simulatorTrainCB, &QComboBox::currentTextChanged, this, refresh);
    connect(m_simulatorGpsdCB, &QCheckBox::toggled, this, refresh);
    connect(m_simulatorGuideCB, &QCheckBox::toggled, this, refresh);
    connect(m_simulatorGuideModeCB, &QComboBox::currentTextChanged, this, refresh);
    connect(m_simulatorControlsB, &QPushButton::toggled, m_simulatorControlsW, &QWidget::setVisible);
    updateStarStudioEquipmentPanel();
}

void Manager::updateStarStudioEquipmentPanel()
{
    const double targetTemp = m_simulatorCameraTargetTempSB->value();
    const bool coolerEnabled = m_simulatorCoolerCB->isChecked();
    m_simulatorCameraTargetTempSB->setEnabled(coolerEnabled);
    const double sensorTemp = coolerEnabled ? targetTemp + 0.2 + m_simulatorGainSB->value() * 0.02
                              : 18.0 + m_simulatorGainSB->value() * 0.05;
    const double cameraNoise = 1.2 + m_simulatorGainSB->value() * 0.12;
    const double focusBlur = std::abs(m_simulatorFocusSB->value() - 50) * 0.04;
    m_simulatorCameraStateL->setText(coolerEnabled ? i18n("Camera Cooling") : i18n("Camera Warm"));
    m_simulatorCameraStatusL->setText(coolerEnabled
                                      ? i18n("Live %1 C - target %2 C - gain %3 - noise %4 e- - focus blur %5 px",
                                              QString::number(sensorTemp, 'f', 1),
                                              QString::number(targetTemp, 'f', 1),
                                              QString::number(m_simulatorGainSB->value()),
                                              QString::number(cameraNoise, 'f', 1),
                                              QString::number(focusBlur, 'f', 1))
                                      : i18n("Live %1 C - cooling off - gain %2 - noise %3 e- - focus blur %4 px",
                                              QString::number(sensorTemp, 'f', 1),
                                              QString::number(m_simulatorGainSB->value()),
                                              QString::number(cameraNoise, 'f', 1),
                                              QString::number(focusBlur, 'f', 1)));

    const bool tracking = m_simulatorTrackingCB->isChecked();
    const QString mountMode = m_simulatorMountModeCB->currentText();
    m_simulatorTrackingCB->setEnabled(mountMode != i18n("Parked"));
    if (mountMode == i18n("Parked"))
    {
        m_simulatorMountStateL->setText(i18n("Parked"));
        m_simulatorMountStatusL->setText(i18n("Tracking paused while parked"));
    }
    else
    {
        const double drift = tracking && mountMode == i18n("Sidereal") ? 0.2 : 8.0;
        m_simulatorMountStateL->setText(!tracking ? i18n("Tracking off")
                                        : mountMode == i18n("Go To") ? i18n("Going to target")
                                        : mountMode == i18n("Manual Move") ? i18n("Manual motion")
                                        : i18n("Tracking"));
        m_simulatorMountStatusL->setText(i18n("Unparked - %1 - drift %2 arcsec/min",
                                              tracking ? mountMode : i18n("tracking off"),
                                              QString::number(drift, 'f', 1)));
    }

    const QHash<QString, QString> trainSummary
    {
        { i18n("Wide refractor + reducer"), i18n("Short focal length train for large nebulae") },
        { i18n("Main OTA native"), i18n("Primary telescope at native focal length") },
        { i18n("SCT + reducer"), i18n("Long focal length train with reduced focal ratio") },
        { i18n("Guide scope"), i18n("Separate guide camera and guide optics") },
        { i18n("Lens + filter wheel"), i18n("Camera lens train with motorized filters") },
        { i18n("Flat calibration"), i18n("Flat panel and cover for calibration frames") },
    };
    m_simulatorTrainStatusL->setText(trainSummary.value(m_simulatorTrainCB->currentText()));

    m_simulatorSiteStateL->setText(m_simulatorGpsdCB->isChecked() ? i18n("Site from GPS") : i18n("Site entered manually"));
    m_simulatorGpsdStatusL->setText(m_simulatorGpsdCB->isChecked()
                                    ? i18n("Live location - 35.7N 139.7E")
                                    : i18n("User setting - 35.7N 139.7E"));

    if (!m_simulatorGuideCB->isChecked())
    {
        m_simulatorGuideModeCB->setEnabled(false);
        m_simulatorGuideStateL->setText(i18n("Guiding Off"));
        m_simulatorGuideStatusL->setText(i18n("No guide corrections"));
        return;
    }

    m_simulatorGuideModeCB->setEnabled(true);
    const QString guideMode = m_simulatorGuideModeCB->currentText();
    const double rms = guideMode == i18n("Guiding") ? 0.38 : guideMode == i18n("Dither") ? 0.72 : 1.10;
    m_simulatorGuideStateL->setText(guideMode == i18n("Dither") ? i18n("Dithering")
                                    : guideMode == i18n("Looping") ? i18n("Looping")
                                    : i18n("Guiding"));
    m_simulatorGuideStatusL->setText(i18n("External input - %1 - RMS %2 px", guideMode, QString::number(rms, 'f', 2)));
}

void Manager::setStarStudioAdvancedVisible(bool visible)
{
    if (visible)
        m_starStudioCompactSize = size();

    toolsWidget->setVisible(visible);
    layoutWidget->setVisible(visible);
    rightLayoutWidget->setVisible(true);
    mountGroup->setVisible(visible);
    focusProgressWidget->setVisible(visible);
    guideManager->setVisible(visible);

    if (advancedEkosB->isChecked() != visible)
    {
        const QSignalBlocker blocker(advancedEkosB);
        advancedEkosB->setChecked(visible);
    }

    splitter->setStretchFactor(0, visible ? 5 : 1);
    splitter->setStretchFactor(1, visible ? 3 : 0);
    splitter->setStretchFactor(2, visible ? 1 : 0);
    splitter->setSizes(visible ? QList<int>({36000, 18000, 7000}) : QList<int>({1, 0, 0}));
    deviceSplitter->setStretchFactor(0, 4);
    deviceSplitter->setStretchFactor(1, 1);
    deviceSplitter->setSizes(QList<int>({36000, 9000}));
    updateStarStudioHeaderForWidth();
    repairWorkspacePriorityAfterResize();

    if (!visible && m_starStudioCompactSize.isValid())
        resize(m_starStudioCompactSize);
}

void Manager::updateStarStudioHeaderForWidth()
{
    const bool compact = width() < 1100;
    globalSearchB->setText(compact ? i18n("Find") : i18n("Find Target"));
    goToTargetB->setText(compact ? i18n("Slew") : i18n("Go To"));
    centerSelectedTargetB->setText(compact ? i18n("Center") : i18n("Center Target"));
    addTargetPlanB->setText(i18n("Plan"));
    openSkyMapB->setText(compact ? i18n("Map") : i18n("Star Map"));
    advancedEkosB->setText(advancedEkosB->isChecked()
                           ? (compact ? i18n("Hide") : i18n("Hide Advanced"))
                           : i18n("Advanced"));
    updateStarStudioTargetSummary();
}

void Manager::showEkosOptions()
{
    QWidget * currentWidget = toolsWidget->currentWidget();

    if (alignModule() && alignModule() == currentWidget)
    {
        KConfigDialog * alignSettings = KConfigDialog::exists("alignsettings");
        if (alignSettings)
        {
            alignSettings->setEnabled(true);
            alignSettings->show();
        }
        return;
    }

    if (guideModule() && guideModule() == currentWidget)
    {
        KConfigDialog::showDialog("guidesettings");
        return;
    }

    if (focusModule() && focusModule() == currentWidget)
    {
        focusModule()->showOptions();
        return;
    }

    if (schedulerModule() == currentWidget)
    {
        KConfigDialog * cDialog = KConfigDialog::exists("schedulersettings");
        if(cDialog)
        {
            cDialog->show();
            cDialog->raise();  // for MacOS
            cDialog->activateWindow(); // for Windows
        }
        return;
    }

    if(captureModule() == currentWidget)
    {
        KConfigDialog * cDialog = KConfigDialog::exists("capturesettings");
        if(cDialog)
        {
            cDialog->show();
            cDialog->raise();  // for MacOS
            cDialog->activateWindow(); // for Windows
        }
        return;
    }

    const bool isAnalyze = (analyzeProcess.get() && analyzeProcess.get() == currentWidget);
    if (isAnalyze)
    {
        if (opsEkos)
        {
            int index = 0;
            if (isAnalyze) index = 1;
            opsEkos->setCurrentIndex(index);
        }
        KConfigDialog * cDialog = KConfigDialog::exists("settings");
        if (cDialog)
        {
            cDialog->setCurrentPage(ekosOptionsWidget);
            cDialog->show();
            cDialog->raise();  // for MacOS
            cDialog->activateWindow(); // for Windows
        }
        return;
    }

    if (ekosOptionsWidget == nullptr)
    {
        optionsB->click();
    }
    else if (KConfigDialog::showDialog("settings"))
    {
        KConfigDialog * cDialog = KConfigDialog::exists("settings");
        if (cDialog)
        {
            cDialog->setCurrentPage(ekosOptionsWidget);
            cDialog->show();
            cDialog->raise();  // for MacOS
            cDialog->activateWindow(); // for Windows
        }
    }
}

void Manager::updateDebugInterfaces()
{
    KSUtils::Logging::SyncFilterRules();

    for (auto &device : INDIListener::devices())
    {
        auto debugProp = device->getProperty("DEBUG");
        if (!debugProp)
            continue;

        auto debugSP = debugProp.getSwitch();

        // Check if the debug interface matches the driver device class
        if ( ( opsLogs->getINDIDebugInterface() & device->getDriverInterface() ) &&
                debugSP->sp[0].s != ISS_ON)
        {
            debugSP->at(0)->setState(ISS_ON);
            debugSP->at(1)->setState(ISS_OFF);
            device->sendNewProperty(debugSP);
            appendLogText(i18n("Enabling debug logging for %1...", device->getDeviceName()));
        }
        else if ( !( opsLogs->getINDIDebugInterface() & device->getDriverInterface() ) &&
                  debugSP->sp[0].s != ISS_OFF)
        {
            debugSP->at(0)->setState(ISS_OFF);
            debugSP->at(1)->setState(ISS_ON);
            device->sendNewProperty(debugSP);
            appendLogText(i18n("Disabling debug logging for %1...", device->getDeviceName()));
        }

        if (opsLogs->isINDISettingsChanged())
            device->setConfig(SAVE_CONFIG);
    }
}

void Manager::watchDebugProperty(INDI::Property prop)
{
    if (prop.isNameMatch("DEBUG"))
    {
        auto svp = prop.getSwitch();

        ISD::GenericDevice * deviceInterface = qobject_cast<ISD::GenericDevice *>(sender());

        // We don't process pure general interfaces
        if (deviceInterface->getDriverInterface() == INDI::BaseDevice::GENERAL_INTERFACE)
            return;

        // If debug was turned off, but our logging policy requires it then turn it back on.
        // We turn on debug logging if AT LEAST one driver interface is selected by the logging settings
        if (svp->s == IPS_OK && svp->sp[0].s == ISS_OFF &&
                (opsLogs->getINDIDebugInterface() & deviceInterface->getDriverInterface()))
        {
            svp->sp[0].s = ISS_ON;
            svp->sp[1].s = ISS_OFF;
            deviceInterface->sendNewProperty(svp);
            appendLogText(i18n("Re-enabling debug logging for %1...", deviceInterface->getDeviceName()));
        }
        // To turn off debug logging, NONE of the driver interfaces should be enabled in logging settings.
        // For example, if we have CCD+FilterWheel device and CCD + Filter Wheel logging was turned on in
        // the log settings, then if the user turns off only CCD logging, the debug logging is NOT
        // turned off until he turns off Filter Wheel logging as well.
        else if (svp->s == IPS_OK && svp->sp[0].s == ISS_ON
                 && !(opsLogs->getINDIDebugInterface() & deviceInterface->getDriverInterface()))
        {
            svp->sp[0].s = ISS_OFF;
            svp->sp[1].s = ISS_ON;
            deviceInterface->sendNewProperty(svp);
            appendLogText(i18n("Re-disabling debug logging for %1...", deviceInterface->getDeviceName()));
        }
    }
}

void Manager::announceEvent(const QString &message, KSNotification::EventSource source, KSNotification::EventType event)
{
    ekosLiveClient.get()->message()->sendEvent(message, source, event);
}

void Manager::connectModules()
{
    // Dark Library
    connect(DarkLibrary::Instance(), &DarkLibrary::newImage, ekosLiveClient.get()->media(),
            &EkosLive::Media::sendDarkLibraryData, Qt::UniqueConnection);
    connect(DarkLibrary::Instance(), &DarkLibrary::trainChanged, ekosLiveClient.get()->message(),
            &EkosLive::Message::sendTrainProfiles, Qt::UniqueConnection);
    connect(DarkLibrary::Instance(), &DarkLibrary::newFrame, ekosLiveClient.get()->media(), &EkosLive::Media::sendModuleFrame,
            Qt::UniqueConnection);
    connect(DarkLibrary::Instance(), &DarkLibrary::settingsUpdated, ekosLiveClient.get()->message(),
            &EkosLive::Message::sendGuideSettings, Qt::UniqueConnection);

    // Guide <---> Capture connections
    if (captureProcess && guideProcess)
    {
        //        captureProcess.get()->disconnect(guideProcess.get());
        //        guideProcess.get()->disconnect(captureProcess.get());

        // Guide Limits
        connect(guideModule(), &Ekos::Guide::newStatus, captureModule(), &Ekos::Capture::setGuideStatus,
                Qt::UniqueConnection);
        connect(guideModule(), &Ekos::Guide::newAxisDelta, captureModule(), &Ekos::Capture::setGuideDeviation,
                Qt::UniqueConnection);

        // Dithering
        connect(captureModule(), &Ekos::Capture::dither, guideModule(), &Ekos::Guide::dither, Qt::UniqueConnection);
        connect(captureModule(), &Ekos::Capture::resetNonGuidedDither, guideModule(), &Ekos::Guide::resetNonGuidedDither,
                Qt::UniqueConnection);

        // Guide Head
        connect(captureModule(), &Ekos::Capture::suspendGuiding, guideModule(), &Ekos::Guide::suspend,
                Qt::UniqueConnection);
        connect(captureModule(), &Ekos::Capture::resumeGuiding, guideModule(), &Ekos::Guide::resume,
                Qt::UniqueConnection);
        connect(guideModule(), &Ekos::Guide::guideChipUpdated, captureModule(), &Ekos::Capture::setGuideChip,
                Qt::UniqueConnection);

        // Meridian Flip
        connect(captureModule(), &Ekos::Capture::meridianFlipStarted, guideModule(), &Ekos::Guide::abort,
                Qt::UniqueConnection);
        connect(captureModule(), &Ekos::Capture::guideAfterMeridianFlip, guideModule(),
                &Ekos::Guide::guideAfterMeridianFlip, Qt::UniqueConnection);
    }

    // Guide <---> Mount connections
    if (guideProcess && mountProcess)
    {
        // Parking
        connect(mountModule(), &Ekos::Mount::newStatus, guideModule(), &Ekos::Guide::setMountStatus,
                Qt::UniqueConnection);
        connect(mountModule(), &Ekos::Mount::newCoords, guideModule(), &Ekos::Guide::setMountCoords,
                Qt::UniqueConnection);

    }

    // Focus <---> Guide connections
    if (guideProcess && focusProcess)
    {
        // Suspend
        connect(focusModule(), &Ekos::FocusModule::suspendGuiding, guideModule(), &Ekos::Guide::suspend,
                Qt::UniqueConnection);
        connect(focusModule(), &Ekos::FocusModule::resumeGuiding, guideModule(), &Ekos::Guide::resume,
                Qt::UniqueConnection);
    }

    // Capture <---> Focus connections
    if (captureProcess && focusProcess)
    {
        // Check focus HFR value and if above threshold parameter, run autoFocus
        connect(captureModule(), &Ekos::Capture::checkFocus, focusModule(), &Ekos::FocusModule::checkFocus,
                Qt::UniqueConnection);

        // Run autoFocus
        connect(captureProcess.get(), &Ekos::Capture::runAutoFocus, focusModule(), &Ekos::FocusModule::runAutoFocus,
                Qt::UniqueConnection);

        // Reset Frame
        connect(captureModule(), &Ekos::Capture::resetFocusFrame, focusModule(), &Ekos::FocusModule::resetFrame,
                Qt::UniqueConnection);

        // Abort Focus
        connect(captureModule(), &Ekos::Capture::abortFocus, focusModule(), &Ekos::FocusModule::abort, Qt::UniqueConnection);

        // New Focus Status
        connect(focusModule(), &Ekos::FocusModule::newStatus, captureModule(), &Ekos::Capture::setFocusStatus,
                Qt::UniqueConnection);

        // Perform adaptive focus
        connect(captureModule(), &Ekos::Capture::adaptiveFocus, focusModule(), &Ekos::FocusModule::adaptiveFocus,
                Qt::UniqueConnection);

        // New Adaptive Focus Status
        connect(focusModule(), &Ekos::FocusModule::focusAdaptiveComplete, captureModule(), &Ekos::Capture::focusAdaptiveComplete,
                Qt::UniqueConnection);

        // New Focus HFR
        connect(focusModule(), &Ekos::FocusModule::newHFR, captureModule(), &Ekos::Capture::setHFR, Qt::UniqueConnection);

        // New Focus temperature delta
        connect(focusModule(), &Ekos::FocusModule::newFocusTemperatureDelta, captureModule(),
                &Ekos::Capture::setFocusTemperatureDelta, Qt::UniqueConnection);

        // User requested AF
        connect(focusModule(), &Ekos::FocusModule::inSequenceAF, captureModule(),
                &Ekos::Capture::inSequenceAFRequested, Qt::UniqueConnection);

        // Meridian Flip
        connect(captureModule(), &Ekos::Capture::meridianFlipStarted, focusModule(), &Ekos::FocusModule::meridianFlipStarted,
                Qt::UniqueConnection);
    }

    // Capture <---> Align connections
    if (captureProcess && alignProcess)
    {
        // Alignment flag
        connect(alignModule(), &Ekos::Align::newStatus, captureModule(), &Ekos::Capture::setAlignStatus,
                Qt::UniqueConnection);
        connect(alignModule(), &Ekos::Align::newStatus, this, &Manager::handleStarStudioAlignStatus,
                Qt::UniqueConnection);
        // Solver data
        connect(alignModule(), &Ekos::Align::newSolverResults, captureModule(),  &Ekos::Capture::setAlignResults,
                Qt::UniqueConnection);
        // Capture Status
        connect(captureModule(), &Ekos::Capture::newStatus, alignModule(), &Ekos::Align::setCaptureStatus,
                Qt::UniqueConnection);
    }

    // Capture <---> Mount connections
    if (captureProcess && mountProcess)
    {
        // Register both modules since both are now created and ready
        // In case one module misses the DBus signal, then it will be correctly initialized.
        captureModule()->registerNewModule("Mount");
        mountModule()->registerNewModule("Capture");

        // Meridian Flip states
        connect(captureModule(), &Ekos::Capture::meridianFlipStarted, mountModule(), &Ekos::Mount::suspendAltLimits,
                Qt::UniqueConnection);
        connect(captureModule(), &Ekos::Capture::guideAfterMeridianFlip, mountModule(), &Ekos::Mount::resumeAltLimits,
                Qt::UniqueConnection);

        // Mount Status
        connect(mountModule(), &Ekos::Mount::newStatus, captureModule(), &Ekos::Capture::setMountStatus,
                Qt::UniqueConnection);
    }

    // Optical Train Manager ---> EkosLive connections
    if (ekosLiveClient)
    {
        connect(OpticalTrainManager::Instance(), &OpticalTrainManager::updated, ekosLiveClient->message(),
                &EkosLive::Message::sendTrains, Qt::UniqueConnection);
        connect(OpticalTrainManager::Instance(), &OpticalTrainManager::configurationRequested, ekosLiveClient->message(),
                &EkosLive::Message::requestOpticalTrains, Qt::UniqueConnection);
    }

    // Capture <---> EkosLive connections
    if (captureProcess && ekosLiveClient)
    {
        //captureProcess.get()->disconnect(ekosLiveClient.get()->message());

        connect(captureModule(), &Ekos::Capture::dslrInfoRequested, ekosLiveClient.get()->message(),
                &EkosLive::Message::requestDSLRInfo, Qt::UniqueConnection);
        connect(captureModule(), &Ekos::Capture::sequenceChanged, ekosLiveClient.get()->message(),
                &EkosLive::Message::sendCaptureSequence, Qt::UniqueConnection);
        connect(captureModule(), &Ekos::Capture::settingsUpdated, ekosLiveClient.get()->message(),
                &EkosLive::Message::sendCaptureSettings, Qt::UniqueConnection);
        connect(captureModule(), &Ekos::Capture::newLocalPreview, ekosLiveClient.get()->message(),
                &EkosLive::Message::sendPreviewLabel, Qt::UniqueConnection);
        connect(captureModule(), &Ekos::Capture::trainChanged, ekosLiveClient.get()->message(),
                &EkosLive::Message::sendTrainProfiles, Qt::UniqueConnection);
    }

    // Focus <---> Align connections
    if (focusProcess && alignProcess)
    {
        connect(focusModule()->mainFocuser().get(), &Ekos::Focus::newStatus, alignModule(), &Ekos::Align::setFocusStatus,
                Qt::UniqueConnection);
    }

    // Focus <---> Mount connections
    if (focusProcess && mountProcess)
    {
        connect(mountModule(), &Ekos::Mount::newStatus, focusModule(), &Ekos::FocusModule::setMountStatus, Qt::UniqueConnection);
        connect(mountModule(), &Ekos::Mount::newCoords, focusModule(), &Ekos::FocusModule::setMountCoords, Qt::UniqueConnection);
    }

    // Mount <---> Align connections
    if (mountProcess && alignProcess)
    {
        connect(mountModule(), &Ekos::Mount::newStatus, alignModule(), &Ekos::Align::setMountStatus,
                Qt::UniqueConnection);
        connect(mountModule(), &Ekos::Mount::newTarget,  alignModule(), &Ekos::Align::setTarget,
                Qt::UniqueConnection);
        connect(mountModule(), &Ekos::Mount::newCoords,  alignModule(), &Ekos::Align::setTelescopeCoordinates,
                Qt::UniqueConnection);
        connect(alignModule(), &Ekos::Align::newPAAStage, mountModule(), &Ekos::Mount::paaStageChanged,
                Qt::UniqueConnection);
    }

    // Mount <---> Guide connections
    if (mountProcess && guideProcess)
    {
        connect(mountModule(), &Ekos::Mount::pierSideChanged, guideModule(), &Ekos::Guide::setPierSide,
                Qt::UniqueConnection);
    }

    // Align <--> EkosLive connections
    if (alignProcess && ekosLiveClient)
    {
        //        alignProcess.get()->disconnect(ekosLiveClient.get()->message());
        //        alignProcess.get()->disconnect(ekosLiveClient.get()->media());

        connect(alignModule(), &Ekos::Align::newStatus, ekosLiveClient.get()->message(), &EkosLive::Message::setAlignStatus,
                Qt::UniqueConnection);
        connect(alignModule(), &Ekos::Align::newSolution, ekosLiveClient.get()->message(),
                &EkosLive::Message::setAlignSolution, Qt::UniqueConnection);
        connect(alignModule()->polarAlignmentAssistant(), &Ekos::PolarAlignmentAssistant::newPAHStage,
                ekosLiveClient.get()->message(), &EkosLive::Message::setPAHStage,
                Qt::UniqueConnection);
        connect(alignModule()->polarAlignmentAssistant(), &Ekos::PolarAlignmentAssistant::newPAHMessage,
                ekosLiveClient.get()->message(),
                &EkosLive::Message::setPAHMessage, Qt::UniqueConnection);
        connect(alignModule()->polarAlignmentAssistant(), &Ekos::PolarAlignmentAssistant::PAHEnabled,
                ekosLiveClient.get()->message(), &EkosLive::Message::setPAHEnabled,
                Qt::UniqueConnection);
        connect(alignModule()->polarAlignmentAssistant(), &Ekos::PolarAlignmentAssistant::polarResultUpdated,
                ekosLiveClient.get()->message(),
                &EkosLive::Message::setPolarResults, Qt::UniqueConnection);
        connect(alignModule()->polarAlignmentAssistant(), &Ekos::PolarAlignmentAssistant::updatedErrorsChanged,
                ekosLiveClient.get()->message(),
                &EkosLive::Message::setUpdatedErrors, Qt::UniqueConnection);
        connect(alignModule()->polarAlignmentAssistant(), &Ekos::PolarAlignmentAssistant::newCorrectionVector,
                ekosLiveClient.get()->media(),
                &EkosLive::Media::setCorrectionVector, Qt::UniqueConnection);

        connect(alignModule(), &Ekos::Align::newImage, ekosLiveClient.get()->media(), &EkosLive::Media::sendModuleFrame,
                Qt::UniqueConnection);
        connect(alignModule(), &Ekos::Align::newFrame, ekosLiveClient.get()->media(), &EkosLive::Media::sendUpdatedFrame,
                Qt::UniqueConnection);

        connect(alignModule(), &Ekos::Align::settingsUpdated, ekosLiveClient.get()->message(),
                &EkosLive::Message::sendAlignSettings, Qt::UniqueConnection);

        connect(alignModule(), &Ekos::Align::trainChanged, ekosLiveClient.get()->message(),
                &EkosLive::Message::sendTrainProfiles, Qt::UniqueConnection);

        connect(alignModule(), &Ekos::Align::manualRotatorChanged, ekosLiveClient.get()->message(),
                &EkosLive::Message::sendManualRotatorStatus, Qt::UniqueConnection);
    }

    // Focus <--> EkosLive Connections
    if (focusProcess && ekosLiveClient)
    {
        connect(focusModule()->mainFocuser().get(), &Ekos::Focus::settingsUpdated, ekosLiveClient.get()->message(),
                &EkosLive::Message::sendFocusSettings, Qt::UniqueConnection);

        connect(focusModule()->mainFocuser().get(), &Ekos::Focus::newImage, ekosLiveClient.get()->media(),
                &EkosLive::Media::sendModuleFrame,
                Qt::UniqueConnection);

        connect(focusModule()->mainFocuser().get(), &Ekos::Focus::trainChanged, ekosLiveClient.get()->message(),
                &EkosLive::Message::sendTrainProfiles,
                Qt::UniqueConnection);

        connect(focusModule()->mainFocuser().get(), &Ekos::Focus::autofocusAborted,
                ekosLiveClient.get()->message(), &EkosLive::Message::autofocusAborted, Qt::UniqueConnection);
    }

    // Guide <--> EkosLive Connections
    if (guideProcess && ekosLiveClient)
    {
        connect(guideModule(), &Ekos::Guide::settingsUpdated, ekosLiveClient.get()->message(),
                &EkosLive::Message::sendGuideSettings, Qt::UniqueConnection);

        connect(guideModule(), &Ekos::Guide::trainChanged, ekosLiveClient.get()->message(),
                &EkosLive::Message::sendTrainProfiles, Qt::UniqueConnection);

        connect(guideModule(), &Ekos::Guide::newImage, ekosLiveClient.get()->media(), &EkosLive::Media::sendModuleFrame,
                Qt::UniqueConnection);
    }

    // Analyze connections.
    if (analyzeProcess)
    {
        // Scheduler <---> Analyze
        connect(schedulerModule(), &Ekos::Scheduler::jobStarted,
                analyzeProcess.get(), &Ekos::Analyze::schedulerJobStarted, Qt::UniqueConnection);
        connect(schedulerModule(), &Ekos::Scheduler::jobEnded,
                analyzeProcess.get(), &Ekos::Analyze::schedulerJobEnded, Qt::UniqueConnection);
        connect(schedulerModule(), &Ekos::Scheduler::targetDistance,
                analyzeProcess.get(), &Ekos::Analyze::newTargetDistance,  Qt::UniqueConnection);

        // Capture <---> Analyze
        if (captureProcess)
        {
            connect(captureModule(), &Ekos::Capture::captureComplete,
                    analyzeProcess.get(), &Ekos::Analyze::captureComplete, Qt::UniqueConnection);
            connect(captureModule(), &Ekos::Capture::captureStarting,
                    analyzeProcess.get(), &Ekos::Analyze::captureStarting, Qt::UniqueConnection);
            connect(captureModule(), &Ekos::Capture::captureAborted,
                    analyzeProcess.get(), &Ekos::Analyze::captureAborted, Qt::UniqueConnection);
#if 0
            // Meridian Flip
            connect(captureModule(), &Ekos::Capture::meridianFlipStarted,
                    analyzeProcess.get(), &Ekos::Analyze::meridianFlipStarted, Qt::UniqueConnection);
            connect(captureModule(), &Ekos::Capture::meridianFlipCompleted,
                    analyzeProcess.get(), &Ekos::Analyze::meridianFlipComplete, Qt::UniqueConnection);
#endif
        }

        // Guide <---> Analyze
        if (guideProcess)
        {
            connect(guideModule(), &Ekos::Guide::newStatus,
                    analyzeProcess.get(), &Ekos::Analyze::guideState, Qt::UniqueConnection);

            connect(guideModule(), &Ekos::Guide::guideStats,
                    analyzeProcess.get(), &Ekos::Analyze::guideStats, Qt::UniqueConnection);
        }
    }


    // Focus <---> Analyze connections
    if (focusProcess && analyzeProcess)
    {
        connect(focusModule()->mainFocuser().get(), &Ekos::Focus::autofocusComplete,
                analyzeProcess.get(), &Ekos::Analyze::autofocusComplete, Qt::UniqueConnection);
        connect(focusModule()->mainFocuser().get(), &Ekos::Focus::adaptiveFocusComplete,
                analyzeProcess.get(), &Ekos::Analyze::adaptiveFocusComplete, Qt::UniqueConnection);
        connect(focusModule()->mainFocuser().get(), &Ekos::Focus::autofocusStarting,
                analyzeProcess.get(), &Ekos::Analyze::autofocusStarting, Qt::UniqueConnection);
        connect(focusModule()->mainFocuser().get(), &Ekos::Focus::autofocusAborted,
                analyzeProcess.get(), &Ekos::Analyze::autofocusAborted, Qt::UniqueConnection);
        connect(focusModule()->mainFocuser().get(), &Ekos::Focus::newFocusTemperatureDelta,
                analyzeProcess.get(), &Ekos::Analyze::newTemperature, Qt::UniqueConnection);
    }

    // Align <---> Analyze connections
    if (alignProcess && analyzeProcess)
    {
        connect(alignModule(), &Ekos::Align::newStatus,
                analyzeProcess.get(), &Ekos::Analyze::alignState, Qt::UniqueConnection);

    }

    // Mount <---> Analyze connections
    if (mountProcess && analyzeProcess)
    {
        connect(mountModule(), &Ekos::Mount::newStatus,
                analyzeProcess.get(), &Ekos::Analyze::mountState, Qt::UniqueConnection);
        connect(mountModule(), &Ekos::Mount::newCoords,
                analyzeProcess.get(), &Ekos::Analyze::mountCoords, Qt::UniqueConnection);
        connect(mountModule()->getMeridianFlipState().get(), &Ekos::MeridianFlipState::newMountMFStatus,
                analyzeProcess.get(), &Ekos::Analyze::mountFlipStatus, Qt::UniqueConnection);
    }
}

void Manager::setEkosLiveConnected(bool enabled)
{
    ekosLiveClient.get()->setConnected(enabled);
}

void Manager::setEkosLiveConfig(bool rememberCredentials, bool autoConnect)
{
    ekosLiveClient.get()->setConfig(rememberCredentials, autoConnect);
}

void Manager::setEkosLiveUser(const QString &username, const QString &password)
{
    ekosLiveClient.get()->setUser(username, password);
}

bool Manager::ekosLiveStatus()
{
    return ekosLiveClient.get()->isConnected();
}

bool Manager::checkUniqueBinaryDriver(const QSharedPointer<DriverInfo> &primaryDriver,
                                      const QSharedPointer<DriverInfo> &secondaryDriver)
{
    if (!primaryDriver || !secondaryDriver)
        return false;

    return (primaryDriver->getExecutable() == secondaryDriver->getExecutable() &&
            primaryDriver->getAuxInfo().value("mdpd", false).toBool() == true);
}

void Manager::restartDriver(const QString &deviceName)
{
    qCInfo(KSTARS_EKOS) << "Restarting driver" << deviceName;
    if (m_LocalMode)
    {
        for (auto &oneDevice : INDIListener::devices())
        {
            if (oneDevice->getDeviceName() == deviceName)
            {
                DriverManager::Instance()->restartDriver(oneDevice->getDriverInfo());
                break;
            }
        }
    }
    else
        INDI::WebManager::restartDriver(m_CurrentProfile, deviceName);
}

void Manager::setEkosLoggingEnabled(const QString &name, bool enabled)
{
    // LOGGING, FILE, DEFAULT are exclusive, so one of them must be SET to TRUE
    if (name == "LOGGING")
    {
        Options::setDisableLogging(!enabled);
        if (!enabled)
            KSUtils::Logging::Disable();
    }
    else if (name == "FILE")
    {
        Options::setLogToFile(enabled);
        if (enabled)
            KSUtils::Logging::UseFile();
    }
    else if (name == "DEFAULT")
    {
        Options::setLogToDefault(enabled);
        if (enabled)
            KSUtils::Logging::UseDefault();
    }
    // VERBOSE should be set to TRUE if INDI or Ekos logging is selected.
    else if (name == "VERBOSE")
    {
        Options::setVerboseLogging(enabled);
        KSUtils::Logging::SyncFilterRules();
    }
    // Toggle INDI Logging
    else if (name == "INDI")
    {
        Options::setINDILogging(enabled);
        KSUtils::Logging::SyncFilterRules();
    }
    else if (name == "FITS")
    {
        Options::setFITSLogging(enabled);
        KSUtils::Logging::SyncFilterRules();
    }
    else if (name == "CAPTURE")
    {
        Options::setCaptureLogging(enabled);
        Options::setINDICCDLogging(enabled);
        Options::setINDIFilterWheelLogging(enabled);
        KSUtils::Logging::SyncFilterRules();
    }
    else if (name == "FOCUS")
    {
        Options::setFocusLogging(enabled);
        Options::setINDIFocuserLogging(enabled);
        KSUtils::Logging::SyncFilterRules();
    }
    else if (name == "GUIDE")
    {
        Options::setGuideLogging(enabled);
        Options::setINDICCDLogging(enabled);
        KSUtils::Logging::SyncFilterRules();
    }
    else if (name == "ALIGNMENT")
    {
        Options::setAlignmentLogging(enabled);
        KSUtils::Logging::SyncFilterRules();
    }
    else if (name == "MOUNT")
    {
        Options::setMountLogging(enabled);
        Options::setINDIMountLogging(enabled);
        KSUtils::Logging::SyncFilterRules();
    }
    else if (name == "SCHEDULER")
    {
        Options::setSchedulerLogging(enabled);
        KSUtils::Logging::SyncFilterRules();
    }
    else if (name == "OBSERVATORY")
    {
        Options::setObservatoryLogging(enabled);
        KSUtils::Logging::SyncFilterRules();
    }
}

void Manager::acceptPortSelection()
{
    if (m_PortSelector)
        m_PortSelector->accept();
}

void Manager::setPortSelectionComplete()
{
    if (m_CurrentProfile->portSelector)
    {
        // Turn off port selector
        m_CurrentProfile->portSelector = false;
        KStarsData::Instance()->userdb()->SaveProfile(m_CurrentProfile);
    }

    if (m_CurrentProfile->autoConnect)
        connectDevices();
}

void Manager::activateModule(const QString &name, bool popup)
{
    auto child = toolsWidget->findChild<QWidget *>(name);
    if (child)
    {
        toolsWidget->setCurrentWidget(child);
        if (popup)
        {
            raise();
            activateWindow();
            showNormal();
        }
    }
}

void Manager::createModulesForDevice(const QSharedPointer<ISD::GenericDevice> &device)
{
    if (device->isConnected())
    {
        if (device->getDriverInterface() & INDI::BaseDevice::CCD_INTERFACE)
        {
            initCapture();
            initFocus();
            initAlign();
            initGuide();
        }
        if (device->getDriverInterface() & INDI::BaseDevice::FILTER_INTERFACE)
        {
            initCapture();
            initFocus();
            initAlign();
        }
        if (device->getDriverInterface() & INDI::BaseDevice::FOCUSER_INTERFACE)
            initFocus();
        if (device->getDriverInterface() & INDI::BaseDevice::TELESCOPE_INTERFACE)
        {
            initCapture();
            initAlign();
            initGuide();
            initMount();
        }
        if (device->getDriverInterface() & INDI::BaseDevice::ROTATOR_INTERFACE)
        {
            initCapture();
            initAlign();
        }
        if (device->getDriverInterface() & INDI::BaseDevice::DOME_INTERFACE)
        {
            initCapture();
            initAlign();
            initObservatory();
        }
        if (device->getDriverInterface() & INDI::BaseDevice::WEATHER_INTERFACE)
        {
            initFocus();
            initObservatory();
        }
        if (device->getDriverInterface() & INDI::BaseDevice::DUSTCAP_INTERFACE)
        {
            initCapture();
        }
        if (device->getDriverInterface() & INDI::BaseDevice::LIGHTBOX_INTERFACE)
        {
            initCapture();
        }
        if (device->getDriverInterface() & INDI::BaseDevice::GPS_INTERFACE)
        {
            initMount();
        }
#if KSTARS_HAS_INDI_PAC_INTERFACE
        if (device->getDriverInterface() & INDI::BaseDevice::PAC_INTERFACE)
        {
            initAlign();
        }
#endif
    }
}

void Manager::setDeviceReady()
{
    auto device = static_cast<ISD::GenericDevice*>(sender());

    // Check if ALL our devices are ready.
    // Ready indicates that all properties have been defined.
    if (isINDIReady() == false)
    {
        if (device)
        {

            if (device->isConnected() == false && m_CurrentProfile->autoConnect)
            {
                // Do we have port selector checked?
                if (m_CurrentProfile->portSelector)
                {
                    // If port selector was not initialized, kick off the timer
                    // so we can check if all devices should be connected.
                    // Otherwise, if port selector is started, then let user
                    // select ports first and then manually connect time.
                    if (!m_PortSelector)
                        m_PortSelectorTimer.start();
                }
                else
                {
                    qCInfo(KSTARS_EKOS) << "Connecting to" << device->getDeviceName();
                    device->Connect();
                }
            }
            else
                qCInfo(KSTARS_EKOS) << device->getDeviceName() << "is connected and ready.";
        }

        if (m_ekosStatus != Ekos::Success)
            return;
    }
    // Some device (e.g. Toupcam) can take some time after connecting to fully define
    // all their properties, so we need to wait until all properties are defined before
    // we issue a load config
    else if (device && Options::neverLoadConfig() == false)
    {
        // If device is ready, and is connected, and config was not loaded, then load it now.
        if (device && device->isConnected() && device->wasConfigLoaded() == false)
        {
            INDIConfig tConfig = Options::loadConfigOnConnection() ? LOAD_LAST_CONFIG : LOAD_DEFAULT_CONFIG;

            for (auto &oneDevice : INDIListener::devices())
            {
                if (oneDevice == device)
                {
                    connect(device, &ISD::GenericDevice::propertyUpdated, this, &Ekos::Manager::watchDebugProperty, Qt::UniqueConnection);

                    auto configProp = device->getBaseDevice().getSwitch("CONFIG_PROCESS");
                    if (configProp && configProp.getState() == IPS_IDLE)
                        device->setConfig(tConfig);
                    break;
                }
            }
        }
    }

    // If port selector is active, then do not show optical train dialog unless it is dismissed first.
    if (m_DriverDevicesCount <= 0 && (m_CurrentProfile->portSelector == false || !m_PortSelector))
    {
        // Phase 1: Create Ekos modules for any newly-ready device.
        // m_syncedDevices guards this so each device only triggers module creation once.
        // Track whether any new module was actually created so Phase 2 knows whether
        // a full re-sweep is necessary.
        bool newModuleCreated = false;
        for (auto &oneDevice : INDIListener::devices())
        {
            if (oneDevice->isConnected() && oneDevice->isReady() &&
                    !m_syncedDevices.contains(oneDevice->getDeviceName()))
            {
                m_syncedDevices.insert(oneDevice->getDeviceName());
                createModulesForDevice(oneDevice);
                newModuleCreated = true;
            }
        }

        // Phase 2: Bind devices to modules.
        // If a new module was just created we must sweep ALL ready devices so that
        // devices that were already synced (and therefore skipped in Phase 1) are
        // also bound to the brand-new module.
        // If no new module was created, only bind the single device that just became
        // ready — this avoids the O(N²) log spam where every device-ready event
        // re-logs "Binding device to modules" for all N devices.
        if (newModuleCreated)
        {
            for (auto &oneDevice : INDIListener::devices())
            {
                if (oneDevice->isConnected() && oneDevice->isReady())
                    bindDeviceToModules(oneDevice);
            }
        }
        else
        {
            // Only the device that triggered setDeviceReady() needs binding.
            auto senderDevice = static_cast<ISD::GenericDevice *>(sender());
            if (senderDevice)
            {
                QSharedPointer<ISD::GenericDevice> sharedDevice;
                if (INDIListener::findDevice(senderDevice->getDeviceName(), sharedDevice))
                    bindDeviceToModules(sharedDevice);
            }
        }

        // Set the profile for OpticalTrainManager only once after all devices have been processed.
        OpticalTrainManager::Instance()->setProfile(m_CurrentProfile);
        updateStarStudioDevicePanel();
    }
}

void Manager::createFilterManager(ISD::FilterWheel *device)
{
    auto name = device->getDeviceName();
    if (m_FilterManagers.contains(name) == false)
    {
        QSharedPointer<FilterManager> newFM(new FilterManager());
        newFM->setFilterWheel(device);
        m_FilterManagers.insert(name, std::move(newFM));
    }
    else
        m_FilterManagers[name]->setFilterWheel(device);

}

bool Manager::getFilterManager(const QString &name, QSharedPointer<FilterManager> &fm)
{
    if (m_FilterManagers.contains(name))
    {
        fm = m_FilterManagers[name];
        return true;
    }
    return false;
}

bool Manager::getFilterManager(QSharedPointer<FilterManager> &fm)
{
    if (m_FilterManagers.size() > 0)
    {
        fm = m_FilterManagers.values()[0];
        return true;
    }
    return false;
}

void Manager::createRotatorController(ISD::Rotator *device)
{
    auto Name = device->getDeviceName();
    if (m_RotatorControllers.contains(Name) == false)
    {
        QSharedPointer<RotatorSettings> newRC(new RotatorSettings(nullptr));
        // Properties are fetched in RotatorSettings::initRotator!
        m_RotatorControllers[Name] = newRC;
    }
}

bool Manager::getRotatorController(const QString &Name, QSharedPointer<RotatorSettings> &rs)
{
    if (m_RotatorControllers.contains(Name))
    {
        rs = m_RotatorControllers[Name];
        return true;
    }
    return false;
}

bool Manager::existRotatorController()
{
    return (!m_RotatorControllers.empty());
}

void Manager::setFITSfromFile(bool previewFromFile)
{
    if (previewFromFile && !FITSfromFile)
    {
        // Prevent preview from Capture module
        QObject::disconnect(captureModule(), &Ekos::Capture::newImage, this, &Ekos::Manager::updateCaptureProgress);
        FITSfromFile = previewFromFile;
        appendLogText(i18n("Preview source set to external"));
    }
    else if (!previewFromFile && FITSfromFile)
    {
        // Reset preview from Capture module
        QObject::connect(captureModule(), &Ekos::Capture::newImage, this, &Ekos::Manager::updateCaptureProgress);
        FITSfromFile = previewFromFile;
        appendLogText(i18n("Preview source reset to internal"));
    }
}

void Manager::previewFile(QString filePath)
{
    capturePreview->updateJobPreview(filePath);
    appendLogText(i18n("Received external preview file"));
}

void Manager::publishWorkspaceView(WorkspaceSession::Source source, const QSharedPointer<FITSView> &view)
{
    if (m_workspaceSession == nullptr || view.isNull())
        return;

    m_workspaceSession->publishView(source, view);
    if (source == WorkspaceSession::Source::Focus && view->imageData() != nullptr)
    {
        m_workspaceSession->setFocusOverlay(WorkspaceSession::FocusOverlayState
        {
            .trackingBoxEnabled = view->isTrackingBoxEnabled(),
            .trackingBox = view->getTrackingBox(),
            .starsEnabled = view->imageData()->getDetectedStars() > 0,
            .starsHfrEnabled = view->imageData()->getDetectedStars() > 0,
        });
    }
    else if (source == WorkspaceSession::Source::Align && view->imageData() != nullptr)
    {
        m_workspaceSession->setAlignOverlay(WorkspaceSession::AlignOverlayState
        {
            .crosshairEnabled = true,
            .eqGridEnabled = view->imageData()->hasWCS(),
            .objectsEnabled = view->imageData()->hasWCS(),
        });
    }
    else if (source == WorkspaceSession::Source::Guide && view->imageData() != nullptr)
    {
        m_workspaceSession->setGuideOverlay(WorkspaceSession::GuideOverlayState
        {
            .trackingBoxEnabled = view->isTrackingBoxEnabled(),
            .trackingBox = view->getTrackingBox(),
        });
    }

    const auto currentSource = workspaceSourceForWidget(toolsWidget->currentWidget());
    if (currentSource != source)
        return;

    m_workspaceSession->activateSource(source);

    auto * const summaryPreview = getSummaryPreview();
    if (summaryPreview == nullptr)
        return;

    m_workspaceSession->applyTo(source, summaryPreview);
}

std::optional<WorkspaceSession::Source> Manager::workspaceSourceForWidget(const QWidget *widget)
{
    if (widget == captureModule())
        return WorkspaceSession::Source::Capture;
    if (widget == focusModule())
        return WorkspaceSession::Source::Focus;
    if (widget == alignModule())
        return WorkspaceSession::Source::Align;
    if (widget == guideModule())
        return WorkspaceSession::Source::Guide;

    return std::nullopt;
}
}
