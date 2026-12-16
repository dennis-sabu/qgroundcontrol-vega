#include "VEGATelemetryModel.h"

#include <cmath>
#include <cstdint>
#include <cstring>

#include <QtCore/QDateTime>
#include <QtCore/QVariantMap>
#include <QtCore/QtMath>
#include <QtCore/QtNumeric>

#include "BatteryFactGroupListModel.h"
#include "Fact.h"
#include "FactGroup.h"
#include "FirmwarePlugin.h"
#include "MAVLinkLib.h"
#include "MavlinkSettings.h"
#include "MissionCommandTree.h"
#include "MissionManager.h"
#include "QGCLoggingCategory.h"
#include "QGCMAVLink.h"
#include "QmlObjectListModel.h"
#include "SettingsManager.h"
#include "VEGAAutoPilotPlugin.h"
#include "VEGAParameterController.h"
#include "Vehicle.h"
#include "VehicleFactGroup.h"
#include "VehicleLinkManager.h"
#include "VehicleTypes.h"

QGC_LOGGING_CATEGORY(VEGATelemetryModelLog, "AutoPilotPlugins.VEGA.VEGATelemetryModel")

namespace {

constexpr uint16_t kHighresImuAccelGyroMask = 0x003FU;
constexpr uint16_t kHighresImuBaroMask = 0x0200U | 0x0800U;
constexpr uint16_t kHighresImuTempMask = 0x1000U;


bool setTelemetryBool(bool& field, bool next)
{
    if (field == next) {
        return false;
    }
    field = next;
    return true;
}

bool setTelemetryInt(int& field, int next)
{
    if (field == next) {
        return false;
    }
    field = next;
    return true;
}

bool setTelemetryDouble(double& field, double next)
{
    if (qIsNaN(field) && qIsNaN(next)) {
        return false;
    }
    if (field == next) {
        return false;
    }
    field = next;
    return true;
}

bool setTelemetryString(QString& field, const QString& next)
{
    if (field == next) {
        return false;
    }
    field = next;
    return true;
}

bool setTelemetryVec3(QVector3D& field, const QVector3D& next)
{
    if (field == next) {
        return false;
    }
    field = next;
    return true;
}

QString telemetrySystemStatusToString(uint8_t mavState)
{
    switch (mavState) {
        case MAV_STATE_UNINIT:
            return QStringLiteral("Uninit");
        case MAV_STATE_BOOT:
            return QStringLiteral("Boot");
        case MAV_STATE_CALIBRATING:
            return QStringLiteral("Calibrating");
        case MAV_STATE_STANDBY:
            return QStringLiteral("Standby");
        case MAV_STATE_ACTIVE:
            return QStringLiteral("Active");
        case MAV_STATE_CRITICAL:
            return QStringLiteral("Critical");
        case MAV_STATE_EMERGENCY:
            return QStringLiteral("Emergency");
        case MAV_STATE_POWEROFF:
            return QStringLiteral("Poweroff");
        case MAV_STATE_FLIGHT_TERMINATION:
            return QStringLiteral("Flight Termination");
        default:
            return QStringLiteral("Unknown");
    }
}

QString telemetryGnssFixToString(int fixType)
{
    switch (fixType) {
        case GPS_FIX_TYPE_NO_GPS:
            return QStringLiteral("No GPS");
        case GPS_FIX_TYPE_NO_FIX:
            return QStringLiteral("No Fix");
        case GPS_FIX_TYPE_2D_FIX:
            return QStringLiteral("2D Fix");
        case GPS_FIX_TYPE_3D_FIX:
            return QStringLiteral("3D Fix");
        case GPS_FIX_TYPE_DGPS:
            return QStringLiteral("DGPS");
        case GPS_FIX_TYPE_RTK_FLOAT:
            return QStringLiteral("RTK Float");
        case GPS_FIX_TYPE_RTK_FIXED:
            return QStringLiteral("RTK Fixed");
        default:
            return QStringLiteral("Unknown");
    }
}

QString telemetrySysHealthCodeToString(int code)
{
    switch (code) {
        case 0:
            return QStringLiteral("Normal");
        case 1:
            return QStringLiteral("Warning");
        case 2:
            return QStringLiteral("Critical");
        default:
            return QStringLiteral("Unknown");
    }
}

QString telemetrySeverityToString(uint8_t severity)
{
    switch (severity) {
        case MAV_SEVERITY_EMERGENCY:
            return QStringLiteral("Emergency");
        case MAV_SEVERITY_ALERT:
            return QStringLiteral("Alert");
        case MAV_SEVERITY_CRITICAL:
            return QStringLiteral("Critical");
        case MAV_SEVERITY_ERROR:
            return QStringLiteral("Error");
        case MAV_SEVERITY_WARNING:
            return QStringLiteral("Warning");
        case MAV_SEVERITY_NOTICE:
            return QStringLiteral("Notice");
        case MAV_SEVERITY_INFO:
            return QStringLiteral("Info");
        case MAV_SEVERITY_DEBUG:
            return QStringLiteral("Debug");
        default:
            return QStringLiteral("Unknown");
    }
}

QString extractTelemetryNvfName(const char* rawName, size_t maxLen)
{
    const size_t len = strnlen(rawName, maxLen);
    return QString::fromLatin1(rawName, static_cast<int>(len));
}

QString extractTelemetryStatusText(const mavlink_statustext_t& msg)
{
    const size_t len = strnlen(msg.text, sizeof(msg.text));
    return QString::fromUtf8(msg.text, static_cast<int>(len)).trimmed();
}

}  // namespace

VEGATelemetryModel::VEGATelemetryModel(Vehicle* vehicle, QObject* parent)
    : QObject(parent)
    , _vehicle(vehicle)
{
    if (!_vehicle) {
        qCWarning(VEGATelemetryModelLog) << "Constructed with null Vehicle";
        return;
    }

    _staleWatchdogTimer.setInterval(500);
    connect(&_staleWatchdogTimer, &QTimer::timeout, this, &VEGATelemetryModel::_onStaleWatchdogTimeout);
    _staleWatchdogTimer.start();

    _connectVehicleSignals();
    _connectPrimaryBatteryFallback();
    _updateLinkActiveState();
    _onVehicleModeOrArmChanged();
    _syncBatteryFromSources();
    _updatePowerHealthView();
}

VEGATelemetryModel::~VEGATelemetryModel() = default;

void VEGATelemetryModel::clearHealthLog()
{
    if (_healthLog.isEmpty()) {
        return;
    }

    _healthLog.clear();
    emit healthLogChanged();
}

void VEGATelemetryModel::clearCommandHistory()
{
    if (_commandHistory.isEmpty() && (_unexpectedAckCount == 0)) {
        return;
    }

    _commandHistory.clear();
    _unexpectedAckCount = 0;
    emit commandHistoryChanged();
}

void VEGATelemetryModel::requestAutopilotCapabilities()
{
    if (!_vehicle || !_linkActive) {
        _appendCommandHistory(MAV_CMD_REQUEST_AUTOPILOT_CAPABILITIES, QStringLiteral("No Link"),
                              tr("Cannot request AUTOPILOT_VERSION while link is inactive"), true);
        return;
    }

    _vehicle->sendMavCommand(_vehicle->defaultComponentId(), MAV_CMD_REQUEST_AUTOPILOT_CAPABILITIES, false, 1.0f);
}

