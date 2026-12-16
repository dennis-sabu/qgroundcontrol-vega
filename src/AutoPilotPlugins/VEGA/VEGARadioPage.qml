pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts

import QGroundControl
import QGroundControl.Controls

VEGAPageShell {
    id: root
    objectName: "vegaRadio_root"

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
    readonly property var _rcUartEntry: root._controller ? root._controller.entryForName("RC_UART") : null
    readonly property var _rcBaudEntry: root._controller ? root._controller.entryForName("RC_BAUD") : null
    readonly property var _rcEnableEntry: root._controller ? root._controller.entryForName("RC_ENABLE") : null
    readonly property bool _twoColRadio: root.width >= VEGATheme.twoColBreakpoint

    readonly property var _sbusPort: root._controller ? root._controller.entryForName("RC_PROTO_CAP") : null
    readonly property int _port: root._sbusPort && root._sbusPort.presentOnVehicle
                                 ? Number(root._sbusPort.confirmedDisplayValue) : -1
    readonly property int _state: root._hasTelemetry ? root.telemetry.sbusState : -1
    readonly property bool _fresh: root._hasTelemetry && root.telemetry.linkActive
                                    && !root.telemetry.telemetryStale && root.telemetry.rcTelemetryValid
    readonly property bool _active: root._fresh && root.telemetry.rcRawCount > 0
                                     && (root._state === 1 || (root._port <= 0 && root._state < 0))
    readonly property var _stateLabels: [
        qsTr("Waiting for receiver"), qsTr("Receiving"), qsTr("Frame lost"), qsTr("Receiver failsafe"),
        qsTr("Stale signal"), qsTr("Invalid frame"), qsTr("UART error"), qsTr("Checking signal")
    ]

    VEGAPageHeader {
        Layout.fillWidth: true
        title: qsTr("Radio")
        description: qsTr("SBUS receiver monitor and radio telemetry")
    }

    VEGAPhaseNoticeBanner {
        Layout.fillWidth: true
        title: qsTr("Receiver setup and monitoring")
        message: qsTr("Receiver data is for inspection. Pilot control, arming and motor output remain disabled.")
    }

    GridLayout {
        Layout.fillWidth: true
        columns: root._twoColRadio ? 2 : 1
        columnSpacing: VEGATheme.gridGap
        rowSpacing: VEGATheme.sectionSpacing

        VEGACard {
            Layout.fillWidth: true
            Layout.fillHeight: root._twoColRadio
            Layout.alignment: Qt.AlignTop
            title: qsTr("Receiver input")
            subtitle: qsTr("Firmware port assignment")

            VEGAKeyValueRow {
                label: qsTr("SBUS input")
                value: root._port > 0 ? qsTr("UART%1 RX").arg(root._port)
                                       : (root._port === 0 ? qsTr("Disabled") : qsTr("Waiting for parameters"))
            }

            VEGAKeyValueRow {
                label: qsTr("Serial format")
                value: root._port > 0 ? qsTr("100000 baud, 8E2") : qsTr("Unavailable")
            }

            VEGAKeyValueRow {
                label: qsTr("Receiver state")
                valueObjectName: "vegaRadio_sbusStatus"
                value: {
                    if (!root._fresh) {
                        return qsTr("No fresh data")
                    }
                    if (root._state === 1 && !root._active) {
                        return qsTr("Waiting for channels")
                    }
                    return root._state >= 0 ? root._stateLabels[root._state] : qsTr("Unavailable")
                }
            }

            QGCLabel {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                color: VEGATheme.textSecondary
                text: root._port === 1
                      ? qsTr("UART1 is assigned to SBUS. This build has no serial GPS input.")
                      : qsTr("Channels show pulse equivalents in microseconds. Axis mapping is unverified.")
            }
        }

        VEGACard {
            Layout.fillWidth: true
            Layout.fillHeight: root._twoColRadio
            Layout.alignment: Qt.AlignTop
            title: qsTr("Channel Monitor")
            subtitle: qsTr("Channel values in microseconds")

            VEGAKeyValueRow {
                label: qsTr("RC receiver")
                value: root._active
                           ? qsTr("%1 channels").arg(root.telemetry.rcRawCount)
                           : qsTr("Unavailable")
                labelColumnWidth: Math.round(ScreenTools.defaultFontPixelWidth * 18)
                showDivider: true
            }

            VEGAKeyValueRow {
                label: qsTr("Active channels")
                valueObjectName: "vegaRadio_channelCountValue"
                value: root._fresh ? String(root._active ? root.telemetry.rcRawCount : 0) : qsTr("Unavailable")
                labelColumnWidth: Math.round(ScreenTools.defaultFontPixelWidth * 18)
                showDivider: true
            }

            VEGAKeyValueRow {
                label: qsTr("Receiver RSSI")
                valueObjectName: "vegaRadio_rssiValue"
                value: {
                    if (!root._hasTelemetry || !root.telemetry.rcTelemetryValid) {
                        return qsTr("Unavailable")
                    }
                    return root.telemetry.rcRssiAvailable
                               ? qsTr("%1%").arg(root.telemetry.rcRssiRaw)
                               : qsTr("Unavailable (255)")
                }
                valueColor: (root._hasTelemetry && root.telemetry.rcTelemetryValid && root.telemetry.rcRssiAvailable)
                                ? VEGATheme.textPrimary
                                : VEGATheme.muted
                labelColumnWidth: Math.round(ScreenTools.defaultFontPixelWidth * 18)
                showDivider: true
            }

            ColumnLayout {
                Layout.fillWidth: true
                spacing: ScreenTools.defaultFontPixelHeight * 0.22

                Repeater {
                    model: 16

                    RowLayout {
                        id: channelRow
                        required property int index
                        readonly property int pulse: root._active && index < root.telemetry.rcChannels.length
                                                     ? root.telemetry.rcChannels[index] : -1
                        Layout.fillWidth: true
                        spacing: ScreenTools.defaultFontPixelWidth * 0.6

                        QGCLabel {
                            Layout.preferredWidth: ScreenTools.defaultFontPixelWidth * 4.5
                            text: qsTr("CH%1").arg(channelRow.index + 1)
                            color: VEGATheme.textSecondary
                            font.pointSize: ScreenTools.smallFontPointSize
                        }

                        Rectangle {
                            Layout.fillWidth: true
                            implicitHeight: Math.max(5, Math.round(ScreenTools.defaultFontPixelHeight * 0.34))
                            color: VEGATheme.bgInset
                            border.width: 1
                            border.color: VEGATheme.borderDivider
                            radius: 1

                            Rectangle {
                                height: parent.height
                                width: parent.width * Math.max(0, Math.min(1, (channelRow.pulse - 1000) / 1000))
                                color: VEGATheme.accent
                            }
                        }

                        QGCLabel {
                            Layout.preferredWidth: ScreenTools.defaultFontPixelWidth * 4
                            objectName: "vegaRadio_channel_" + (channelRow.index + 1)
                            text: channelRow.pulse > 0 ? String(channelRow.pulse) : "--"
                            color: VEGATheme.muted
                            font.pointSize: ScreenTools.smallFontPointSize
                            horizontalAlignment: Text.AlignRight
                        }
                    }
                }
            }
        }
    }

    VEGACard {
        Layout.fillWidth: true
        title: qsTr("Radio telemetry")
        subtitle: root._hasCaps
                      ? root.capabilities.rcTelemetryPortDetail
                      : qsTr("RC_UART, RC_BAUD and RC_ENABLE describe the secondary MAVLink port")

        GridLayout {
            Layout.fillWidth: true
            columns: root.width >= VEGATheme.subgridBreakpoint ? 2 : 1
            columnSpacing: VEGATheme.gridGap
            rowSpacing: VEGATheme.cardBodySpacing

            VEGAKeyValueRow {
                label: qsTr("RC_UART")
                value: (root._rcUartEntry && root._rcUartEntry.presentOnVehicle)
                           ? root._rcUartEntry.confirmedDisplayValue
                           : qsTr("Unavailable")
                detail: root._rcUartEntry ? root._rcUartEntry.shortDescription : ""
                labelColumnWidth: Math.round(ScreenTools.defaultFontPixelWidth * 16)
                showDivider: true
            }

            VEGAKeyValueRow {
                objectName: "vegaRadio_uart2PortValue"
                label: qsTr("UART2 port")
                value: (root._rcUartEntry && root._rcUartEntry.presentOnVehicle)
                           ? root._rcUartEntry.confirmedDisplayValue
                           : qsTr("Unavailable")
                labelColumnWidth: Math.round(ScreenTools.defaultFontPixelWidth * 16)
                showDivider: true
            }

            VEGAKeyValueRow {
                label: qsTr("RC_BAUD")
                value: (root._rcBaudEntry && root._rcBaudEntry.presentOnVehicle)
                           ? root._rcBaudEntry.confirmedDisplayValue
                           : qsTr("Unavailable")
                detail: root._rcBaudEntry ? root._rcBaudEntry.shortDescription : ""
                labelColumnWidth: Math.round(ScreenTools.defaultFontPixelWidth * 16)
                showDivider: true
            }

            VEGAKeyValueRow {
                objectName: "vegaRadio_uart2BaudValue"
                label: qsTr("UART2 baud")
                value: (root._rcBaudEntry && root._rcBaudEntry.presentOnVehicle)
                           ? root._rcBaudEntry.confirmedDisplayValue
                           : qsTr("Unavailable")
                labelColumnWidth: Math.round(ScreenTools.defaultFontPixelWidth * 16)
                showDivider: true
            }

            VEGAKeyValueRow {
                label: qsTr("RC_ENABLE")
                value: (root._rcEnableEntry && root._rcEnableEntry.presentOnVehicle)
                           ? root._rcEnableEntry.confirmedDisplayValue
                           : qsTr("Unavailable")
                detail: root._rcEnableEntry ? root._rcEnableEntry.shortDescription : ""
                labelColumnWidth: Math.round(ScreenTools.defaultFontPixelWidth * 16)
                showDivider: false
            }

            VEGAKeyValueRow {
                objectName: "vegaRadio_uart2EnableValue"
                label: qsTr("Secondary MAVLink flag")
                value: (root._rcEnableEntry && root._rcEnableEntry.presentOnVehicle)
                           ? root._rcEnableEntry.confirmedDisplayValue
                           : qsTr("Unavailable")
                labelColumnWidth: Math.round(ScreenTools.defaultFontPixelWidth * 16)
                showDivider: false
            }
        }
    }

    VEGASettingsCard {
        activeVehicle: root.activeVehicle
        parameterController: root.parameterController
        title: qsTr("Pilot channel assignment")
        subtitle: qsTr("Enter a decimal map. The four hex digits from right to left give the zero-based roll, pitch, throttle and yaw channels. Default 12816 (0x3210) uses channels 1 to 4. Reserve a different channel for the mode switch.")
        names: ["RC_MAP"]
    }

    VEGACard {
        Layout.fillWidth: true
        title: qsTr("Confirmed channel assignment")
        readonly property var mapping: root._controller ? root._controller.entryForName("RC_MAP") : null
        id: assignments

        Repeater {
            model: [qsTr("Roll"), qsTr("Pitch"), qsTr("Throttle"), qsTr("Yaw")]
            VEGAKeyValueRow {
                required property int index
                required property string modelData
                readonly property int channel: assignments.mapping && assignments.mapping.presentOnVehicle
                                               ? (assignments.mapping.confirmedValue >> (4 * index)) & 15 : -1
                label: modelData
                value: channel >= 0 ? qsTr("Channel %1").arg(channel + 1) : qsTr("Unavailable")
                detail: root._active && channel >= 0 && channel < root.telemetry.rcRawCount
                        ? qsTr("%1 µs").arg(root.telemetry.rcChannels[channel]) : qsTr("No live input")
                showDivider: index < 3
            }
        }
    }

    VEGACard {
        Layout.fillWidth: true
        title: qsTr("RC Calibration")
        subtitle: qsTr("Read-only bench profile")

        Flow {
            Layout.fillWidth: true
            spacing: VEGATheme.controlGap

            QGCButton {
                objectName: "vegaRadio_btnCalibrate"
                text: qsTr("Calibrate Radio")
                enabled: false
            }

            QGCButton {
                text: qsTr("Bind Receiver")
                enabled: false
            }

        }

        QGCLabel {
            Layout.fillWidth: true
            text: qsTr("Check channel movement and signal loss before assigning pilot controls.")
            color: VEGATheme.muted
            font.pointSize: ScreenTools.smallFontPointSize
            wrapMode: Text.WordWrap
        }
    }
}
