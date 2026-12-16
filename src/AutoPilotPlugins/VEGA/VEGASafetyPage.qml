pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts

import QGroundControl
import QGroundControl.Controls

VEGAPageShell {
    id: root
    objectName: "vegaSafety_root"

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
    readonly property var _healthPollEntry: root._controller ? root._controller.entryForName("HEALTH_POLL_MS") : null

    VEGAPageHeader {
        Layout.fillWidth: true
        title: qsTr("Safety")
        description: qsTr("Configure link warnings, plan upload limits and system health thresholds.")
    }

    VEGAPhaseNoticeBanner {
        Layout.fillWidth: true
        title: qsTr("Bench restrictions")
        message: qsTr("Arming, return-to-home and motor output are disabled. RC, battery and link loss recovery and geofence enforcement remain unavailable.")
    }

    VEGASettingsCard {
        activeVehicle: root.activeVehicle
        parameterController: root.parameterController
        title: qsTr("Link and plan checks")
        subtitle: qsTr("Heartbeat loss produces a warning. The board checks item count and relative altitude on upload. Zero disables the altitude limit. These checks do not enforce a geofence.")
        names: ["LINK_WARN_MS", "PLAN_MAX_ALT", "PLAN_MAX_ITEMS"]
    }

    VEGASettingsCard {
        activeVehicle: root.activeVehicle
        parameterController: root.parameterController
        title: qsTr("System health thresholds")
        subtitle: qsTr("The sensor build uses these limits for diagnostics. The USB configuration build stores them in RAM.")
        names: ["CPU_WARN_PM", "CPU_CRIT_PM", "TEMP_WARN_HI_C", "TEMP_CRIT_HI_C", "TEMP_WARN_LO_C", "TEMP_CRIT_LO_C", "MEM_WARN_PM", "MEM_CRIT_PM", "STK_WARN_PM", "STK_CRIT_PM", "LOOP_CRIT_MISS"]
    }

    VEGACard {
        Layout.fillWidth: true
        title: qsTr("Live System Health")
        subtitle: qsTr("HEARTBEAT system_status, SYS_HLTH, CPU/RAM metrics, and task timings")
        showStatus: true
        statusObjectName: "vegaSafety_sysHealthBadge"
        statusState: root._hasCaps ? root.capabilities.sysHealthState : VEGACapabilityModel.Unknown
        statusLabel: (root._hasTelemetry && root.telemetry.sysHealthValid)
                        ? root.telemetry.sysHealthLabel
                        : ""

        VEGAKeyValueRow {
            label: qsTr("Overall firmware health")
            value: root._hasCaps ? root.capabilities.sysHealthDetail : qsTr("Awaiting HEARTBEAT")
            showDivider: true
        }

        GridLayout {
            Layout.fillWidth: true
            columns: root.width >= VEGATheme.subgridBreakpoint ? 2 : 1
            columnSpacing: VEGATheme.gridGap
            rowSpacing: VEGATheme.cardBodySpacing

            VEGAKeyValueRow {
                label: qsTr("HEARTBEAT system_status")
                valueObjectName: "vegaSafety_systemStatusValue"
                value: (root._hasTelemetry && root.telemetry.sysStatusValid)
                           ? root.telemetry.systemStatusLabel
                           : qsTr("Unavailable")
                valueColor: (root._hasTelemetry && root.telemetry.sysStatusValid)
                                ? VEGATheme.textPrimary
                                : VEGATheme.muted
                labelColumnWidth: Math.round(ScreenTools.defaultFontPixelWidth * 18)
                showDivider: true
            }

            VEGAKeyValueRow {
                label: qsTr("CPU utilization")
                valueObjectName: "vegaSafety_cpuPctValue"
                value: {
                    if (!root._hasTelemetry) {
                        return qsTr("Unavailable")
                    }
                    if (root.telemetry.cpuPctValid) {
                        return root.telemetry.cpuPeakPctValid
                                   ? qsTr("%1% (peak %2%)")
                                         .arg(root.telemetry.cpuPct.toFixed(1))
                                         .arg(root.telemetry.cpuPeakPct.toFixed(1))
                                   : qsTr("%1%").arg(root.telemetry.cpuPct.toFixed(1))
                    }
                    if (root.telemetry.sysStatusValid) {
                        return qsTr("%1%").arg(root.telemetry.cpuLoadPct.toFixed(1))
                    }
                    return qsTr("Unavailable")
                }
                valueColor: (root._hasTelemetry && (root.telemetry.cpuPctValid || root.telemetry.sysStatusValid))
                                ? VEGATheme.textPrimary
                                : VEGATheme.muted
                labelColumnWidth: Math.round(ScreenTools.defaultFontPixelWidth * 18)
                showDivider: true
            }

            VEGAKeyValueRow {
                label: qsTr("RAM / stack peak")
                valueObjectName: "vegaSafety_ramPctValue"
                value: {
                    if (!root._hasTelemetry || !root.telemetry.ramPctValid) {
                        return qsTr("Unavailable")
                    }
                    return root.telemetry.stackPeakValid
                               ? qsTr("%1% · %2 B")
                                     .arg(root.telemetry.ramPct.toFixed(1))
                                     .arg(root.telemetry.stackPeakBytes.toFixed(0))
                               : qsTr("%1%").arg(root.telemetry.ramPct.toFixed(1))
                }
                valueColor: (root._hasTelemetry && root.telemetry.ramPctValid)
                                ? VEGATheme.textPrimary
                                : VEGATheme.muted
                labelColumnWidth: Math.round(ScreenTools.defaultFontPixelWidth * 18)
                showDivider: true
            }

            VEGAKeyValueRow {
                label: qsTr("Control loop / task maximum")
                valueObjectName: "vegaSafety_loopHzValue"
                value: {
                    if (!root._hasTelemetry || !root.telemetry.loopHzValid) {
                        return qsTr("Unavailable")
                    }
                    return root.telemetry.taskMaxValid
                               ? qsTr("%1 Hz · %2 µs")
                                     .arg(root.telemetry.loopHz.toFixed(0))
                                     .arg(root.telemetry.taskMaxUs.toFixed(0))
                               : qsTr("%1 Hz").arg(root.telemetry.loopHz.toFixed(0))
                }
                valueColor: (root._hasTelemetry && root.telemetry.loopHzValid)
                                ? VEGATheme.textPrimary
                                : VEGATheme.muted
                labelColumnWidth: Math.round(ScreenTools.defaultFontPixelWidth * 18)
                showDivider: true
            }
        }

        VEGAKeyValueRow {
            label: qsTr("Board temperature")
            value: (root._hasTelemetry && root.telemetry.boardTempValid)
                       ? qsTr("%1 °C").arg(root.telemetry.boardTempC.toFixed(1))
                       : qsTr("Unavailable")
            showDivider: true
        }

        VEGAKeyValueRow {
            label: qsTr("Task execution times (IMU / baro / MAVLink RX / TX)")
            value: {
                if (!root._hasTelemetry) {
                    return qsTr("Unavailable")
                }
                const hasAny = root.telemetry.taskImuValid || root.telemetry.taskBaroValid ||
                               root.telemetry.taskMavRxValid || root.telemetry.taskMavTxValid
                if (!hasAny) {
                    return qsTr("Unavailable")
                }
                const fmt = function(valid, val) { return valid ? val.toFixed(0) + "µs" : "--" }
                return qsTr("%1 / %2 / %3 / %4")
                           .arg(fmt(root.telemetry.taskImuValid, root.telemetry.taskImuUs))
                           .arg(fmt(root.telemetry.taskBaroValid, root.telemetry.taskBaroUs))
                           .arg(fmt(root.telemetry.taskMavRxValid, root.telemetry.taskMavRxUs))
                           .arg(fmt(root.telemetry.taskMavTxValid, root.telemetry.taskMavTxUs))
            }
            showDivider: true
        }

        VEGAKeyValueRow {
            label: qsTr("MAVLink comm drops / errors")
            value: (root._hasTelemetry && root.telemetry.sysStatusValid)
                       ? qsTr("%1% drop · %2 errors")
                             .arg(root.telemetry.commDropRatePct.toFixed(2))
                             .arg(root.telemetry.commErrors)
                       : qsTr("Unavailable")
            detail: (root._healthPollEntry && root._healthPollEntry.presentOnVehicle)
                        ? qsTr("HEALTH_POLL_MS = %1 (read-only)").arg(root._healthPollEntry.confirmedDisplayValue)
                        : qsTr("HEALTH_POLL_MS unavailable")
            showDivider: false
        }
    }

    VEGACard {
        Layout.fillWidth: true
        title: qsTr("Diagnostic Log")
        subtitle: qsTr("Recent STATUSTEXT health events (maximum 12)")

        RowLayout {
            Layout.fillWidth: true
            spacing: VEGATheme.controlGap

            QGCLabel {
                Layout.fillWidth: true
                text: root._hasTelemetry
                          ? qsTr("%1 event(s) captured").arg(root.telemetry.healthLogCount)
                          : qsTr("No telemetry model")
                color: VEGATheme.textSecondary
                font.pointSize: ScreenTools.smallFontPointSize
            }

            QGCButton {
                objectName: "vegaSafety_clearLogBtn"
                text: qsTr("Clear")
                enabled: root._hasTelemetry && root.telemetry.healthLogCount > 0
                onClicked: {
                    if (root.telemetry) {
                        root.telemetry.clearHealthLog()
                    }
                }
            }
        }

        ColumnLayout {
            objectName: "vegaSafety_diagLogList"
            Layout.fillWidth: true
            spacing: ScreenTools.defaultFontPixelHeight * 0.25

            QGCLabel {
                Layout.fillWidth: true
                visible: !root._hasTelemetry || root.telemetry.healthLogCount === 0
                text: qsTr("No STATUSTEXT events recorded in this session.")
                color: VEGATheme.muted
                font.pointSize: ScreenTools.smallFontPointSize
                wrapMode: Text.WordWrap
            }

            Repeater {
                model: root._hasTelemetry ? root.telemetry.healthLog : []

                ColumnLayout {
                    id: logEntry
                    required property var modelData
                    Layout.fillWidth: true
                    spacing: ScreenTools.defaultFontPixelHeight * 0.12

                    Rectangle {
                        Layout.fillWidth: true
                        implicitHeight: 1
                        color: VEGATheme.borderDivider
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: ScreenTools.defaultFontPixelWidth * 0.6

                        QGCLabel {
                            text: logEntry.modelData.severityLabel
                            color: {
                                if (logEntry.modelData.isCritical || logEntry.modelData.isWarning) {
                                    return VEGATheme.accent
                                }
                                return VEGATheme.textSecondary
                            }
                            font.pointSize: ScreenTools.smallFontPointSize
                            font.bold: true
                        }

                        Item { Layout.fillWidth: true }

                        QGCLabel {
                            text: logEntry.modelData.timestamp
                            color: VEGATheme.muted
                            font.pointSize: ScreenTools.smallFontPointSize
                        }
                    }

                    QGCLabel {
                        Layout.fillWidth: true
                        text: logEntry.modelData.text
                        color: VEGATheme.textPrimary
                        font.pointSize: ScreenTools.smallFontPointSize
                        wrapMode: Text.WordWrap
                    }
                }
            }
        }
    }

    VEGACard {
        Layout.fillWidth: true
        title: qsTr("Safety Actions")
        subtitle: qsTr("Arming, failsafe, geofence, and RTL commands remain disabled cleanly")

        Flow {
            Layout.fillWidth: true
            spacing: VEGATheme.controlGap

            QGCButton {
                objectName: "vegaSafety_btnTestArm"
                text: qsTr("Arm / Disarm Test")
                enabled: false
            }

            QGCButton {
                text: qsTr("Configure RC Failsafe")
                enabled: false
            }

            QGCButton {
                text: qsTr("Configure Battery Failsafe")
                enabled: false
            }

            QGCButton {
                text: qsTr("Enable Geofence")
                enabled: false
            }

            QGCButton {
                text: qsTr("Trigger Return to Launch")
                enabled: false
            }
        }
    }
}