void VEGATelemetryModel::requestTelemetrySnapshot(int messageId)
{
    if (!_vehicle || !_linkActive) {
        _appendCommandHistory(MAV_CMD_REQUEST_MESSAGE, QStringLiteral("No Link"),
                              tr("Cannot request MAVLink message %1 while link is inactive").arg(messageId), true);
        return;
    }

    _vehicle->sendMavCommand(_vehicle->defaultComponentId(), MAV_CMD_REQUEST_MESSAGE, false,
                             static_cast<float>(messageId));
}

void VEGATelemetryModel::refreshMissionFromVehicle()
{
    if (!_vehicle || !_linkActive || _telemetryStale) {
        _missionSyncStatus = tr("Disconnected");
        _missionLastError = tr("Wait for fresh vehicle telemetry before requesting a mission.");
        emit missionStatusChanged();
        return;
    }

    MissionManager* const missionMgr = _vehicle->missionManager();
    if (!missionMgr || missionMgr->inProgress()) {
        return;
    }

    _missionSyncStatus = tr("Downloading");
    _missionLastError.clear();
    emit missionStatusChanged();
    missionMgr->loadFromVehicle();
}

void VEGATelemetryModel::probeCommand(int commandId, float param1)
{
    if (!_vehicle || !_linkActive) {
        _appendCommandHistory(commandId, QStringLiteral("No Link"),
                              tr("Cannot transmit command while link is inactive"), true);
        return;
    }

    // A probe must not start an operation on an older board image.
    switch (commandId) {
        case MAV_CMD_COMPONENT_ARM_DISARM:
            if (param1 == 0.0f) {
                break;
            }
            [[fallthrough]];
        case MAV_CMD_DO_MOTOR_TEST:
        case MAV_CMD_NAV_TAKEOFF:
        case MAV_CMD_NAV_LAND:
        case MAV_CMD_NAV_RETURN_TO_LAUNCH:
        case MAV_CMD_MISSION_START:
        case MAV_CMD_DO_SET_MODE:
            _appendCommandHistory(commandId, tr("Blocked"), tr("Flight commands are disabled on the bench."), true);
            return;
        default:
            break;
    }

    _vehicle->sendMavCommand(_vehicle->defaultComponentId(), static_cast<MAV_CMD>(commandId), false, param1);
}

void VEGATelemetryModel::setStaleTimeoutMs(int timeoutMs)
{
    _staleTimeoutMs = qMax(50, timeoutMs);
    evaluateStaleness();
}

void VEGATelemetryModel::evaluateStaleness()
{
    _onStaleWatchdogTimeout();
}

bool VEGATelemetryModel::missionUploadSupported() const
{
    if (!_vehicle) {
        return false;
    }

    const FirmwarePlugin* const plugin = _vehicle->firmwarePlugin();
    return plugin ? plugin->supportsMissionUpload(_vehicle) : false;
}

bool VEGATelemetryModel::tlogSaveEnabled() const
{
    MavlinkSettings* const mavSettings = SettingsManager::instance()->mavlinkSettings();
    return mavSettings && mavSettings->telemetrySave()->rawValue().toBool();
}

bool VEGATelemetryModel::tlogSaveNotArmedEnabled() const
{
    MavlinkSettings* const mavSettings = SettingsManager::instance()->mavlinkSettings();
    return mavSettings && mavSettings->telemetrySaveNotArmed()->rawValue().toBool();
}

QString VEGATelemetryModel::tlogStatusLabel() const
{
    if (!tlogSaveEnabled()) {
        return tr("Disabled in QGC MAVLink Settings");
    }
    if (!tlogSaveNotArmedEnabled() && !_armed) {
        return tr(
            "Active only while armed (enable 'Save telemetry log even if vehicle was not armed' for disarmed bench "
            "logs)");
    }
    return tr("Recording active (.tlog saved on disconnect)");
}

void VEGATelemetryModel::_connectVehicleSignals()
{
    if (!_vehicle) {
        return;
    }

    connect(_vehicle, &Vehicle::mavlinkMessageReceived, this, &VEGATelemetryModel::_onMavlinkMessageReceived,
            Qt::UniqueConnection);
    connect(_vehicle, &Vehicle::armedChanged, this, &VEGATelemetryModel::_onVehicleModeOrArmChanged,
            Qt::UniqueConnection);
    connect(_vehicle, &Vehicle::flightModeChanged, this, &VEGATelemetryModel::_onVehicleModeOrArmChanged,
            Qt::UniqueConnection);
    connect(_vehicle, &Vehicle::mavCommandResult, this, &VEGATelemetryModel::_onMavCommandResult, Qt::UniqueConnection);

    if (MissionManager* const missionMgr = _vehicle->missionManager()) {
        connect(missionMgr, &MissionManager::newMissionItemsAvailable, this,
                &VEGATelemetryModel::_onMissionItemsAvailable, Qt::UniqueConnection);
        connect(missionMgr, &MissionManager::error, this, &VEGATelemetryModel::_onMissionError, Qt::UniqueConnection);
        connect(missionMgr, &MissionManager::inProgressChanged, this, &VEGATelemetryModel::_onMissionInProgressChanged,
                Qt::UniqueConnection);
    }

    if (MavlinkSettings* const mavSettings = SettingsManager::instance()->mavlinkSettings()) {
        connect(mavSettings->telemetrySave(), &Fact::rawValueChanged, this, &VEGATelemetryModel::tlogSettingsChanged,
                Qt::UniqueConnection);
        connect(mavSettings->telemetrySaveNotArmed(), &Fact::rawValueChanged, this,
                &VEGATelemetryModel::tlogSettingsChanged, Qt::UniqueConnection);
    }

    if (VehicleLinkManager* const linkMgr = _vehicle->vehicleLinkManager()) {
        connect(linkMgr, &VehicleLinkManager::communicationLostChanged, this, &VEGATelemetryModel::_onLinkStateChanged,
                Qt::UniqueConnection);
        connect(linkMgr, &VehicleLinkManager::primaryLinkChanged, this, &VEGATelemetryModel::_onLinkStateChanged,
                Qt::UniqueConnection);
    }

    if (FactGroup* const vehicleFacts = _vehicle->vehicleFactGroup()) {
        if (auto* const vfg = qobject_cast<VehicleFactGroup*>(vehicleFacts)) {
            for (Fact* const fact :
                 {vfg->roll(), vfg->pitch(), vfg->heading(), vfg->rollRate(), vfg->pitchRate(), vfg->yawRate()}) {
                if (fact) {
                    connect(fact, &Fact::rawValueChanged, this, &VEGATelemetryModel::_onAttitudeFactChanged,
                            Qt::UniqueConnection);
                }
            }
        }
    }

    if (QmlObjectListModel* const batteries = _vehicle->batteries()) {
        connect(batteries, &QmlObjectListModel::countChanged, this, &VEGATelemetryModel::_onBatteriesChanged,
                Qt::UniqueConnection);
    }
}

