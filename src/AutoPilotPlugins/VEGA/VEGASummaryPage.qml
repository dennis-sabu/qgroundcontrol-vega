import QtQuick
import QtQuick.Layouts

import QGroundControl
import QGroundControl.Controls

VEGAPageShell {
    id: root
    objectName: "vegaSummary_root"

    property var activeVehicle: null
    property var capabilities: null
    property var telemetry: null
    property var parameterController: null

    readonly property bool _hasCaps: root.capabilities !== null
    readonly property bool _hasTelemetry: root.telemetry !== null
    readonly property var _controller: root.parameterController
                                         ? root.parameterController
                                         : (root.activeVehicle && root.activeVehicle.autopilotPlugin
                                                ? root.activeVehicle.autopilotPlugin.parameterController
                                                : null)
    readonly property bool _twoColSummary: root.width >= VEGATheme.twoColBreakpoint
    readonly property bool _twoColHardware: root.width >= VEGATheme.subgridBreakpoint
    readonly property real _summaryLabelWidth: Math.round(ScreenTools.defaultFontPixelWidth * 20)
    readonly property string _gnssDisplayValue: {
        if (root._hasTelemetry && root.telemetry.gnssTelemetryValid) {
            return root.telemetry.gnssSatellites >= 0
                       ? qsTr("%1 · %2 sats").arg(root.telemetry.gnssFixLabel).arg(root.telemetry.gnssSatellites)
                       : root.telemetry.gnssFixLabel
        }
        if (root._hasCaps && (root.capabilities.gnssState === VEGACapabilityModel.Available ||
                              root.capabilities.gnssState === VEGACapabilityModel.Connected)) {
            return root.capabilities.gnssSatelliteCount >= 0
                       ? qsTr("%1 · %2 sats").arg(root.capabilities.gnssFixLabel).arg(root.capabilities.gnssSatelliteCount)
                       : root.capabilities.gnssFixLabel
        }
        return ""
    }

    readonly property var _subsystemRows: [
        {
            label: qsTr("IMU"),
            value: "",
            detail: root._hasCaps ? root.capabilities.imuDetail : qsTr("Awaiting SYS_STATUS sensor bitmask"),
            state: root._hasCaps ? root.capabilities.imuState : VEGACapabilityModel.Unknown
        },
        {
            label: qsTr("Barometer"),
            value: "",
            detail: root._hasCaps ? root.capabilities.baroDetail : qsTr("Awaiting SYS_STATUS sensor bitmask"),
            state: root._hasCaps ? root.capabilities.baroState : VEGACapabilityModel.Unknown
        },
        {
            label: qsTr("GNSS"),
            value: root._gnssDisplayValue,
            detail: root._hasCaps ? root.capabilities.gnssDetail : qsTr("Awaiting SYS_STATUS and GPS_RAW_INT"),
            state: root._hasCaps ? root.capabilities.gnssState : VEGACapabilityModel.Unknown
        },
        {
            label: qsTr("Magnetometer"),
            value: "",
            detail: root._hasCaps ? root.capabilities.magDetail : qsTr("Awaiting SYS_STATUS and MAG_SUPPORTED"),
            state: root._hasCaps ? root.capabilities.magState : VEGACapabilityModel.Unknown
        },
        {
            label: qsTr("Battery telemetry"),
            value: "",
            detail: root._hasCaps ? root.capabilities.batteryDetail : qsTr("Awaiting SYS_STATUS battery telemetry"),
            state: root._hasCaps ? root.capabilities.batteryState : VEGACapabilityModel.Unknown
        },
        {
            label: qsTr("RC input"),
            value: "",
            detail: root._hasCaps ? root.capabilities.rcDetail : qsTr("Awaiting RC_CHANNELS telemetry"),
            state: root._hasCaps ? root.capabilities.rcState : VEGACapabilityModel.Unknown
        },
        {
            label: qsTr("Motor output"),
            value: "",
            detail: root._hasCaps ? root.capabilities.motorOutputDetail : qsTr("No motor outputs or PWM/ESC mixer path"),
            state: root._hasCaps ? root.capabilities.motorOutputState : VEGACapabilityModel.Unknown
        },
        {
            label: qsTr("Arming"),
            value: "",
            detail: root._hasCaps ? root.capabilities.armingDetail : qsTr("Arming checks unsupported"),
            state: root._hasCaps ? root.capabilities.armingState : VEGACapabilityModel.Unknown
        },
        {
            label: qsTr("Mission"),
            value: "",
            detail: root._hasCaps ? root.capabilities.missionDetail : qsTr("Awaiting AUTOPILOT_VERSION capabilities"),
            state: root._hasCaps ? root.capabilities.missionState : VEGACapabilityModel.Unknown
        },
        {
            label: qsTr("PID / rate tuning"),
            value: "",
            detail: root._hasCaps ? root.capabilities.tuningDetail : qsTr("Waiting for tuning parameters"),
            state: root._hasCaps ? root.capabilities.tuningState : VEGACapabilityModel.Unknown
        }
    ]

    VEGAPageHeader {
        Layout.fillWidth: true
        title: qsTr("Vehicle Setup Summary")
        description: qsTr("Firmware identity, live telemetry, and confirmed subsystem capabilities.")
    }

    VEGAPhaseNoticeBanner {
        Layout.fillWidth: true
        title: qsTr("RAM-only configuration")
        message: qsTr("This bench build disables arming, mode selection and PWM. Parameter changes and missions are lost on reboot.")
    }

    VEGASettingsCard {
        activeVehicle: root.activeVehicle
        parameterController: root.parameterController
        title: qsTr("Board connection test")
        subtitle: qsTr("Change the blink interval from 500 to 250 ms. Check the status LED and restore 500 ms. The profile identifies the running firmware.")
        names: ["CFG_PROFILE", "LED_BLINK_MS"]
    }

    GridLayout {
        Layout.fillWidth: true
        columns: root._twoColSummary ? 2 : 1
        columnSpacing: VEGATheme.gridGap
        rowSpacing: VEGATheme.sectionSpacing

        VEGACard {
            objectName: "vegaSummary_identityCard"
            Layout.fillWidth: true
            Layout.fillHeight: root._twoColSummary
            Layout.alignment: Qt.AlignTop
            title: qsTr("Vehicle")
            subtitle: qsTr("Confirmed firmware identity and volatile parameter state")

            VEGAKeyValueRow {
                label: qsTr("Platform")
                value: qsTr("VEGA ARIES")
                labelColumnWidth: root._summaryLabelWidth
                showDivider: true
            }

            VEGAKeyValueRow {
                label: qsTr("Vehicle type")
                value: root._hasCaps ? root.capabilities.vehicleTypeLabel : qsTr("Unknown")
                labelColumnWidth: root._summaryLabelWidth
                showDivider: true
            }

            VEGAKeyValueRow {
                label: qsTr("Firmware")
                value: root._hasCaps
                           ? qsTr("%1 · v%2").arg(root.capabilities.firmwareIdentityString).arg(root.capabilities.firmwareVersionString)
                           : qsTr("Unknown")
                detail: root._hasCaps ? root.capabilities.autopilotTypeLabel : ""
                labelColumnWidth: root._summaryLabelWidth
                showDivider: true
            }

            VEGAKeyValueRow {
                label: qsTr("MAVLink capabilities")
                value: root._hasCaps ? root.capabilities.mavlinkCapabilitiesSummary : qsTr("Unknown")
                labelColumnWidth: root._summaryLabelWidth
                showDivider: true
            }

            VEGAKeyValueRow {
                label: qsTr("Connection")
                value: root._hasCaps && root.capabilities.connectionDetail !== ""
                           ? root.capabilities.connectionDetail
                           : qsTr("Unavailable")
                labelColumnWidth: root._summaryLabelWidth
                showDivider: true
            }

            VEGAKeyValueRow {
                label: qsTr("Configured frame (RAM)")
                value: {
                    if (!root._hasCaps || root.capabilities.frameParamState !== VEGACapabilityModel.Available) {
                        return qsTr("Unknown")
                    }
                    if (root.capabilities.frameTypeValue === 0) {
                        return qsTr("Quad Plus (0)")
                    }
                    if (root.capabilities.frameTypeValue === 1) {
                        return qsTr("Quad X (1)")
                    }
                    return qsTr("%1 / %2").arg(root.capabilities.frameClassLabel).arg(root.capabilities.frameTypeLabel)
                }
                labelColumnWidth: root._summaryLabelWidth
                showDivider: true
            }

            VEGAKeyValueRow {
                label: qsTr("Parameter storage (RAM-only)")
                value: root._controller
                           ? qsTr("%1/%2 loaded (%3)")
                                 .arg(root._controller.loadedCount)
                                 .arg(root._controller.expectedCount)
                                 .arg(root._controller.readStateLabel)
                           : qsTr("Unavailable")
                labelColumnWidth: root._summaryLabelWidth
                showDivider: false
            }
        }

        VEGACard {
            objectName: "vegaSummary_telemetryCard"
            Layout.fillWidth: true
            Layout.fillHeight: root._twoColSummary
            Layout.alignment: Qt.AlignTop
            title: qsTr("Live Telemetry")
            subtitle: qsTr("Measured MAVLink feeds (unavailable fields are never fabricated)")

            VEGAKeyValueRow {
                label: qsTr("System health")
                value: root._hasCaps ? root.capabilities.sysHealthDetail : qsTr("Awaiting HEARTBEAT")
                labelColumnWidth: root._summaryLabelWidth
                showDivider: true
            }

            VEGAKeyValueRow {
                label: qsTr("Attitude (roll / pitch / yaw)")
                detail: qsTr("ATTITUDE / VehicleFactGroup")
                valueObjectName: "vegaSummary_attitudeValue"
                value: (root._hasTelemetry && root.telemetry.attitudeValid)
                           ? qsTr("%1° / %2° / %3°")
                                 .arg(root.telemetry.rollDeg.toFixed(1))
                                 .arg(root.telemetry.pitchDeg.toFixed(1))
                                 .arg(root.telemetry.yawDeg.toFixed(1))
                           : qsTr("Unavailable")
                valueColor: (root._hasTelemetry && root.telemetry.attitudeValid)
                                ? VEGATheme.textPrimary
                                : VEGATheme.muted
                labelColumnWidth: root._summaryLabelWidth
                showDivider: true
            }

            VEGAKeyValueRow {
                label: qsTr("Barometric altitude")
                detail: qsTr("HIGHRES_IMU / GLOBAL_POSITION_INT")
                valueObjectName: "vegaSummary_baroAltValue"
                value: {
                    if (!root._hasTelemetry || !root.telemetry.baroTelemetryValid) {
                        return qsTr("Unavailable")
                    }
                    if (root.telemetry.relativeAltValid) {
                        return qsTr("%1 m AGL · %2 hPa")
                                   .arg(root.telemetry.relativeAltM.toFixed(2))
                                   .arg(root.telemetry.absPressureHpa.toFixed(1))
                    }
                    return qsTr("%1 m · %2 hPa")
                               .arg(root.telemetry.pressureAltM.toFixed(2))
                               .arg(root.telemetry.absPressureHpa.toFixed(1))
                }
                valueColor: (root._hasTelemetry && root.telemetry.baroTelemetryValid)
                                ? VEGATheme.textPrimary
                                : VEGATheme.muted
                labelColumnWidth: root._summaryLabelWidth
                showDivider: true
            }

            VEGAKeyValueRow {
                label: qsTr("CPU load / loop rate")
                detail: qsTr("SYS_STATUS / CPU_PCT / LOOP_HZ")
                valueObjectName: "vegaSummary_cpuLoadValue"
                value: {
                    if (!root._hasTelemetry) {
                        return qsTr("Unavailable")
                    }
                    const hasCpu = root.telemetry.cpuPctValid || root.telemetry.sysStatusValid
                    const hasLoop = root.telemetry.loopHzValid
                    if (!hasCpu && !hasLoop) {
                        return qsTr("Unavailable")
                    }
                    const cpuText = root.telemetry.cpuPctValid
                                        ? qsTr("%1%").arg(root.telemetry.cpuPct.toFixed(1))
                                        : (root.telemetry.sysStatusValid
                                               ? qsTr("%1%").arg(root.telemetry.cpuLoadPct.toFixed(1))
                                               : qsTr("--"))
                    return hasLoop
                               ? qsTr("%1 · %2 Hz").arg(cpuText).arg(root.telemetry.loopHz.toFixed(0))
                               : cpuText
                }
                valueColor: (root._hasTelemetry && (root.telemetry.cpuPctValid || root.telemetry.sysStatusValid || root.telemetry.loopHzValid))
                                ? VEGATheme.textPrimary
                                : VEGATheme.muted
                labelColumnWidth: root._summaryLabelWidth
                showDivider: true
            }

            VEGAKeyValueRow {
                label: qsTr("Battery voltage")
                detail: qsTr("SYS_STATUS ADC · current / SoC unsupported")
                valueObjectName: "vegaSummary_batteryValue"
                value: {
                    if (root._hasTelemetry && root.telemetry.batteryVoltageValid) {
                        return qsTr("%1 V").arg(root.telemetry.batteryVoltageV.toFixed(2))
                    }
                    if (root._hasCaps && root.capabilities.batteryVoltageKnown) {
                        return qsTr("%1 V").arg(root.capabilities.batteryVoltageV.toFixed(2))
                    }
                    return qsTr("Unavailable")
                }
                valueColor: ((root._hasTelemetry && root.telemetry.batteryVoltageValid) ||
                             (root._hasCaps && root.capabilities.batteryVoltageKnown))
                                ? VEGATheme.textPrimary
                                : VEGATheme.muted
                labelColumnWidth: root._summaryLabelWidth
                showDivider: true
            }

            VEGAKeyValueRow {
                objectName: "vegaSummary_modeRow"
                label: qsTr("Reported mode / arm state")
                value: {
                    if (!root._hasTelemetry || !root.telemetry.linkActive || root.telemetry.telemetryStale) {
                        return qsTr("Unavailable")
                    }
                    const state = root.telemetry.armed ? qsTr("Armed") : qsTr("Disarmed")
                    return qsTr("%1 · %2").arg(root.telemetry.flightModeLabel).arg(state)
                }
                labelColumnWidth: root._summaryLabelWidth
                showDivider: false
            }
        }

        VEGACard {
            objectName: "vegaSummary_hardwareCard"
            Layout.fillWidth: true
            Layout.columnSpan: root._twoColSummary ? 2 : 1
            title: qsTr("Hardware and Subsystems")
            subtitle: qsTr("Verified hardware sensors and protocol subsystem availability")

            GridLayout {
                Layout.fillWidth: true
                columns: root._twoColHardware ? 2 : 1
                columnSpacing: VEGATheme.gridGap
                rowSpacing: VEGATheme.cardBodySpacing * 1.4

                Repeater {
                    model: root._subsystemRows

                    Rectangle {
                        id: subCell
                        required property var modelData
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        implicitHeight: subCol.implicitHeight + VEGATheme.cardPadding * 1.15
                        color: VEGATheme.bgInset
                        border.width: 1
                        border.color: VEGATheme.borderDivider
                        radius: ScreenTools.defaultBorderRadius

                        ColumnLayout {
                            id: subCol
                            anchors.left: parent.left
                            anchors.right: parent.right
                            anchors.top: parent.top
                            anchors.margins: VEGATheme.cardPadding * 0.65
                            spacing: VEGATheme.rowSpacing * 1.5

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: VEGATheme.controlGap

                                QGCLabel {
                                    Layout.fillWidth: true
                                    Layout.minimumWidth: 0
                                    text: subCell.modelData.label
                                    color: VEGATheme.textPrimary
                                    font.pointSize: ScreenTools.defaultFontPointSize
                                    font.bold: true
                                    wrapMode: Text.WordWrap
                                }

                                QGCLabel {
                                    visible: subCell.modelData.value !== ""
                                    text: subCell.modelData.value
                                    color: VEGATheme.textPrimary
                                    font.pointSize: ScreenTools.smallFontPointSize
                                    font.bold: true
                                    horizontalAlignment: Text.AlignRight
                                }

                                VEGAStatusText {
                                    Layout.alignment: Qt.AlignVCenter
                                    capabilityState: subCell.modelData.state
                                }
                            }

                            QGCLabel {
                                Layout.fillWidth: true
                                text: subCell.modelData.detail
                                color: VEGATheme.textSecondary
                                font.pointSize: ScreenTools.smallFontPointSize
                                wrapMode: Text.WordWrap
                            }
                        }
                    }
                }
            }
        }

        VEGACard {
            Layout.fillWidth: true
            Layout.columnSpan: root._twoColSummary ? 2 : 1
            title: qsTr("Firmware Actions")
            subtitle: qsTr("Mission transfer and configuration use RAM only.")

            Flow {
                Layout.fillWidth: true
                spacing: VEGATheme.controlGap

                QGCButton {
                    text: qsTr("Save Parameters to Flash")
                    enabled: false
                }
            }

            QGCLabel {
                Layout.fillWidth: true
                text: qsTr("Parameter changes are lost when you reset the board.")
                color: VEGATheme.textSecondary
                font.pointSize: ScreenTools.smallFontPointSize
                wrapMode: Text.WordWrap
            }
        }
    }
}
