/*
    SPDX-FileCopyrightText: 2026 Star Studio contributors

    SPDX-License-Identifier: AGPL-3.0-or-later
*/

#include "style.h"

#include <QApplication>
#include <QColor>
#include <QPalette>

namespace StarStudio
{
void applyApplicationStyle(QApplication &app)
{
    app.setStyle(QStringLiteral("Fusion"));

    QPalette palette;
    palette.setColor(QPalette::Window, QColor(30, 30, 34));
    palette.setColor(QPalette::WindowText, QColor(246, 245, 244));
    palette.setColor(QPalette::Base, QColor(25, 25, 28));
    palette.setColor(QPalette::AlternateBase, QColor(38, 38, 42));
    palette.setColor(QPalette::ToolTipBase, QColor(246, 245, 244));
    palette.setColor(QPalette::ToolTipText, QColor(25, 25, 28));
    palette.setColor(QPalette::Text, QColor(246, 245, 244));
    palette.setColor(QPalette::Button, QColor(48, 48, 52));
    palette.setColor(QPalette::ButtonText, QColor(246, 245, 244));
    palette.setColor(QPalette::BrightText, QColor(255, 255, 255));
    palette.setColor(QPalette::Highlight, QColor(53, 132, 228));
    palette.setColor(QPalette::HighlightedText, QColor(255, 255, 255));
    palette.setColor(QPalette::Disabled, QPalette::Text, QColor(150, 150, 154));
    palette.setColor(QPalette::Disabled, QPalette::ButtonText, QColor(150, 150, 154));
    palette.setColor(QPalette::Disabled, QPalette::Button, QColor(42, 42, 46));
    app.setPalette(palette);

    app.setStyleSheet(QStringLiteral(R"(
QWidget#starStudioWindowRoot,
QWidget#starStudioWorkspaceRoot {
    background: #1e1e22;
    color: #f6f5f4;
}

QFrame#starStudioImageWorkspace {
    background: #242428;
    border: 1px solid #3d3d42;
    border-radius: 8px;
}

QLabel#workspaceTitleL {
    color: #f6f5f4;
    font-size: 18px;
}

QLabel#starStudioImagePreviewPlaceholder {
    background: #17171a;
    border: 1px solid #3d3d42;
    border-radius: 8px;
    color: #f6f5f4;
    padding: 18px;
}

QLabel#starStudioTargetStatusL,
QLabel#starStudioCenterStatusL,
QLabel#starStudioWorkflowL,
QLabel#starStudioInlineFeedbackL,
QLabel#starStudioSiteStatusL,
QLabel#starStudioAssetStatusL,
QLabel#starStudioConnectionStateL,
QLabel#starStudioDeviceProfileLabelL,
QLabel#starStudioDeviceSummaryL {
    color: #deddda;
}

QScrollArea#rightLayoutScrollArea {
    background: transparent;
    border: none;
}

QWidget#rightLayoutWidget {
    background: transparent;
}

QFrame#starStudioSessionPanel,
QFrame#starStudioDeviceDiagnosticsFrame,
QFrame#starStudioDeviceRow,
QFrame#essentialSimulatorCameraRow,
QFrame#essentialSimulatorMountRow,
QFrame#essentialSimulatorTrainRow,
QFrame#essentialSimulatorSiteRow,
QFrame#essentialSimulatorGuideRow {
    background: #29292d;
    border: 1px solid #424248;
    border-radius: 8px;
}

QFrame#starStudioSessionPanel {
    padding: 2px;
}

QFrame#essentialSimulatorPanel {
    background: transparent;
    border: none;
}

QLabel#starStudioEquipmentTitleL,
QLabel#essentialSimulatorTitleL,
QLabel#starStudioDeviceNameL,
QLabel#essentialSimulatorCameraRowTitleL,
QLabel#essentialSimulatorMountRowTitleL,
QLabel#essentialSimulatorTrainRowTitleL,
QLabel#essentialSimulatorSiteRowTitleL,
QLabel#essentialSimulatorGuideRowTitleL {
    color: #ffffff;
}

QLabel#starStudioDeviceStateL {
    color: #f8e45c;
}

QPushButton {
    background: #343438;
    border: 1px solid #55555b;
    border-radius: 6px;
    color: #f6f5f4;
    min-height: 28px;
    padding: 4px 12px;
}

QPushButton:hover {
    background: #3d3d42;
}

QPushButton:pressed,
QPushButton:checked {
    background: #1c71d8;
    border-color: #3584e4;
    color: white;
}

QPushButton:disabled {
    background: #2b2b2f;
    border-color: #39393f;
    color: #9a9996;
}

QPushButton#globalSearchB,
QPushButton#starStudioCapturePreviewB,
QPushButton#starStudioStartSequenceB,
QPushButton#starStudioConnectDevicesB {
    background: #1c71d8;
    border-color: #3584e4;
    color: white;
}

QPushButton#globalSearchB:hover,
QPushButton#starStudioCapturePreviewB:hover,
QPushButton#starStudioStartSequenceB:hover,
QPushButton#starStudioConnectDevicesB:hover {
    background: #3584e4;
}

QPushButton#starStudioCapturePreviewB:disabled,
QPushButton#starStudioStartSequenceB:disabled {
    background: #2b2b2f;
    border-color: #39393f;
    color: #9a9996;
}

QComboBox,
QSpinBox,
QDoubleSpinBox,
QCheckBox {
    color: #f6f5f4;
}

QComboBox,
QSpinBox,
QDoubleSpinBox {
    background: #242428;
    border: 1px solid #55555b;
    border-radius: 6px;
    min-height: 28px;
    padding: 2px 8px;
}

QScrollBar:vertical {
    background: transparent;
    width: 10px;
    margin: 0;
}

QScrollBar::handle:vertical {
    background: #5e5e64;
    border-radius: 5px;
    min-height: 32px;
}

QScrollBar::add-line:vertical,
QScrollBar::sub-line:vertical {
    height: 0;
}
)"));
}
}