void VEGATelemetryModel::_connectPrimaryBatteryFallback()
{
    if (!_vehicle) {
        return;
    }

    QmlObjectListModel* const batteries = _vehicle->batteries();
    if (!batteries || (batteries->count() == 0)) {
        return;
    }

    BatteryFactGroup* const primaryBattery = qobject_cast<BatteryFactGroup*>(batteries->get(0));
    if (!primaryBattery || (primaryBattery == _fallbackBattery)) {
        return;
    }

    _fallbackBattery = primaryBattery;
    for (Fact* const fact :
         {primaryBattery->voltage(), primaryBattery->current(), primaryBattery->percentRemaining()}) {
        if (fact) {
            connect(fact, &Fact::rawValueChanged, this, &VEGATelemetryModel::_onFallbackBatteryChanged,
                    Qt::UniqueConnection);
        }
    }
}

void VEGATelemetryModel::_onLinkStateChanged()
{
    const bool wasActive = _linkActive;
    _updateLinkActiveState();

    if (!_linkActive) {
        _missionItemCount = 0;
        _missionSyncStatus = tr("Disconnected");
        _missionLastError = tr("Vehicle link lost. Wait for telemetry, then sync the mission again.");
        emit missionStatusChanged();
        _resetLiveTelemetry();
        return;
    }

    if (wasActive != _linkActive) {
        emit telemetryChanged();
    }
}

void VEGATelemetryModel::_updateLinkActiveState()
{
    if (!_vehicle) {
        _linkActive = false;
        return;
    }

    VehicleLinkManager* const linkMgr = _vehicle->vehicleLinkManager();
    const bool hasPrimaryLink = linkMgr && !linkMgr->primaryLink().expired();
    const bool commLost = linkMgr && linkMgr->communicationLost();
    _linkActive = hasPrimaryLink && !commLost;
}

void VEGATelemetryModel::_resetLiveTelemetry()
{
    bool changed = false;

    _lastTelemetryTimer.invalidate();
    changed |= setTelemetryBool(_telemetryStale, false);
    changed |= setTelemetryBool(_armed, false);
    changed |= setTelemetryInt(_baseMode, 0);
    changed |= setTelemetryBool(_airspeedValid, false);
    changed |= setTelemetryDouble(_airspeedMs, 0.0);
    if (_customMode != 0U) {
        _customMode = 0U;
        changed = true;
    }
    changed |= setTelemetryString(_flightModeLabel, QStringLiteral("PreFlight"));

    changed |= setTelemetryBool(_sysStatusValid, false);
    changed |= setTelemetryInt(_systemStatus, -1);
    changed |= setTelemetryString(_systemStatusLabel, QStringLiteral("Unknown"));
    changed |= setTelemetryDouble(_cpuLoadPct, 0.0);
    changed |= setTelemetryDouble(_commDropRatePct, 0.0);
    changed |= setTelemetryInt(_commErrors, 0);

    _sysStatusVoltageValid = false;
    _sysStatusVoltageV = 0.0;
    _sysStatusCurrentKnown = false;
    _sysStatusCurrentA = 0.0;
    _sysStatusRemainingKnown = false;
    _sysStatusRemainingPct = -1;

    changed |= setTelemetryBool(_attitudeValid, false);
    changed |= setTelemetryDouble(_rollDeg, 0.0);
    changed |= setTelemetryDouble(_pitchDeg, 0.0);
    changed |= setTelemetryDouble(_yawDeg, 0.0);
    changed |= setTelemetryDouble(_rollRateDegS, 0.0);
    changed |= setTelemetryDouble(_pitchRateDegS, 0.0);
    changed |= setTelemetryDouble(_yawRateDegS, 0.0);

    changed |= setTelemetryBool(_imuTelemetryValid, false);
    changed |= setTelemetryVec3(_accelMss, QVector3D());
    changed |= setTelemetryVec3(_gyroRadS, QVector3D());
    changed |= setTelemetryBool(_imuTempValid, false);
    changed |= setTelemetryDouble(_imuTempC, 0.0);
    changed |= setTelemetryBool(_scaledImuValid, false);
    changed |= setTelemetryVec3(_scaledAccelMg, QVector3D());
    changed |= setTelemetryVec3(_scaledGyroMradS, QVector3D());

    changed |= setTelemetryBool(_baroTelemetryValid, false);
    changed |= setTelemetryDouble(_absPressureHpa, 0.0);
    changed |= setTelemetryDouble(_pressureAltM, 0.0);
    changed |= setTelemetryBool(_relativeAltValid, false);
    changed |= setTelemetryDouble(_relativeAltM, 0.0);

    changed |= setTelemetryBool(_gnssTelemetryValid, false);
    changed |= setTelemetryBool(_gnssDetected, false);
    changed |= setTelemetryBool(_gnssFixValid, false);
    changed |= setTelemetryInt(_gnssFixType, 0);
    changed |= setTelemetryString(_gnssFixLabel, QStringLiteral("Unknown"));
    changed |= setTelemetryInt(_gnssSatellites, -1);
    changed |= setTelemetryDouble(_gnssLat, qQNaN());
    changed |= setTelemetryDouble(_gnssLon, qQNaN());
    changed |= setTelemetryDouble(_gnssAltMslM, qQNaN());
    changed |= setTelemetryDouble(_gnssHdop, qQNaN());
    changed |= setTelemetryDouble(_gnssVelMs, qQNaN());
    changed |= setTelemetryDouble(_gnssCogDeg, qQNaN());

    changed |= setTelemetryBool(_batteryVoltageValid, false);
    changed |= setTelemetryDouble(_batteryVoltageV, 0.0);
    changed |= setTelemetryBool(_batteryCurrentValid, false);
    changed |= setTelemetryDouble(_batteryCurrentA, 0.0);
    changed |= setTelemetryBool(_batteryRemainingValid, false);
    changed |= setTelemetryInt(_batteryRemainingPct, -1);
    changed |= setTelemetryBool(_powerRippleValid, false);
    changed |= setTelemetryDouble(_powerRippleMv, 0.0);

    _rcTimer.invalidate();
    _sbusTimer.invalidate();
    _rcChannels.clear();
    changed |= setTelemetryInt(_sbusState, -1);
    changed |= setTelemetryBool(_rcTelemetryValid, false);
    changed |= setTelemetryInt(_rcRawCount, 0);
    changed |= setTelemetryInt(_rcRssiRaw, 255);
    if (_servoTelemetryValid || !_servoOutputs.isEmpty()) {
        _servoTelemetryValid = false;
        _servoOutputs.clear();
        changed = true;
    }

    changed |= setTelemetryBool(_healthMetricsValid, false);
    changed |= setTelemetryBool(_sysHealthValid, false);
    changed |= setTelemetryInt(_sysHealthCode, -1);
    changed |= setTelemetryString(_sysHealthLabel, QStringLiteral("Unknown"));
    changed |= setTelemetryBool(_cpuPctValid, false);
    changed |= setTelemetryDouble(_cpuPct, 0.0);
    changed |= setTelemetryBool(_cpuPeakPctValid, false);
    changed |= setTelemetryDouble(_cpuPeakPct, 0.0);
    changed |= setTelemetryBool(_ramPctValid, false);
    changed |= setTelemetryDouble(_ramPct, 0.0);
    changed |= setTelemetryBool(_stackPeakValid, false);
    changed |= setTelemetryDouble(_stackPeakBytes, 0.0);
    changed |= setTelemetryBool(_boardTempValid, false);
    changed |= setTelemetryDouble(_boardTempC, 0.0);
    changed |= setTelemetryBool(_loopHzValid, false);
    changed |= setTelemetryDouble(_loopHz, 0.0);
    changed |= setTelemetryBool(_taskMaxValid, false);
    changed |= setTelemetryDouble(_taskMaxUs, 0.0);
    changed |= setTelemetryBool(_taskImuValid, false);
    changed |= setTelemetryDouble(_taskImuUs, 0.0);
    changed |= setTelemetryBool(_taskBaroValid, false);
    changed |= setTelemetryDouble(_taskBaroUs, 0.0);
    changed |= setTelemetryBool(_taskMavRxValid, false);
    changed |= setTelemetryDouble(_taskMavRxUs, 0.0);
    changed |= setTelemetryBool(_taskMavTxValid, false);
    changed |= setTelemetryDouble(_taskMavTxUs, 0.0);

    changed |= _updatePowerHealthView();

    if (changed) {
        emit telemetryChanged();
    }
}

