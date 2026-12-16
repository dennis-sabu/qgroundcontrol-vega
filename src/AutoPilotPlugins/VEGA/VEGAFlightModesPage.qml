import QtQuick
import QtQuick.Layouts

import QGroundControl
import QGroundControl.Controls

VEGAPageShell {
    id: root
    objectName: "vegaFlightModes_root"

    property var activeVehicle: null
    property var capabilities: null
    property var parameterController: null
    property var telemetry: null

    readonly property bool _hasCaps: capabilities !== null
    readonly property bool _hasTelemetry: telemetry !== null

    VEGAPageHeader {
        Layout.fillWidth: true
        title: qsTr("Flight Modes")
        description: qsTr("Reported mode state and mode-switching capability.")
    }

    VEGAPhaseNoticeBanner {
        Layout.fillWidth: true
        title: qsTr("Reported flight mode")
        message: qsTr("The bench build displays heartbeat mode IDs for diagnostics. Mode changes and RC control are disabled.")
    }

    VEGASettingsCard {
        activeVehicle: root.activeVehicle
        parameterController: root.parameterController
        title: qsTr("Mode switch")
        subtitle: qsTr("Select an unused channel from 1 to 16. The six equal switch ranges span 1000 to 2000 µs. Assignments are stored for preview only.")
        names: ["MODE_CH", "MODE_SLOT1", "MODE_SLOT2", "MODE_SLOT3", "MODE_SLOT4", "MODE_SLOT5", "MODE_SLOT6"]
    }

    VEGACard {
        Layout.fillWidth: true
        title: qsTr("Receiver preview")
        VEGAKeyValueRow {
            label: qsTr("Selected switch position")
            value: {
                const t = root.telemetry
                const c = root.parameterController
                const ch = c ? c.entryForName("MODE_CH") : null
                if (!ch || !ch.presentOnVehicle || !t || !t.linkActive || t.telemetryStale ||
                    !t.rcTelemetryValid || t.sbusState !== 1 || ch.confirmedValue < 1 ||
                    ch.confirmedValue > t.rcRawCount) {
                    return qsTr("Waiting for live SBUS input")
                }
                const pulse = t.rcChannels[ch.confirmedValue - 1]
                if (!Number.isFinite(pulse) || pulse < 800 || pulse > 2200) {
                    return qsTr("Invalid channel value")
                }
                const slot = 1 + Math.min(5, Math.max(0, Math.floor((pulse - 1000) * 6 / 1000)))
                const entry = c.entryForName("MODE_SLOT" + slot)
                return entry && entry.presentOnVehicle
                        ? qsTr("Position %1 · %2").arg(slot).arg(entry.confirmedDisplayValue)
                        : qsTr("Assignment unavailable")
            }
            showDivider: false
        }
    }

    VEGACard {
        Layout.fillWidth: true
        title: qsTr("Reported Mode")
        subtitle: qsTr("Read-only HEARTBEAT state")

        VEGAKeyValueRow {
            objectName: "vegaFlightModes_modeValue"
            label: qsTr("Current reported mode and arm state")
            value: {
                if (root._hasTelemetry && root.telemetry.linkActive) {
                    return qsTr("%1 · %2").arg(root.telemetry.flightModeLabel).arg(root.telemetry.armed ? qsTr("Armed") : qsTr("Disarmed"))
                }
                if (root._hasCaps && root.capabilities.currentFlightModeLabel !== "") {
                    return root.capabilities.currentFlightModeLabel
                }
                return qsTr("Unknown")
            }
            detail: root._hasTelemetry
                        ? qsTr("HEARTBEAT base_mode=%1 · custom_mode=%2").arg(root.telemetry.baseMode).arg(root.telemetry.customMode)
                        : ""
            showDivider: true
        }

        VEGAKeyValueRow {
            label: qsTr("Mode switching")
            detail: root._hasCaps ? root.capabilities.flightModesDetail : ""
            showStatus: true
            statusState: root._hasCaps ? root.capabilities.flightModesState : VEGACapabilityModel.Unknown
            showDivider: false
        }

        Flow {
            Layout.fillWidth: true
            spacing: VEGATheme.controlGap

            QGCComboBox {
                objectName: "vegaFlightModes_modeSelect"
                Layout.preferredWidth: ScreenTools.defaultFontPixelWidth * 22
                enabled: root.activeVehicle !== null && root.activeVehicle.flightModeSetAvailable &&
                         root.activeVehicle.flightModes.length > 0
                model: root.activeVehicle !== null ? root.activeVehicle.flightModes : []
                currentIndex: root.activeVehicle !== null
                              ? root.activeVehicle.flightModes.indexOf(root.activeVehicle.flightMode) : -1
                onActivated: function(index) {
                    if (root.activeVehicle !== null && index >= 0) {
                        root.activeVehicle.flightMode = model[index]
                    }
                }
            }

            QGCLabel {
                text: qsTr("Mode changes are disabled during bench tests.")
                color: VEGATheme.muted
                font.pointSize: ScreenTools.smallFontPointSize
                wrapMode: Text.WordWrap
            }
        }
    }
}
