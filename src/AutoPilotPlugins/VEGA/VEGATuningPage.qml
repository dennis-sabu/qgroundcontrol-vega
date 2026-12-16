import QtQuick
import QtQuick.Layouts

import QGroundControl
import QGroundControl.Controls

VEGAPageShell {
    id: root
    objectName: "vegaTuning_root"

    property var activeVehicle: null
    property var capabilities: null
    property var parameterController: null

    readonly property bool _hasCaps: capabilities !== null

    VEGAPageHeader {
        Layout.fillWidth: true
        title: qsTr("Tuning")
        description: qsTr("Write and verify estimator and controller settings in board RAM.")
    }

    VEGASettingsCard {
        activeVehicle: root.activeVehicle
        parameterController: root.parameterController
        title: qsTr("Attitude estimator")
        subtitle: qsTr("The USB configuration build stores these values without running the estimator.")
        names: ["ATT_KP_MP", "ATT_KI_MP", "ATT_ACC_MIN_MG", "ATT_ACC_MAX_MG", "ATT_INT_MRAD", "ATT_MAX_GYR_DPS", "ATT_MAX_ACC_G"]
    }

    VEGASettingsCard {
        activeVehicle: root.activeVehicle
        parameterController: root.parameterController
        title: qsTr("Roll PID")
        subtitle: qsTr("Bench settings only. The control loop and motor outputs remain disabled.")
        names: ["PID_ROLL_KP_MP", "PID_ROLL_KI_MP", "PID_ROLL_KD_MP"]
    }

    VEGASettingsCard {
        activeVehicle: root.activeVehicle
        parameterController: root.parameterController
        title: qsTr("Pitch PID")
        subtitle: qsTr("Bench settings only. The control loop and motor outputs remain disabled.")
        names: ["PID_PITCH_KP_MP", "PID_PITCH_KI_MP", "PID_PITCH_KD_MP"]
    }

    VEGASettingsCard {
        activeVehicle: root.activeVehicle
        parameterController: root.parameterController
        title: qsTr("Yaw PID")
        subtitle: qsTr("Bench settings only. The control loop and motor outputs remain disabled.")
        names: ["PID_YAW_KP_MP", "PID_YAW_KI_MP", "PID_YAW_KD_MP"]
    }
}