void VEGATelemetryModel::_onMavlinkMessageReceived(const mavlink_message_t& message)
{
    if (!_vehicle) {
        return;
    }

    if ((message.sysid != _vehicle->id()) || (message.compid != _vehicle->defaultComponentId())) {
        return;
    }

    _updateLinkActiveState();
    if (!_linkActive) {
        return;
    }

    bool changed = false;

    switch (message.msgid) {
        case MAVLINK_MSG_ID_HEARTBEAT:
            _markTelemetryFresh();
            changed = _handleHeartbeat(message);
            break;
        case MAVLINK_MSG_ID_SYS_STATUS:
            _markTelemetryFresh();
            changed = _handleSysStatus(message);
            break;
        case MAVLINK_MSG_ID_ATTITUDE:
            _markTelemetryFresh();
            changed = _handleAttitude(message);
            break;
        case MAVLINK_MSG_ID_HIGHRES_IMU:
            _markTelemetryFresh();
            changed = _handleHighresImu(message);
            break;
        case MAVLINK_MSG_ID_SCALED_IMU:
            _markTelemetryFresh();
            changed = _handleScaledImu(message);
            break;
        case MAVLINK_MSG_ID_GPS_RAW_INT:
            _markTelemetryFresh();
            changed = _handleGpsRawInt(message);
            break;
        case MAVLINK_MSG_ID_GLOBAL_POSITION_INT:
            _markTelemetryFresh();
            changed = _handleGlobalPositionInt(message);
            break;
        case MAVLINK_MSG_ID_VFR_HUD:
            _markTelemetryFresh();
            changed = _handleVfrHud(message);
            break;
        case MAVLINK_MSG_ID_RC_CHANNELS:
            _markTelemetryFresh();
            changed = _handleRcChannels(message);
            break;
        case MAVLINK_MSG_ID_SERVO_OUTPUT_RAW:
            _markTelemetryFresh();
            changed = _handleServoOutputRaw(message);
            break;
        case MAVLINK_MSG_ID_NAMED_VALUE_FLOAT:
            _markTelemetryFresh();
            changed = _handleNamedValueFloat(message);
            break;
        case MAVLINK_MSG_ID_STATUSTEXT:
            _handleStatusText(message);
            break;
        default:
            break;
    }

    if (changed) {
        emit telemetryChanged();
    }
}

bool VEGATelemetryModel::_handleHeartbeat(const mavlink_message_t& message)
{
    mavlink_heartbeat_t hb{};
    mavlink_msg_heartbeat_decode(&message, &hb);

    bool changed = false;
    changed |= setTelemetryInt(_systemStatus, static_cast<int>(hb.system_status));
    changed |= setTelemetryString(_systemStatusLabel, telemetrySystemStatusToString(hb.system_status));
    changed |= setTelemetryInt(_baseMode, static_cast<int>(hb.base_mode));
    changed |= setTelemetryBool(_armed, (hb.base_mode & MAV_MODE_FLAG_SAFETY_ARMED) != 0U);
    if (_customMode != hb.custom_mode) {
        _customMode = hb.custom_mode;
        changed = true;
    }
    if (_vehicle) {
        changed |= setTelemetryString(_flightModeLabel, _vehicle->flightMode());
    }
    changed |= _updatePowerHealthView();
    return changed;
}

bool VEGATelemetryModel::_handleSysStatus(const mavlink_message_t& message)
{
    mavlink_sys_status_t sys{};
    mavlink_msg_sys_status_decode(&message, &sys);

    bool changed = false;
    changed |= setTelemetryBool(_sysStatusValid, true);
    changed |= setTelemetryDouble(_cpuLoadPct, static_cast<double>(sys.load) / 10.0);
    changed |= setTelemetryDouble(_commDropRatePct, static_cast<double>(sys.drop_rate_comm) / 100.0);
    changed |= setTelemetryInt(_commErrors, static_cast<int>(sys.errors_comm));

    _sysStatusVoltageValid = (sys.voltage_battery != UINT16_MAX) && (sys.voltage_battery > 0) &&
                             (sys.voltage_battery >= _confirmedPowerSetting(QStringLiteral("BATT_PRES_MV"), 500));
    _sysStatusVoltageV = _sysStatusVoltageValid ? (static_cast<double>(sys.voltage_battery) / 1000.0) : 0.0;
    _sysStatusCurrentKnown = (sys.current_battery != -1);
    _sysStatusCurrentA = _sysStatusCurrentKnown ? (static_cast<double>(sys.current_battery) * 0.01) : 0.0;
    _sysStatusRemainingKnown = (sys.battery_remaining >= 0) && (sys.battery_remaining <= 100);
    _sysStatusRemainingPct = _sysStatusRemainingKnown ? static_cast<int>(sys.battery_remaining) : -1;

    // Clear sensor telemetry validity if SYS_STATUS reports the sensor missing or unhealthy.
    constexpr uint32_t imuMask = MAV_SYS_STATUS_SENSOR_3D_GYRO | MAV_SYS_STATUS_SENSOR_3D_ACCEL;
    const bool imuHealthy =
        ((sys.onboard_control_sensors_present & imuMask) != 0U) &&
        (((sys.onboard_control_sensors_enabled & imuMask) & ~sys.onboard_control_sensors_health) == 0U);
    if (!imuHealthy) {
        changed |= setTelemetryBool(_imuTelemetryValid, false);
        changed |= setTelemetryBool(_scaledImuValid, false);
    }

    constexpr uint32_t baroMask = MAV_SYS_STATUS_SENSOR_ABSOLUTE_PRESSURE;
    const bool baroHealthy =
        ((sys.onboard_control_sensors_present & baroMask) != 0U) &&
        (((sys.onboard_control_sensors_enabled & baroMask) & ~sys.onboard_control_sensors_health) == 0U);
    if (!baroHealthy) {
        changed |= setTelemetryBool(_baroTelemetryValid, false);
    }

    changed |= _syncBatteryFromSources();
    changed |= _updatePowerHealthView();
    return changed;
}

