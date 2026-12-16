pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

import QGroundControl
import QGroundControl.Controls

VEGAPageShell {
    id: root
    objectName: "vegaFrame_root"

    property var activeVehicle: null
    property var capabilities: null
    property var telemetry: null
    property var parameterController: null

    readonly property var _controller: root.parameterController
                                         ? root.parameterController
                                         : (root.activeVehicle && root.activeVehicle.autopilotPlugin
                                                ? root.activeVehicle.autopilotPlugin.parameterController
                                                : null)
    readonly property var _frameClassEntry: root._controller ? root._controller.entryForName("FRAME_CLASS") : null
    readonly property var _frameTypeEntry: root._controller ? root._controller.entryForName("FRAME_TYPE") : null
    readonly property bool _hasCaps: root.capabilities !== null
    readonly property bool _hasTelemetry: root.telemetry !== null
    readonly property bool _paramsConfirmed: root._hasCaps &&
                                             root.capabilities.frameParamState === VEGACapabilityModel.Available

    readonly property int _confirmedType: root._frameTypeEntry && root._frameTypeEntry.presentOnVehicle
                                              ? root._frameTypeEntry.confirmedValue
                                              : (root._paramsConfirmed ? root.capabilities.frameTypeValue : -1)
    readonly property int _draftType: root._frameTypeEntry
                                          ? Number(root._frameTypeEntry.draftText)
                                          : root._confirmedType
    readonly property bool _canEditFrame: root._controller !== null &&
                                          root._frameTypeEntry !== null &&
                                          root._frameTypeEntry.presentOnVehicle &&
                                          !root._controller.writeInProgress
    readonly property bool _twoColFrame: root.width >= VEGATheme.twoColBreakpoint

    VEGAPageHeader {
        Layout.fillWidth: true
        title: qsTr("Frame")
        description: qsTr("Configure the Quad frame geometry in active firmware RAM.")
    }

    VEGAPhaseNoticeBanner {
        objectName: "vegaFrame_ramBanner"
        Layout.fillWidth: true
        title: qsTr("RAM-only frame configuration")
        message: qsTr("VEGA ARIES accepts Quad (1) with Plus (0) or X (1). Settings reset on reboot. This bench firmware keeps PWM outputs disabled.")
    }

    GridLayout {
        Layout.fillWidth: true
        columns: root._twoColFrame ? 2 : 1
        columnSpacing: VEGATheme.gridGap
        rowSpacing: VEGATheme.sectionSpacing

        VEGACard {
            Layout.fillWidth: true
            Layout.fillHeight: root._twoColFrame
            Layout.alignment: Qt.AlignTop
            title: qsTr("Frame Geometry")
            subtitle: qsTr("Select X (1) or Plus (0) and apply to volatile RAM")

            RowLayout {
                Layout.fillWidth: true
                spacing: VEGATheme.controlGap

                QGCLabel {
                    Layout.preferredWidth: VEGATheme.formLabelWidth * 0.72
                    text: qsTr("Frame type")
                    color: VEGATheme.textSecondary
                    font.pointSize: ScreenTools.defaultFontPointSize
                    wrapMode: Text.WordWrap
                }

                QGCComboBox {
                    objectName: "vegaFrame_typeCombo"
                    Layout.fillWidth: true
                    enabled: root._canEditFrame
                    model: [ qsTr("Quad X (1)"), qsTr("Quad Plus (0)") ]
                    currentIndex: root._draftType === 1 ? 0 : (root._draftType === 0 ? 1 : -1)
                    onActivated: function(index) {
                        if (root._controller && index >= 0) {
                            root._controller.setDraftText("FRAME_TYPE", index === 0 ? "1" : "0")
                        }
                    }
                }
            }

            GridLayout {
                Layout.fillWidth: true
                columns: 2
                columnSpacing: VEGATheme.controlGap
                rowSpacing: VEGATheme.cardBodySpacing

                Button {
                    id: plusButton
                    objectName: "vegaFrame_selectPlus"
                    Layout.fillWidth: true
                    padding: VEGATheme.cardPadding * 0.75
                    hoverEnabled: !ScreenTools.isMobile
                    enabled: root._canEditFrame

                    readonly property bool selected: root._draftType === 0

                    background: Rectangle {
                        color: plusButton.selected ? VEGATheme.selectionSubtle : VEGATheme.bgElevated
                        border.width: 1
                        border.color: plusButton.selected || (plusButton.enabled && plusButton.hovered)
                                          ? VEGATheme.accent
                                          : VEGATheme.borderSubtle
                        radius: ScreenTools.defaultBorderRadius
                    }

                    contentItem: ColumnLayout {
                        spacing: VEGATheme.rowSpacing * 1.8

                        QGCColoredImage {
                            Layout.alignment: Qt.AlignHCenter
                            Layout.preferredWidth: ScreenTools.defaultFontPixelHeight * 4
                            Layout.preferredHeight: Layout.preferredWidth
                            source: "/qmlimages/Airframe/QuadRotorPlus.svg"
                            color: plusButton.selected ? VEGATheme.accent : VEGATheme.textSecondary
                            fillMode: Image.PreserveAspectFit
                        }

                        QGCLabel {
                            Layout.alignment: Qt.AlignHCenter
                            text: qsTr("Quad Plus (0)")
                            color: VEGATheme.textPrimary
                            font.bold: plusButton.selected
                        }

                        QGCLabel {
                            Layout.alignment: Qt.AlignHCenter
                            text: root._confirmedType === 0 ? qsTr("Active in RAM") : qsTr("Select")
                            color: root._confirmedType === 0 ? VEGATheme.accent : VEGATheme.textSecondary
                            font.pointSize: ScreenTools.smallFontPointSize
                        }
                    }

                    onClicked: {
                        if (root._controller) {
                            root._controller.setDraftText("FRAME_TYPE", "0")
                        }
                    }
                }

                Button {
                    id: xButton
                    objectName: "vegaFrame_selectX"
                    Layout.fillWidth: true
                    padding: VEGATheme.cardPadding * 0.75
                    hoverEnabled: !ScreenTools.isMobile
                    enabled: root._canEditFrame

                    readonly property bool selected: root._draftType === 1

                    background: Rectangle {
                        color: xButton.selected ? VEGATheme.selectionSubtle : VEGATheme.bgElevated
                        border.width: 1
                        border.color: xButton.selected || (xButton.enabled && xButton.hovered)
                                          ? VEGATheme.accent
                                          : VEGATheme.borderSubtle
                        radius: ScreenTools.defaultBorderRadius
                    }

                    contentItem: ColumnLayout {
                        spacing: VEGATheme.rowSpacing * 1.8

                        QGCColoredImage {
                            Layout.alignment: Qt.AlignHCenter
                            Layout.preferredWidth: ScreenTools.defaultFontPixelHeight * 4
                            Layout.preferredHeight: Layout.preferredWidth
                            source: "/qmlimages/Airframe/QuadRotorX.svg"
                            color: xButton.selected ? VEGATheme.accent : VEGATheme.textSecondary
                            fillMode: Image.PreserveAspectFit
                        }

                        QGCLabel {
                            Layout.alignment: Qt.AlignHCenter
                            text: qsTr("Quad X (1)")
                            color: VEGATheme.textPrimary
                            font.bold: xButton.selected
                        }

                        QGCLabel {
                            Layout.alignment: Qt.AlignHCenter
                            text: root._confirmedType === 1 ? qsTr("Active in RAM") : qsTr("Select")
                            color: root._confirmedType === 1 ? VEGATheme.accent : VEGATheme.textSecondary
                            font.pointSize: ScreenTools.smallFontPointSize
                        }
                    }

                    onClicked: {
                        if (root._controller) {
                            root._controller.setDraftText("FRAME_TYPE", "1")
                        }
                    }
                }
            }

            QGCLabel {
                objectName: "vegaFrame_statusMessage"
                Layout.fillWidth: true
                visible: root._frameTypeEntry !== null && root._frameTypeEntry.statusMessage !== ""
                text: root._frameTypeEntry ? root._frameTypeEntry.statusMessage : ""
                color: (root._frameTypeEntry &&
                        (root._frameTypeEntry.writeState === VEGAParameterController.WriteState.WriteRejected ||
                         root._frameTypeEntry.writeState === VEGAParameterController.WriteState.WriteTimedOut ||
                         root._frameTypeEntry.writeState === VEGAParameterController.WriteState.ConnectionLost))
                           ? VEGATheme.accent
                           : VEGATheme.textPrimary
                font.pointSize: ScreenTools.defaultFontPointSize
                wrapMode: Text.WordWrap
            }

            Flow {
                Layout.fillWidth: true
                spacing: VEGATheme.controlGap

                QGCButton {
                    objectName: "vegaFrame_applyButton"
                    text: qsTr("Apply Frame to RAM")
                    primary: true
                    enabled: root._controller !== null &&
                             root._frameTypeEntry !== null &&
                             root._frameTypeEntry.presentOnVehicle &&
                             root._frameTypeEntry.dirty &&
                             root._frameTypeEntry.draftValid &&
                             !root._controller.writeInProgress
                    onClicked: {
                        if (root._controller) {
                            root._controller.applyParameter("FRAME_TYPE")
                        }
                    }
                }

                QGCButton {
                    objectName: "vegaFrame_revertButton"
                    text: qsTr("Revert")
                    enabled: root._controller !== null &&
                             root._frameTypeEntry !== null &&
                             root._frameTypeEntry.dirty &&
                             !root._controller.writeInProgress
                    onClicked: {
                        if (root._controller) {
                            root._controller.revertDraft("FRAME_TYPE")
                        }
                    }
                }

                QGCButton {
                    objectName: "vegaFrame_retryButton"
                    text: qsTr("Retry")
                    visible: root._frameTypeEntry !== null &&
                             (root._frameTypeEntry.writeState === VEGAParameterController.WriteState.WriteTimedOut ||
                              root._frameTypeEntry.writeState === VEGAParameterController.WriteState.ConnectionLost ||
                              root._frameTypeEntry.writeState === VEGAParameterController.WriteState.WriteRejected)
                    enabled: root._controller !== null &&
                             root._frameTypeEntry !== null &&
                             root._frameTypeEntry.draftValid &&
                             !root._controller.writeInProgress
                    onClicked: {
                        if (root._controller) {
                            root._controller.retryWrite("FRAME_TYPE")
                        }
                    }
                }
            }
        }

        VEGACard {
            Layout.fillWidth: true
            Layout.fillHeight: root._twoColFrame
            Layout.alignment: Qt.AlignTop
            title: qsTr("Active Frame")
            subtitle: qsTr("Confirmed firmware values updated only after PARAM_VALUE acknowledgement")
            showStatus: true
            statusObjectName: "vegaFrame_classFixedBadge"
            statusState: root._paramsConfirmed
                            ? VEGACapabilityModel.Available
                            : VEGACapabilityModel.Unknown
            statusLabel: qsTr("Quad (1) fixed")

            RowLayout {
                Layout.fillWidth: true
                spacing: VEGATheme.gridGap

                Rectangle {
                    Layout.preferredWidth: ScreenTools.defaultFontPixelHeight * 5.8
                    Layout.preferredHeight: Layout.preferredWidth
                    Layout.alignment: Qt.AlignTop
                    color: VEGATheme.bgInset
                    border.width: 1
                    border.color: VEGATheme.borderSubtle
                    radius: 2

                    QGCColoredImage {
                        objectName: "vegaFrame_airframeSvg"
                        anchors.centerIn: parent
                        width: parent.width * 0.76
                        height: width
                        color: VEGATheme.textPrimary
                        fillMode: Image.PreserveAspectFit
                        source: root._confirmedType === 0
                                    ? "/qmlimages/Airframe/QuadRotorPlus.svg"
                                    : "/qmlimages/Airframe/QuadRotorX.svg"
                    }
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    Layout.minimumWidth: 0
                    spacing: VEGATheme.rowSpacing

                    VEGAKeyValueRow {
                        label: qsTr("FRAME_CLASS (confirmed)")
                        value: root._hasCaps ? root.capabilities.frameClassLabel : qsTr("Unknown")
                        detail: qsTr("Firmware accepts Quad (1) only.")
                        labelColumnWidth: Math.round(ScreenTools.defaultFontPixelWidth * 18)
                        showDivider: true
                    }

                    VEGAKeyValueRow {
                        label: qsTr("FRAME_TYPE (confirmed)")
                        value: root._hasCaps ? root.capabilities.frameTypeLabel : qsTr("Unknown")
                        detail: qsTr("Updates after a PARAM_VALUE acknowledgement.")
                        labelColumnWidth: Math.round(ScreenTools.defaultFontPixelWidth * 18)
                        showDivider: true
                    }

                    VEGAKeyValueRow {
                        label: qsTr("Operational mixer / motor path")
                        detail: root._hasCaps ? root.capabilities.frameDetail : ""
                        showStatus: true
                        statusState: root._hasCaps ? root.capabilities.frameOperationalState : VEGACapabilityModel.Unknown
                        labelColumnWidth: Math.round(ScreenTools.defaultFontPixelWidth * 18)
                        showDivider: false
                    }
                }
            }
        }
    }

    VEGACard {
        Layout.fillWidth: true
        title: qsTr("Motor Layout Reference")
        subtitle: qsTr("Informational geometry and live SERVO_OUTPUT_RAW verification")

        GridLayout {
            Layout.fillWidth: true
            columns: root.width >= VEGATheme.subgridBreakpoint ? 2 : 1
            columnSpacing: VEGATheme.gridGap
            rowSpacing: VEGATheme.cardBodySpacing

            VEGAKeyValueRow {
                label: qsTr("Quad X (1)")
                value: qsTr("M1 FR CCW · M2 RL CCW · M3 FL CW · M4 RR CW")
                labelColumnWidth: Math.round(ScreenTools.defaultFontPixelWidth * 14)
                showDivider: true
            }

            VEGAKeyValueRow {
                label: qsTr("Quad Plus (0)")
                value: qsTr("M1 Right CCW · M2 Left CCW · M3 Front CW · M4 Rear CW")
                labelColumnWidth: Math.round(ScreenTools.defaultFontPixelWidth * 14)
                showDivider: true
            }
        }

        VEGAKeyValueRow {
            label: qsTr("Live servo outputs (CH1–CH4)")
            valueObjectName: "vegaFrame_servoOutputsValue"
            value: {
                if (!root._hasTelemetry || !root.telemetry.servoTelemetryValid || root.telemetry.servoOutputs.length < 4) {
                    return qsTr("Unavailable")
                }
                const outs = root.telemetry.servoOutputs
                return qsTr("CH1: %1 · CH2: %2 · CH3: %3 · CH4: %4")
                           .arg(outs[0]).arg(outs[1]).arg(outs[2]).arg(outs[3])
            }
            valueColor: (root._hasTelemetry && root.telemetry.servoTelemetryValid)
                            ? VEGATheme.textPrimary
                            : VEGATheme.muted
            showDivider: true
        }

        VEGAKeyValueRow {
            label: qsTr("Non-Quad frame classes")
            detail: qsTr("Hex, octo, plane and rover classes are rejected by firmware.")
            showStatus: true
            statusState: VEGACapabilityModel.Unsupported
            showDivider: false
        }

        Flow {
            Layout.fillWidth: true
            spacing: VEGATheme.controlGap

            QGCButton {
                objectName: "vegaFrame_disabledMotorTestBtn"
                text: qsTr("Test Motor Spin")
                enabled: false
            }

            QGCButton {
                objectName: "vegaFrame_disabledFlashSaveBtn"
                text: qsTr("Save to Flash")
                enabled: false
            }

            QGCLabel {
                text: qsTr("Motor outputs and PREFLIGHT_STORAGE are not wired in firmware.")
                color: VEGATheme.muted
                font.pointSize: ScreenTools.smallFontPointSize
                wrapMode: Text.WordWrap
            }
        }
    }
}
