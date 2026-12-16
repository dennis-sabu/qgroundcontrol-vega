pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts

import QGroundControl
import QGroundControl.Controls

VEGAPageShell {
    id: root
    objectName: "vegaSensors_root"

    property var activeVehicle: null
    property var capabilities: null
    property var telemetry: null
    property var parameterController: null

    readonly property bool _hasCaps: root.capabilities !== null
    readonly property bool _hasTelemetry: root.telemetry !== null
    readonly property bool _calibrationReady: root.activeVehicle !== null && root._hasTelemetry &&
                                               root.telemetry.linkActive && !root.telemetry.telemetryStale &&
                                               !root.activeVehicle.armed
    readonly property bool _imuCalibrationReady: root._calibrationReady && root._hasCaps &&
                                                  root.capabilities.imuState === VEGACapabilityModel.Available
    readonly property bool _baroCalibrationReady: root._calibrationReady && root._hasCaps &&
                                                   root.capabilities.baroState === VEGACapabilityModel.Available
    readonly property var _controller: root.parameterController
                                         ? root.parameterController
                                         : (root.activeVehicle && root.activeVehicle.autopilotPlugin
                                                ? root.activeVehicle.autopilotPlugin.parameterController
                                                : null)
    readonly property bool _twoColSensors: root.width >= VEGATheme.twoColBreakpoint

    readonly property var _imuBiasParams: [
        "GYRO_BIAS_X_MDPS",
        "GYRO_BIAS_Y_MDPS",
        "GYRO_BIAS_Z_MDPS",
        "ACCEL_BIAS_X_MG",
        "ACCEL_BIAS_Y_MG",
        "ACCEL_BIAS_Z_MG"
    ]

    readonly property var _baroParams: [
        "BARO_BASE_PA",
        "BARO_P_ALPHA",
        "BARO_T_ALPHA",
        "BARO_P_MEDIAN",
        "BARO_MIN_PA",
        "BARO_MAX_PA",
        "BARO_MAX_STEP_PA",
        "BARO_WARMUP",
        "BARO_BAD_MAX"
    ]

    readonly property var _imuFilterParams: [
        "IMU_ACC_ALPHA",
        "IMU_GYR_ALPHA",
        "IMU_TMP_ALPHA",
        "IMU_ACC_MEDIAN",
        "IMU_GYR_MEDIAN",
        "IMU_ACC_MAX_MG",
        "IMU_GYR_MAX_MDPS",
        "IMU_ACC_MAX_STEP",
        "IMU_GYR_MAX_STEP",
        "IMU_WARMUP",
        "IMU_BAD_MAX"
    ]

    readonly property var _readOnlyMetadataParams: [
        "CAL_SCHEMA",
        "CAL_VOLATILE",
        "MAG_SUPPORTED",
        "IMU_CAL_SAMPLES",
        "BARO_CAL_SAMPLES",
        "BARO_POLL_MS",
        "I2C_BUS",
        "I2C_HZ",
        "GNSS_UART",
        "GNSS_BAUD",
        "GNSS_POLL_BYTES"
    ]

    VEGAPageHeader {
        Layout.fillWidth: true
        title: qsTr("Sensors")
        description: qsTr("Live IMU, barometer, GNSS and magnetometer telemetry, plus RAM-only sensor parameters.")
    }

    VEGAPhaseNoticeBanner {
        objectName: "vegaSensors_calibrationAvailabilityBanner"
        Layout.fillWidth: true
        title: qsTr("Sensor settings and calibration")
        message: qsTr("A bare board can store sensor settings in RAM. Calibration requires detected hardware and a sensor build. Use measured offsets for an external HMC5883L. The USB configuration build skips all sensor probes.")
    }

    GridLayout {
        Layout.fillWidth: true
        columns: root._twoColSensors ? 2 : 1
        columnSpacing: VEGATheme.gridGap
        rowSpacing: VEGATheme.sectionSpacing

        VEGACard {
            Layout.fillWidth: true
            Layout.minimumWidth: 0
            Layout.preferredWidth: root._twoColSensors ? ScreenTools.defaultFontPixelWidth * 28 : -1
            Layout.fillHeight: root._twoColSensors
            Layout.alignment: Qt.AlignTop
            title: qsTr("Calibration")
            subtitle: qsTr("Calibration commands require a healthy sensor, live link, and disarmed vehicle")

            QGCLabel {
                Layout.fillWidth: true
                text: qsTr("Runtime actions")
                color: VEGATheme.textSecondary
                font.pointSize: ScreenTools.smallFontPointSize
            }

            QGCButton {
                objectName: "vegaSensors_btnGyroCal"
                Layout.fillWidth: true
                text: qsTr("Gyro Calibration")
                enabled: root._imuCalibrationReady
                onClicked: root.activeVehicle.startCalibration(MAVLink.CalibrationGyro)
            }

            QGCButton {
                objectName: "vegaSensors_btnAccelCal"
                Layout.fillWidth: true
                text: qsTr("Accelerometer Calibration")
                enabled: root._imuCalibrationReady
                onClicked: root.activeVehicle.startCalibration(MAVLink.CalibrationAccel)
            }

            QGCButton {
                Layout.fillWidth: true
                text: qsTr("Level Horizon")
                enabled: false
            }

            QGCButton {
                objectName: "vegaSensors_btnCompassCal"
                Layout.fillWidth: true
                text: qsTr("Compass Calibration")
                enabled: false
            }

            QGCButton {
                objectName: "vegaSensors_btnBaroCal"
                Layout.fillWidth: true
                text: qsTr("Barometer Calibration")
                enabled: root._baroCalibrationReady
                onClicked: root.activeVehicle.startCalibration(MAVLink.CalibrationPX4Pressure)
            }

            QGCLabel {
                Layout.fillWidth: true
                text: qsTr("Calibration is unavailable while armed, disconnected, or when the matching sensor is not reporting healthy samples.")
                color: VEGATheme.muted
                font.pointSize: ScreenTools.smallFontPointSize
                wrapMode: Text.WordWrap
            }
        }

        VEGACard {
            Layout.fillWidth: true
            Layout.minimumWidth: 0
            Layout.preferredWidth: root._twoColSensors ? ScreenTools.defaultFontPixelWidth * 44 : -1
            Layout.fillHeight: root._twoColSensors
            Layout.alignment: Qt.AlignTop
            title: qsTr("Live Sensor Telemetry")
            subtitle: qsTr("HIGHRES_IMU, SCALED_IMU, and GPS_RAW_INT")

            VEGAKeyValueRow {
                label: qsTr("IMU accelerometer")
                value: (root._hasTelemetry && root.telemetry.imuTelemetryValid)
                           ? qsTr("%1, %2, %3 m/s²")
                                 .arg(root.telemetry.accelMss.x.toFixed(2))
                                 .arg(root.telemetry.accelMss.y.toFixed(2))
                                 .arg(root.telemetry.accelMss.z.toFixed(2))
                           : qsTr("Unavailable")
                detail: root._hasCaps ? root.capabilities.imuDetail : ""
                showStatus: true
                statusState: root._hasCaps ? root.capabilities.imuState : VEGACapabilityModel.Unknown
                showDivider: true
            }

            VEGAKeyValueRow {
                label: qsTr("IMU gyroscope")
                value: (root._hasTelemetry && root.telemetry.imuTelemetryValid)
                           ? qsTr("%1, %2, %3 rad/s")
                                 .arg(root.telemetry.gyroRadS.x.toFixed(3))
                                 .arg(root.telemetry.gyroRadS.y.toFixed(3))
                                 .arg(root.telemetry.gyroRadS.z.toFixed(3))
                           : qsTr("Unavailable")
                detail: (root._hasTelemetry && root.telemetry.imuTempValid)
                            ? qsTr("Temperature %1 °C").arg(root.telemetry.imuTempC.toFixed(1))
                            : ""
                showDivider: true
            }

            VEGAKeyValueRow {
                label: qsTr("Barometer")
                value: (root._hasTelemetry && root.telemetry.baroTelemetryValid)
                           ? qsTr("%1 hPa · %2 m")
                                 .arg(root.telemetry.absPressureHpa.toFixed(1))
                                 .arg(root.telemetry.pressureAltM.toFixed(2))
                           : qsTr("Unavailable")
                detail: root._hasCaps ? root.capabilities.baroDetail : ""
                showStatus: true
                statusState: root._hasCaps ? root.capabilities.baroState : VEGACapabilityModel.Unknown
                showDivider: true
            }

            VEGAKeyValueRow {
                label: qsTr("GNSS receiver")
                value: {
                    if (!root._hasTelemetry || !root.telemetry.gnssTelemetryValid) {
                        return qsTr("Unavailable")
                    }
                    if (root.telemetry.gnssFixValid) {
                        const sats = root.telemetry.gnssSatellites >= 0 ? root.telemetry.gnssSatellites : 0
                        return qsTr("%1 · %2 sats").arg(root.telemetry.gnssFixLabel).arg(sats)
                    }
                    if (root.telemetry.gnssDetected) {
                        return root.telemetry.gnssSatellites >= 0
                                   ? qsTr("%1 (%2 sats)").arg(root.telemetry.gnssFixLabel).arg(root.telemetry.gnssSatellites)
                                   : root.telemetry.gnssFixLabel
                    }
                    return qsTr("No GPS")
                }
                detail: root._hasCaps ? root.capabilities.gnssDetail : ""
                showStatus: true
                statusState: root._hasCaps ? root.capabilities.gnssState : VEGACapabilityModel.Unknown
                showDivider: true
            }

            VEGAKeyValueRow {
                label: qsTr("Magnetometer")
                detail: root._hasCaps ? root.capabilities.magDetail : ""
                showStatus: true
                statusObjectName: "vegaSensors_magBadge"
                statusState: root._hasCaps ? root.capabilities.magState : VEGACapabilityModel.Unsupported
                showDivider: false
            }
        }
    }

    VEGACard {
        Layout.fillWidth: true
        title: qsTr("IMU Bias Offsets (RAM-Only)")
        subtitle: qsTr("Applied to gyro (mdps) and accelerometer (mg) readings; resets on reboot")

        Repeater {
            model: root._imuBiasParams

            VEGAParamRowEditor {
                required property string modelData
                objectName: "vegaSensors_param_" + modelData
                Layout.fillWidth: true
                parameterController: root._controller
                activeVehicle: root.activeVehicle
                paramName: modelData
            }
        }
    }

    VEGACard {
        Layout.fillWidth: true
        title: qsTr("Barometer Reference and Filters (RAM-Only)")
        subtitle: qsTr("BARO_BASE_PA reference and BMP180 filter/health bounds")

        Repeater {
            model: root._baroParams

            VEGAParamRowEditor {
                required property string modelData
                objectName: "vegaSensors_param_" + modelData
                Layout.fillWidth: true
                parameterController: root._controller
                activeVehicle: root.activeVehicle
                paramName: modelData
            }
        }
    }

    VEGACard {
        Layout.fillWidth: true
        title: qsTr("IMU Filters and Health Thresholds (RAM-Only)")
        subtitle: qsTr("Low-pass alphas, median filters, plausibility limits, warmup and fault tolerance")

        Repeater {
            model: root._imuFilterParams

            VEGAParamRowEditor {
                required property string modelData
                objectName: "vegaSensors_param_" + modelData
                Layout.fillWidth: true
                parameterController: root._controller
                activeVehicle: root.activeVehicle
                paramName: modelData
            }
        }
    }

    VEGASettingsCard {
        activeVehicle: root.activeVehicle
        parameterController: root.parameterController
        title: qsTr("IMU sampling")
        subtitle: qsTr("Changes are stored in RAM. A connected IMU is required to check the measurements.")
        names: ["IMU_POLL_MS", "IMU_ERR_BACKOFF", "IMU_DLPF_CFG", "IMU_GYRO_FSR", "IMU_ACCEL_FSR", "IMU_SMPLRT_DIV"]
    }

    VEGASettingsCard {
        activeVehicle: root.activeVehicle
        parameterController: root.parameterController
        title: qsTr("GNSS quality")
        subtitle: qsTr("These checks require a firmware profile with a GPS port and an attached receiver.")
        names: ["GNSS_ACT_TO_MS", "GNSS_STALE_MS", "GNSS_MIN_SATS", "GNSS_MAX_HDOP"]
    }

    VEGASettingsCard {
        activeVehicle: root.activeVehicle
        parameterController: root.parameterController
        title: qsTr("External compass offsets")
        subtitle: qsTr("The sensor build subtracts these offsets in milligauss. A driver being present does not mean a sensor has been detected.")
        names: ["MAG_BIAS_X_MG", "MAG_BIAS_Y_MG", "MAG_BIAS_Z_MG"]
    }

    VEGACard {
        Layout.fillWidth: true
        title: qsTr("Calibration and Bus Metadata")
        subtitle: qsTr("Compile-time firmware constants confirmed via MAVLink PARAM_VALUE")

        Repeater {
            model: root._readOnlyMetadataParams

            VEGAKeyValueRow {
                required property string modelData
                required property int index
                property var _entry: root._controller ? root._controller.entryForName(modelData) : null
                label: modelData
                value: (_entry && _entry.presentOnVehicle) ? _entry.confirmedDisplayValue : qsTr("Unavailable")
                detail: _entry ? _entry.shortDescription : ""
                showDivider: index < root._readOnlyMetadataParams.length - 1
            }
        }
    }
}