bool VEGATelemetryModel::_handleAttitude(const mavlink_message_t& message)
{
    mavlink_attitude_t att{};
    mavlink_msg_attitude_decode(&message, &att);

    bool changed = false;
    changed |= setTelemetryBool(_attitudeValid, true);
    changed |= _syncAttitudeFromFactGroup();

    // ATTITUDE message also carries angular rates that VehicleFactGroup::_handleAttitude omits.
    if (std::isfinite(att.rollspeed)) {
        changed |= setTelemetryDouble(_rollRateDegS, qRadiansToDegrees(static_cast<double>(att.rollspeed)));
    }
    if (std::isfinite(att.pitchspeed)) {
        changed |= setTelemetryDouble(_pitchRateDegS, qRadiansToDegrees(static_cast<double>(att.pitchspeed)));
    }
    if (std::isfinite(att.yawspeed)) {
        changed |= setTelemetryDouble(_yawRateDegS, qRadiansToDegrees(static_cast<double>(att.yawspeed)));
    }

    return changed;
}

void VEGATelemetryModel::_onAttitudeFactChanged()
{
    if (!_vehicle || !_linkActive || !_attitudeValid) {
        return;
    }

    if (_syncAttitudeFromFactGroup()) {
        emit telemetryChanged();
    }
}

bool VEGATelemetryModel::_syncAttitudeFromFactGroup()
{
    if (!_vehicle) {
        return false;
    }

    auto* const vfg = qobject_cast<VehicleFactGroup*>(_vehicle->vehicleFactGroup());
    if (!vfg) {
        return false;
    }

    bool changed = false;
    if (vfg->roll()) {
        const double v = vfg->roll()->rawValue().toDouble();
        if (std::isfinite(v)) {
            changed |= setTelemetryDouble(_rollDeg, v);
        }
    }
    if (vfg->pitch()) {
        const double v = vfg->pitch()->rawValue().toDouble();
        if (std::isfinite(v)) {
            changed |= setTelemetryDouble(_pitchDeg, v);
        }
    }
    if (vfg->heading()) {
        const double v = vfg->heading()->rawValue().toDouble();
        if (std::isfinite(v)) {
            changed |= setTelemetryDouble(_yawDeg, v);
        }
    }

    return changed;
}

bool VEGATelemetryModel::_handleHighresImu(const mavlink_message_t& message)
{
    mavlink_highres_imu_t imu{};
    mavlink_msg_highres_imu_decode(&message, &imu);

    bool changed = false;

    const bool hasImu = (imu.fields_updated & kHighresImuAccelGyroMask) != 0U;
    changed |= setTelemetryBool(_imuTelemetryValid, hasImu);
    if (hasImu) {
        changed |= setTelemetryVec3(_accelMss, QVector3D(imu.xacc, imu.yacc, imu.zacc));
        changed |= setTelemetryVec3(_gyroRadS, QVector3D(imu.xgyro, imu.ygyro, imu.zgyro));
    }

    const bool hasBaro = (imu.fields_updated & kHighresImuBaroMask) != 0U;
    changed |= setTelemetryBool(_baroTelemetryValid, hasBaro);
    if (hasBaro) {
        changed |= setTelemetryDouble(_absPressureHpa, static_cast<double>(imu.abs_pressure));
        changed |= setTelemetryDouble(_pressureAltM, static_cast<double>(imu.pressure_alt));
    }

    const bool hasTemp = (imu.fields_updated & kHighresImuTempMask) != 0U;
    changed |= setTelemetryBool(_imuTempValid, hasTemp);
    if (hasTemp) {
        changed |= setTelemetryDouble(_imuTempC, static_cast<double>(imu.temperature));
    }

    return changed;
}

bool VEGATelemetryModel::_handleScaledImu(const mavlink_message_t& message)
{
    mavlink_scaled_imu_t scaled{};
    mavlink_msg_scaled_imu_decode(&message, &scaled);

    bool changed = false;
    changed |= setTelemetryBool(_scaledImuValid, true);
    changed |= setTelemetryVec3(
        _scaledAccelMg,
        QVector3D(static_cast<float>(scaled.xacc), static_cast<float>(scaled.yacc), static_cast<float>(scaled.zacc)));
    changed |=
        setTelemetryVec3(_scaledGyroMradS, QVector3D(static_cast<float>(scaled.xgyro), static_cast<float>(scaled.ygyro),
                                                     static_cast<float>(scaled.zgyro)));
    return changed;
}

bool VEGATelemetryModel::_handleGpsRawInt(const mavlink_message_t& message)
{
    mavlink_gps_raw_int_t gps{};
    mavlink_msg_gps_raw_int_decode(&message, &gps);

    const bool detected = (gps.fix_type != GPS_FIX_TYPE_NO_GPS);
    const bool fixValid = (gps.fix_type >= GPS_FIX_TYPE_2D_FIX);
    const int sats = (gps.satellites_visible == UINT8_MAX) ? -1 : static_cast<int>(gps.satellites_visible);

    const double lat = fixValid ? (static_cast<double>(gps.lat) * 1e-7) : qQNaN();
    const double lon = fixValid ? (static_cast<double>(gps.lon) * 1e-7) : qQNaN();
    const double altMsl = fixValid ? (static_cast<double>(gps.alt) / 1000.0) : qQNaN();
    const double hdop = (fixValid && (gps.eph != UINT16_MAX)) ? (static_cast<double>(gps.eph) / 100.0) : qQNaN();
    const double vel = (fixValid && (gps.vel != UINT16_MAX)) ? (static_cast<double>(gps.vel) / 100.0) : qQNaN();
    const double cog =
        (fixValid && (gps.cog != UINT16_MAX) && (gps.cog <= 36000U)) ? (static_cast<double>(gps.cog) / 100.0) : qQNaN();

    bool changed = false;
    changed |= setTelemetryBool(_gnssTelemetryValid, true);
    changed |= setTelemetryBool(_gnssDetected, detected);
    changed |= setTelemetryBool(_gnssFixValid, fixValid);
    changed |= setTelemetryInt(_gnssFixType, static_cast<int>(gps.fix_type));
    changed |= setTelemetryString(_gnssFixLabel, telemetryGnssFixToString(static_cast<int>(gps.fix_type)));
    changed |= setTelemetryInt(_gnssSatellites, sats);
    changed |= setTelemetryDouble(_gnssLat, lat);
    changed |= setTelemetryDouble(_gnssLon, lon);
    changed |= setTelemetryDouble(_gnssAltMslM, altMsl);
    changed |= setTelemetryDouble(_gnssHdop, hdop);
    changed |= setTelemetryDouble(_gnssVelMs, vel);
    changed |= setTelemetryDouble(_gnssCogDeg, cog);
    return changed;
}

