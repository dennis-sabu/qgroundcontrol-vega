pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts

VEGACard {
    id: root

    required property var activeVehicle
    required property var parameterController
    required property list<string> names

    Layout.fillWidth: true
    Repeater {
        model: root.names

        VEGAParamRowEditor {
            required property string modelData
            objectName: "vegaConfig_" + modelData
            Layout.fillWidth: true
            activeVehicle: root.activeVehicle
            parameterController: root.parameterController
            paramName: modelData
        }
    }
}
