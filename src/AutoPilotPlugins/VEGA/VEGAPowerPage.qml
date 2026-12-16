import QtQuick
import QtQuick.Layouts

import QGroundControl
import QGroundControl.Controls

VEGAPageShell {
    id: root
    objectName: "vegaPower_root"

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
    readonly property var _adcPollEntry: root._controller ? root._controller.entryForName("ADC_POLL_MS") : null

    function _powerHealthToCapState(state) {
        // Matches VEGATelemetryModel::PowerHealthState (0=Unknown, 1=Normal, 2=Warning, 3=Critical, 4=NotDetected)
        switch (state) {
        case 1:
            return VEGACapabilityModel.Available
        case 2:
            return VEGACapabilityModel.NotYetVerified
        case 3:
        case 4:
            return VEGACapabilityModel.NotDetected
        case 0:
        default:
            return VEGACapabilityModel.Unknown
        }
    }

    VEGAPageHeader {
        Layout.fillWidth: true
        title: qsTr("Power & Battery")
        description: qsTr("Displays genuine ADC battery voltage from SYS_STATUS, PWR_RIP ripple, and power_mon threshold classification.")
    }

    VEGAPhaseNoticeBanner {
        objectName: "vegaPower_unsupportedNote"
        Layout.fillWidth: true
        title: qsTr("Voltage monitoring")
        message: qsTr("The USB configuration build stores battery settings without sampling the ADC. Live voltage needs a connected divider and a sensor build. Current and capacity require additional hardware and firmware.")
    }

    VEGACard {
        Layout.fillWidth: true
        title: qsTr("Measured Power Telemetry")
        subtitle: qsTr("SYS_STATUS voltage_battery and NAMED_VALUE_FLOAT PWR_RIP")

        VEGAKeyValueRow {
            label: qsTr("Measured Battery Voltage (ADC 4x Divider)")
            detail: root._hasCaps ? root.capabilities.batteryDetail : qsTr("Awaiting SYS_STATUS battery telemetry")
            valueObjectName: "vegaPower_voltageValue"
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
            showDivider: true
        }

        VEGAKeyValueRow {
            label: qsTr("Power Rail Ripple (PWR_RIP)")
            detail: qsTr("Peak-to-peak ripple reported via NAMED_VALUE_FLOAT PWR_RIP")
            valueObjectName: "vegaPower_rippleValue"
            value: (root._hasTelemetry && root.telemetry.powerRippleValid)
                       ? qsTr("%1 mV").arg(root.telemetry.powerRippleMv.toFixed(1))
                       : qsTr("Unavailable")
            valueColor: (root._hasTelemetry && root.telemetry.powerRippleValid)
                            ? VEGATheme.textPrimary
                            : VEGATheme.muted
            showDivider: true
        }

        VEGAKeyValueRow {
            label: qsTr("ADC Sampling Period (ADC_POLL_MS · Read-Only)")
            value: (root._adcPollEntry && root._adcPollEntry.presentOnVehicle)
                       ? root._adcPollEntry.confirmedDisplayValue
                       : qsTr("Unavailable")
            detail: qsTr("12-bit 3.3 V ADC with 4.0x divider (13.20 V full-scale)")
            showDivider: false
        }
    }

    VEGACard {
        Layout.fillWidth: true
        title: qsTr("Voltage and ripple status")
        subtitle: qsTr("Uses the confirmed board limits when available.")

        VEGAKeyValueRow {
            label: qsTr("Live Threshold Classification")
            detail: root._hasTelemetry
                        ? root.telemetry.powerHealthDetail
                        : qsTr("Awaiting SYS_STATUS power telemetry")
            showStatus: true
            statusObjectName: "vegaPower_thresholdStatusBadge"
            statusState: root._hasTelemetry
                            ? root._powerHealthToCapState(root.telemetry.powerHealthState)
                            : VEGACapabilityModel.Unknown
            statusLabel: root._hasTelemetry ? root.telemetry.powerHealthLabel : ""
            showDivider: true
        }

    }

    VEGASettingsCard {
        activeVehicle: root.activeVehicle
        parameterController: root.parameterController
        title: qsTr("Battery thresholds")
        subtitle: qsTr("Set the divider scale and limits in millivolts. These settings do not trigger flight actions.")
        names: ["BATT_ADC_FS_MV", "BATT_PRES_MV", "BATT_WARN_LO_MV", "BATT_CRIT_LO_MV", "BATT_WARN_HI_MV", "BATT_CRIT_HI_MV", "BATT_MAX_DV_MV", "BATT_RIPPLE_MV"]
    }

    VEGACard {
        Layout.fillWidth: true
        title: qsTr("Additional battery measurements")
        subtitle: qsTr("The current profile does not measure battery current or capacity.")

        VEGAKeyValueRow {
            label: qsTr("Battery Current (A) & Consumed (mAh)")
            detail: qsTr("SYS_STATUS.current_battery = -1 (no current shunt / INA219)")
            showStatus: true
            statusObjectName: "vegaPower_currentBadge"
            statusState: (root._hasCaps && root.capabilities.batteryCurrentKnown)
                            ? VEGACapabilityModel.Available
                            : VEGACapabilityModel.Unsupported
            showDivider: true
        }

        VEGAKeyValueRow {
            label: qsTr("Remaining Capacity (%) / Power (W) / Cell Voltages")
            detail: qsTr("SYS_STATUS.battery_remaining = 255; BATTERY_STATUS (147) not emitted")
            showStatus: true
            statusObjectName: "vegaPower_percentBadge"
            statusState: (root._hasCaps && root.capabilities.batteryPercentKnown)
                            ? VEGACapabilityModel.Available
                            : VEGACapabilityModel.Unsupported
            showDivider: false
        }
    }
}