bool VEGATelemetryModel::_handleGlobalPositionInt(const mavlink_message_t& message)
{
    mavlink_global_position_int_t pos{};
    mavlink_msg_global_position_int_decode(&message, &pos);

    bool changed = false;
    changed |= setTelemetryBool(_relativeAltValid, true);
    changed |= setTelemetryDouble(_relativeAltM, static_cast<double>(pos.relative_alt) / 1000.0);

    if (_gnssFixValid) {
        changed |= setTelemetryDouble(_gnssAltMslM, static_cast<double>(pos.alt) / 1000.0);
    }

    return changed;
}

bool VEGATelemetryModel::_handleRcChannels(const mavlink_message_t& message)
{
    mavlink_rc_channels_t rc{};
    mavlink_msg_rc_channels_decode(&message, &rc);

    bool changed = false;
    _rcTimer.start();
    const uint16_t values[] = {
        rc.chan1_raw, rc.chan2_raw, rc.chan3_raw, rc.chan4_raw,
        rc.chan5_raw, rc.chan6_raw, rc.chan7_raw, rc.chan8_raw,
        rc.chan9_raw, rc.chan10_raw, rc.chan11_raw, rc.chan12_raw,
        rc.chan13_raw, rc.chan14_raw, rc.chan15_raw, rc.chan16_raw,
    };
    QVariantList next;
    for (int i = 0; i < 16 && i < rc.chancount; ++i) {
        if (values[i] == UINT16_MAX || values[i] == 0) {
            next.clear();
            break;
        }
        next.append(static_cast<int>(values[i]));
    }
    if (_rcChannels != next) {
        _rcChannels = next;
        changed = true;
    }
    changed |= setTelemetryBool(_rcTelemetryValid, true);
    changed |= setTelemetryInt(_rcRawCount, static_cast<int>(next.size()));
    changed |= setTelemetryInt(_rcRssiRaw, static_cast<int>(rc.rssi));
    return changed;
}

bool VEGATelemetryModel::_handleServoOutputRaw(const mavlink_message_t& message)
{
    mavlink_servo_output_raw_t servo{};
    mavlink_msg_servo_output_raw_decode(&message, &servo);

    const QVariantList nextOutputs{
        (servo.servo1_raw == UINT16_MAX) ? -1 : static_cast<int>(servo.servo1_raw),
        (servo.servo2_raw == UINT16_MAX) ? -1 : static_cast<int>(servo.servo2_raw),
        (servo.servo3_raw == UINT16_MAX) ? -1 : static_cast<int>(servo.servo3_raw),
        (servo.servo4_raw == UINT16_MAX) ? -1 : static_cast<int>(servo.servo4_raw),
        (servo.servo5_raw == UINT16_MAX) ? -1 : static_cast<int>(servo.servo5_raw),
        (servo.servo6_raw == UINT16_MAX) ? -1 : static_cast<int>(servo.servo6_raw),
        (servo.servo7_raw == UINT16_MAX) ? -1 : static_cast<int>(servo.servo7_raw),
        (servo.servo8_raw == UINT16_MAX) ? -1 : static_cast<int>(servo.servo8_raw),
    };

    if (_servoTelemetryValid && (_servoOutputs == nextOutputs)) {
        return false;
    }

    _servoTelemetryValid = true;
    _servoOutputs = nextOutputs;
    return true;
}

bool VEGATelemetryModel::_handleNamedValueFloat(const mavlink_message_t& message)
{
    mavlink_named_value_float_t nvf{};
    mavlink_msg_named_value_float_decode(&message, &nvf);

    if (!std::isfinite(nvf.value)) {
        return false;
    }

    const QString name = extractTelemetryNvfName(nvf.name, sizeof(nvf.name));
    const double val = static_cast<double>(nvf.value);
    bool changed = false;

    if (name == QLatin1String("SBUS_STATE")) {
        if (val < 0.0 || val > 7.0 || std::trunc(val) != val) {
            return false;
        }
        _sbusTimer.start();
        return setTelemetryInt(_sbusState, static_cast<int>(val));
    }
    if (name == QLatin1String("SYS_HLTH")) {
        const int code = static_cast<int>(std::lround(val));
        changed |= setTelemetryBool(_healthMetricsValid, true);
        changed |= setTelemetryBool(_sysHealthValid, true);
        changed |= setTelemetryInt(_sysHealthCode, code);
        changed |= setTelemetryString(_sysHealthLabel, telemetrySysHealthCodeToString(code));
        changed |= _updatePowerHealthView();
    } else if (name == QLatin1String("CPU_PCT")) {
        changed |= setTelemetryBool(_healthMetricsValid, true);
        changed |= setTelemetryBool(_cpuPctValid, true);
        changed |= setTelemetryDouble(_cpuPct, val);
    } else if (name == QLatin1String("CPU_PEAK")) {
        changed |= setTelemetryBool(_healthMetricsValid, true);
        changed |= setTelemetryBool(_cpuPeakPctValid, true);
        changed |= setTelemetryDouble(_cpuPeakPct, val);
    } else if (name == QLatin1String("RAM_PCT")) {
        changed |= setTelemetryBool(_healthMetricsValid, true);
        changed |= setTelemetryBool(_ramPctValid, true);
        changed |= setTelemetryDouble(_ramPct, val);
    } else if (name == QLatin1String("STK_PEAK")) {
        changed |= setTelemetryBool(_healthMetricsValid, true);
        changed |= setTelemetryBool(_stackPeakValid, true);
        changed |= setTelemetryDouble(_stackPeakBytes, val);
    } else if (name == QLatin1String("TMP_BRD")) {
        changed |= setTelemetryBool(_healthMetricsValid, true);
        changed |= setTelemetryBool(_boardTempValid, true);
        changed |= setTelemetryDouble(_boardTempC, val);
    } else if (name == QLatin1String("PWR_RIP")) {
        changed |= setTelemetryBool(_healthMetricsValid, true);
        changed |= setTelemetryBool(_powerRippleValid, true);
        changed |= setTelemetryDouble(_powerRippleMv, val);
        changed |= _updatePowerHealthView();
    } else if (name == QLatin1String("LOOP_HZ")) {
        changed |= setTelemetryBool(_healthMetricsValid, true);
        changed |= setTelemetryBool(_loopHzValid, true);
        changed |= setTelemetryDouble(_loopHz, val);
    } else if (name == QLatin1String("TASK_MAX")) {
        changed |= setTelemetryBool(_healthMetricsValid, true);
        changed |= setTelemetryBool(_taskMaxValid, true);
        changed |= setTelemetryDouble(_taskMaxUs, val);
    } else if (name == QLatin1String("T_IMU")) {
        changed |= setTelemetryBool(_healthMetricsValid, true);
        changed |= setTelemetryBool(_taskImuValid, true);
        changed |= setTelemetryDouble(_taskImuUs, val);
    } else if (name == QLatin1String("T_BARO")) {
        changed |= setTelemetryBool(_healthMetricsValid, true);
        changed |= setTelemetryBool(_taskBaroValid, true);
        changed |= setTelemetryDouble(_taskBaroUs, val);
    } else if (name == QLatin1String("T_MAVRX")) {
        changed |= setTelemetryBool(_healthMetricsValid, true);
        changed |= setTelemetryBool(_taskMavRxValid, true);
        changed |= setTelemetryDouble(_taskMavRxUs, val);
    } else if (name == QLatin1String("T_MAVTX")) {
        changed |= setTelemetryBool(_healthMetricsValid, true);
        changed |= setTelemetryBool(_taskMavTxValid, true);
        changed |= setTelemetryDouble(_taskMavTxUs, val);
    }

    return changed;
}

