import QtQuick
import QtQuick.Layouts

import QGroundControl
import QGroundControl.Controls

VEGAPageShell {
    id: root

    property var activeVehicle: null
    property var capabilities: null
    property var parameterController: null

    readonly property bool _hasCaps: capabilities !== null

    VEGAPageHeader {
        Layout.fillWidth: true
        title: qsTr("Motors")
        description: qsTr("Reports motor output, ESC, and actuator capability state.")
    }

    VEGAPhaseNoticeBanner {
        Layout.fillWidth: true
        title: qsTr("Motor output is disabled")
        message: qsTr("The bench firmware locks MOTOR_ENABLE at zero. Keep actuators disconnected.")
    }

    VEGASettingsCard {
        activeVehicle: root.activeVehicle
        parameterController: root.parameterController
        title: qsTr("Mixer and output assignments")
        subtitle: qsTr("Use a decimal map with four distinct output indices from 0 to 7. The default 12816 (0x3210) assigns outputs 1 through 4. These edits cannot start motors.")
        names: ["MIX_IDLE_US", "MIX_MIN_US", "MIX_MAX_US", "MOTOR_PWM_HZ", "MOTOR_MAP"]
    }

    VEGACard {
        Layout.fillWidth: true
        title: qsTr("Actuator Subsystem Status")
        subtitle: qsTr("Firmware PWM and mixer state")

        VEGAKeyValueRow {
            label: qsTr("PWM / ESC Output Path")
            detail: root._hasCaps ? root.capabilities.motorOutputDetail : ""
            showStatus: true
            statusState: root._hasCaps ? root.capabilities.motorOutputState : VEGACapabilityModel.Unknown
            showDivider: true
        }

        VEGAKeyValueRow {
            label: qsTr("Motor Test Command")
            detail: qsTr("The bench firmware rejects motor test commands.")
            showStatus: true
            statusState: root._hasCaps ? root.capabilities.motorOutputState : VEGACapabilityModel.Unknown
            showDivider: false
        }
    }
}