void VEGATelemetryModel::_handleStatusText(const mavlink_message_t& message)
{
    mavlink_statustext_t status{};
    mavlink_msg_statustext_decode(&message, &status);

    const QString text = extractTelemetryStatusText(status);
    if (text.isEmpty()) {
        return;
    }

    QVariantMap entry;
    entry.insert(QStringLiteral("severity"), static_cast<int>(status.severity));
    entry.insert(QStringLiteral("severityLabel"), telemetrySeverityToString(status.severity));
    entry.insert(QStringLiteral("text"), text);
    entry.insert(QStringLiteral("timestamp"), QDateTime::currentDateTime().toString(QStringLiteral("HH:mm:ss")));
    entry.insert(QStringLiteral("isCritical"), status.severity <= MAV_SEVERITY_CRITICAL);
    entry.insert(QStringLiteral("isWarning"),
                 (status.severity == MAV_SEVERITY_ERROR) || (status.severity == MAV_SEVERITY_WARNING));

    _healthLog.prepend(entry);
    while (_healthLog.size() > MAX_HEALTH_LOG_ENTRIES) {
        _healthLog.removeLast();
    }

    emit healthLogChanged();
}

void VEGATelemetryModel::_onBatteriesChanged()
{
    _connectPrimaryBatteryFallback();
    _onFallbackBatteryChanged();
}

void VEGATelemetryModel::_onFallbackBatteryChanged()
{
    if (!_vehicle || !_linkActive) {
        return;
    }

    bool changed = _syncBatteryFromSources();
    changed |= _updatePowerHealthView();
    if (changed) {
        emit telemetryChanged();
    }
}

bool VEGATelemetryModel::_syncBatteryFromSources()
{
    _connectPrimaryBatteryFallback();

    bool nextVoltageValid = false;
    double nextVoltageV = 0.0;
    bool nextCurrentValid = false;
    double nextCurrentA = 0.0;
    bool nextRemainingValid = false;
    int nextRemainingPct = -1;

    if (_sysStatusVoltageValid) {
        nextVoltageValid = true;
        nextVoltageV = _sysStatusVoltageV;
    } else if (_fallbackBattery && _fallbackBattery->voltage()) {
        const double fallbackV = _fallbackBattery->voltage()->rawValue().toDouble();
        if (std::isfinite(fallbackV) && (fallbackV > 0.0) &&
            (fallbackV * 1000.0 >= _confirmedPowerSetting(QStringLiteral("BATT_PRES_MV"), 500))) {
            nextVoltageValid = true;
            nextVoltageV = fallbackV;
        }
    }

    if (_sysStatusCurrentKnown) {
        nextCurrentValid = true;
        nextCurrentA = _sysStatusCurrentA;
    } else if (_fallbackBattery && _fallbackBattery->current()) {
        const double fallbackA = _fallbackBattery->current()->rawValue().toDouble();
        if (std::isfinite(fallbackA) && (fallbackA >= 0.0)) {
            nextCurrentValid = true;
            nextCurrentA = fallbackA;
        }
    }

    if (_sysStatusRemainingKnown) {
        nextRemainingValid = true;
        nextRemainingPct = _sysStatusRemainingPct;
    } else if (_fallbackBattery && _fallbackBattery->percentRemaining()) {
        const double fallbackPct = _fallbackBattery->percentRemaining()->rawValue().toDouble();
        if (std::isfinite(fallbackPct) && (fallbackPct >= 0.0) && (fallbackPct <= 100.0)) {
            nextRemainingValid = true;
            nextRemainingPct = static_cast<int>(std::lround(fallbackPct));
        }
    }

    bool changed = false;
    changed |= setTelemetryBool(_batteryVoltageValid, nextVoltageValid);
    changed |= setTelemetryDouble(_batteryVoltageV, nextVoltageV);
    changed |= setTelemetryBool(_batteryCurrentValid, nextCurrentValid);
    changed |= setTelemetryDouble(_batteryCurrentA, nextCurrentA);
    changed |= setTelemetryBool(_batteryRemainingValid, nextRemainingValid);
    changed |= setTelemetryInt(_batteryRemainingPct, nextRemainingPct);
    return changed;
}

int VEGATelemetryModel::_confirmedPowerSetting(const QString& name, int fallback) const
{
    const auto* const plugin = qobject_cast<const VEGAAutoPilotPlugin*>(parent());
    const auto* const controller = plugin ? plugin->parameterController() : nullptr;
    const auto* const entry = controller ? controller->entryForName(name) : nullptr;
    return entry && entry->presentOnVehicle() ? entry->confirmedValue() : fallback;
}

bool VEGATelemetryModel::_updatePowerHealthView()
{
    const double warnLowV = _confirmedPowerSetting(QStringLiteral("BATT_WARN_LO_MV"), 10500) / 1000.0;
    const double critLowV = _confirmedPowerSetting(QStringLiteral("BATT_CRIT_LO_MV"), 9900) / 1000.0;
    const double warnHighV = _confirmedPowerSetting(QStringLiteral("BATT_WARN_HI_MV"), 12750) / 1000.0;
    const double critHighV = _confirmedPowerSetting(QStringLiteral("BATT_CRIT_HI_MV"), 13050) / 1000.0;
    const double rippleLimit = _confirmedPowerSetting(QStringLiteral("BATT_RIPPLE_MV"), 600);
    const bool highRipple = _powerRippleValid && rippleLimit > 0 && _powerRippleMv >= rippleLimit;

    PowerHealthState nextState = PowerHealthState::Unknown;
    QString nextLabel = QStringLiteral("Unknown");
    QString nextDetail = QStringLiteral("Awaiting SYS_STATUS power telemetry");

    if (!_linkActive || !_sysStatusValid) {
        nextState = PowerHealthState::Unknown;
        nextLabel = QStringLiteral("Unknown");
        nextDetail = _linkActive ? tr("Awaiting SYS_STATUS power telemetry") : tr("Link inactive");
    } else if (!_batteryVoltageValid) {
        nextState = PowerHealthState::NotDetected;
        nextLabel = QStringLiteral("Not Detected");
        nextDetail = tr("Waiting for a valid battery measurement above the presence threshold");
    } else if ((_batteryVoltageV <= critLowV) || (_batteryVoltageV >= critHighV)) {
        nextState = PowerHealthState::Critical;
        nextLabel = QStringLiteral("Critical");
        nextDetail = tr("%1 V reached a critical limit (%2–%3 V)")
                         .arg(_batteryVoltageV, 0, 'f', 2)
                         .arg(critLowV, 0, 'f', 2)
                         .arg(critHighV, 0, 'f', 2);
    } else if ((_batteryVoltageV <= warnLowV) || (_batteryVoltageV >= warnHighV) || highRipple) {
        nextState = PowerHealthState::Warning;
        nextLabel = QStringLiteral("Warning");
        if (highRipple) {
            nextDetail = tr("Ripple of %1 mV reached the %2 mV limit")
                             .arg(_powerRippleMv, 0, 'f', 0)
                             .arg(rippleLimit, 0, 'f', 0);
        } else {
            nextDetail = tr("%1 V reached a warning threshold (%2–%3 V)")
                             .arg(_batteryVoltageV, 0, 'f', 2)
                             .arg(warnLowV, 0, 'f', 2)
                             .arg(warnHighV, 0, 'f', 2);
        }
    } else {
        nextState = PowerHealthState::Normal;
        nextLabel = QStringLiteral("Normal");
        nextDetail = tr("%1 V within normal limits (%2–%3 V)")
                         .arg(_batteryVoltageV, 0, 'f', 2)
                         .arg(warnLowV, 0, 'f', 2)
                         .arg(warnHighV, 0, 'f', 2);
    }

    bool changed = false;
    if (_powerHealthState != nextState) {
        _powerHealthState = nextState;
        changed = true;
    }
    changed |= setTelemetryString(_powerHealthLabel, nextLabel);
    changed |= setTelemetryString(_powerHealthDetail, nextDetail);
    return changed;
}

bool VEGATelemetryModel::_handleVfrHud(const mavlink_message_t& message)
{
    mavlink_vfr_hud_t hud{};
    mavlink_msg_vfr_hud_decode(&message, &hud);

    bool changed = false;
    if (std::isfinite(hud.airspeed)) {
        changed |= setTelemetryBool(_airspeedValid, true);
        changed |= setTelemetryDouble(_airspeedMs, static_cast<double>(hud.airspeed));
    }
    return changed;
}

void VEGATelemetryModel::_markTelemetryFresh()
{
    _lastTelemetryTimer.restart();
    if (_telemetryStale) {
        _telemetryStale = false;
        emit telemetryChanged();
    }
}

void VEGATelemetryModel::_onStaleWatchdogTimeout()
{
    if (!_vehicle || !_linkActive || !_lastTelemetryTimer.isValid()) {
        return;
    }

    const bool nowStale = (_lastTelemetryTimer.elapsed() >= _staleTimeoutMs);
    bool changed = setTelemetryBool(_telemetryStale, nowStale);
    // Other MAVLink streams can remain live while RC samples stop.
    if (nowStale || (_rcTimer.isValid() && _rcTimer.elapsed() >= 500)) {
        _rcTimer.invalidate();
        _rcChannels.clear();
        changed |= setTelemetryBool(_rcTelemetryValid, false);
        changed |= setTelemetryInt(_rcRawCount, 0);
        changed |= setTelemetryInt(_rcRssiRaw, 255);
    }
    if (nowStale || (_sbusTimer.isValid() && _sbusTimer.elapsed() >= 500)) {
        _sbusTimer.invalidate();
        changed |= setTelemetryInt(_sbusState, -1);
    }
    if (changed) {
        emit telemetryChanged();
    }
}

void VEGATelemetryModel::_onVehicleModeOrArmChanged()
{
    if (!_vehicle) {
        return;
    }

    bool changed = false;
    changed |= setTelemetryBool(_armed, _vehicle->armed());
    changed |= setTelemetryString(_flightModeLabel, _vehicle->flightMode());
    if (changed) {
        emit telemetryChanged();
        emit tlogSettingsChanged();
    }
}

void VEGATelemetryModel::_appendCommandHistory(int command, const QString& resultLabel, const QString& detail,
                                               bool isError)
{
    QString cmdName = MissionCommandTree::instance()->friendlyName(static_cast<MAV_CMD>(command));
    if (cmdName.isEmpty()) {
        cmdName = QStringLiteral("MAV_CMD(%1)").arg(command);
    }

    QVariantMap entry;
    entry.insert(QStringLiteral("command"), command);
    entry.insert(QStringLiteral("commandName"), cmdName);
    entry.insert(QStringLiteral("resultLabel"), resultLabel);
    entry.insert(QStringLiteral("detail"), detail);
    entry.insert(QStringLiteral("isError"), isError);
    entry.insert(QStringLiteral("timestamp"), QDateTime::currentDateTime().toString(QStringLiteral("HH:mm:ss")));

    _commandHistory.prepend(entry);
    while (_commandHistory.size() > MAX_COMMAND_HISTORY_ENTRIES) {
        _commandHistory.removeLast();
    }

    emit commandHistoryChanged();
}

void VEGATelemetryModel::_onMavCommandResult(quint32 vehicleId, int targetComponent, int command, int ackResult,
                                             int failureCode)
{
    Q_UNUSED(targetComponent);
    if (!_vehicle || (vehicleId != static_cast<quint32>(_vehicle->id()))) {
        return;
    }

    QString resultLabel;
    QString detail;
    bool isError = true;

    switch (static_cast<VehicleTypes::MavCmdResultFailureCode_t>(failureCode)) {
        case VehicleTypes::MavCmdResultFailureNoResponseToCommand:
            resultLabel = QStringLiteral("Timeout");
            detail = tr("No COMMAND_ACK received before timeout");
            break;
        case VehicleTypes::MavCmdResultFailureDuplicateCommand:
            resultLabel = QStringLiteral("Duplicate");
            detail = tr("Duplicate command already pending in queue");
            ++_unexpectedAckCount;
            break;
        case VehicleTypes::MavCmdResultCommandResultOnly:
        default: {
            const auto mavResult = static_cast<MAV_RESULT>(ackResult);
            resultLabel = QGCMAVLink::mavResultToString(mavResult);
            isError = (mavResult != MAV_RESULT_ACCEPTED);
            detail = isError ? tr("Vehicle returned %1").arg(resultLabel) : tr("Command accepted by vehicle");
            break;
        }
    }

    _appendCommandHistory(command, resultLabel, detail, isError);
}

void VEGATelemetryModel::_onMissionItemsAvailable(bool removeAllRequested)
{
    Q_UNUSED(removeAllRequested);
    // PlanManager also emits this signal after discarding a failed read's partial list.
    if (!_linkActive || !_missionLastError.isEmpty()) {
        return;
    }
    MissionManager* const missionMgr = _vehicle ? _vehicle->missionManager() : nullptr;
    _missionItemCount = missionMgr ? static_cast<int>(missionMgr->missionItems().count()) : 0;
    _missionSyncStatus = (_missionItemCount == 1) ? tr("Synced (1 item)")
                                                  : tr("Synced (%1 items)").arg(_missionItemCount);
    emit missionStatusChanged();
}

void VEGATelemetryModel::_onMissionError(int errorCode, const QString& errorMsg)
{
    Q_UNUSED(errorCode);
    if (!_linkActive) {
        return;
    }
    _missionLastError = errorMsg.isEmpty() ? tr("Mission transfer failed.") : errorMsg;
    _missionSyncStatus = tr("Transfer Error");
    emit missionStatusChanged();
}

void VEGATelemetryModel::_onMissionInProgressChanged(bool inProgress)
{
    if (_linkActive && inProgress) {
        _missionLastError.clear();
        _missionSyncStatus = tr("In Progress");
        emit missionStatusChanged();
    }
}
