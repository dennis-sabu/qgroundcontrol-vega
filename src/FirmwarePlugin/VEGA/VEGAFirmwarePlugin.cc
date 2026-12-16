#include "VEGAFirmwarePlugin.h"

#include <cmath>
#include <cstring>

#include <QtCore/QByteArray>
#include <QtCore/QMutexLocker>
#include <QtCore/QRegularExpression>

#include "LinkInterface.h"
#include "MAVLinkLib.h"
#include "QGCLoggingCategory.h"
#include "VEGAAutoPilotPlugin.h"
#include "VEGAParameterMetaData.h"
#include "Vehicle.h"

QGC_LOGGING_CATEGORY(VEGAFirmwarePluginLog, "FirmwarePlugin.VEGAFirmwarePlugin")

namespace {
constexpr float kMinInt32AsFloat = -2147483648.0f;
constexpr float kMaxInt32BoundAsFloat = 2147483648.0f;
}  // namespace

VEGAFirmwarePlugin::VEGAFirmwarePlugin(QObject* parent)
    : FirmwarePlugin(parent)
{
    qCDebug(VEGAFirmwarePluginLog) << this;
}

VEGAFirmwarePlugin::~VEGAFirmwarePlugin()
{
    qCDebug(VEGAFirmwarePluginLog) << this;
}

bool VEGAFirmwarePlugin::isVegaCustomVersion(const QString& customVersion)
{
    static const QRegularExpression vegaVersionPattern(QStringLiteral("^ARIES[0-9]{3}$"));
    return vegaVersionPattern.match(customVersion.trimmed()).hasMatch();
}

bool VEGAFirmwarePlugin::isVegaAriesVehicle(const Vehicle* vehicle)
{
    if (!vehicle || vehicle->isOfflineEditingVehicle()) {
        return false;
    }

    if (vehicle->firmwareType() != MAV_AUTOPILOT_GENERIC) {
        return false;
    }

    if (vehicle->vehicleType() != MAV_TYPE_QUADROTOR) {
        return false;
    }

    return isVegaCustomVersion(vehicle->gitHash());
}

AutoPilotPlugin* VEGAFirmwarePlugin::autopilotPlugin(Vehicle* vehicle) const
{
    return new VEGAAutoPilotPlugin(vehicle, vehicle);
}

bool VEGAFirmwarePlugin::isCapable(const Vehicle* vehicle, FirmwareCapabilities capabilities) const
{
    Q_UNUSED(vehicle);
    Q_UNUSED(capabilities);
    return false;
}

QStringList VEGAFirmwarePlugin::flightModes(Vehicle* vehicle) const
{
    Q_UNUSED(vehicle);
    return {};
}

QString VEGAFirmwarePlugin::flightMode(uint8_t base_mode, uint32_t custom_mode) const
{
    if (base_mode & MAV_MODE_FLAG_CUSTOM_MODE_ENABLED) {
        // Preserve wire IDs for incoming heartbeats even with an empty selection list.
        const QStringList modes = {tr("Stabilize"), tr("Alt Hold"), tr("Loiter"), tr("RTL"), tr("Land"),
                                   tr("Takeoff"), tr("Manual"), tr("Guided"), tr("Auto")};
        if (custom_mode < static_cast<uint32_t>(modes.size())) {
            return modes.at(static_cast<qsizetype>(custom_mode));
        }
        return tr("Unknown %1").arg(custom_mode);
    }

    if (base_mode & MAV_MODE_FLAG_SAFETY_ARMED) {
        return tr("Armed");
    }
    return tr("PreFlight");
}

bool VEGAFirmwarePlugin::setFlightMode(const QString& flightMode, uint8_t* base_mode,
                                       uint32_t* custom_mode) const
{
    Q_UNUSED(flightMode);
    if (base_mode) {
        *base_mode = 0;
    }
    if (custom_mode) {
        *custom_mode = 0;
    }
    return false;
}

QList<MAV_CMD> VEGAFirmwarePlugin::supportedMissionCommands(QGCMAVLink::VehicleClass_t vehicleClass) const
{
    Q_UNUSED(vehicleClass);
    return {MAV_CMD_NAV_WAYPOINT, MAV_CMD_NAV_LOITER_UNLIM, MAV_CMD_NAV_LOITER_TIME,
            MAV_CMD_NAV_RETURN_TO_LAUNCH, MAV_CMD_NAV_LAND, MAV_CMD_NAV_TAKEOFF, MAV_CMD_NAV_DELAY};
}

bool VEGAFirmwarePlugin::supportsArming(const Vehicle* vehicle) const
{
    Q_UNUSED(vehicle);
    return false;
}

bool VEGAFirmwarePlugin::supportsSetHome(const Vehicle* vehicle) const
{
    return isVegaAriesVehicle(vehicle);
}

bool VEGAFirmwarePlugin::supportsMissionUpload(const Vehicle* vehicle) const
{
    return isVegaAriesVehicle(vehicle);
}

QString VEGAFirmwarePlugin::missionFlightMode() const
{
    return tr("Auto");
}

QString VEGAFirmwarePlugin::rtlFlightMode() const
{
    return tr("RTL");
}

QString VEGAFirmwarePlugin::_internalParameterMetaDataFile(const Vehicle* vehicle) const
{
    Q_UNUSED(vehicle);
    return QStringLiteral(":/FirmwarePlugin/VEGA/VEGAParameterFactMetaData.json");
}

ParameterMetaData* VEGAFirmwarePlugin::_createParameterMetaData()
{
    return new VEGAParameterMetaData();
}

bool VEGAFirmwarePlugin::decodeVegaFloatEncodedInt32(float wireFloat, qint32& outValue)
{
    if (!std::isfinite(wireFloat) || (wireFloat < kMinInt32AsFloat) || (wireFloat >= kMaxInt32BoundAsFloat)) {
        return false;
    }

    const qint32 rounded = static_cast<qint32>(wireFloat);
    if (static_cast<float>(rounded) != wireFloat) {
        return false;
    }

    outValue = rounded;
    return true;
}

bool VEGAFirmwarePlugin::encodeVegaInt32AsFloat(qint32 value, float& outWireFloat)
{
    const float wireFloat = static_cast<float>(value);
    if (!std::isfinite(wireFloat)) {
        return false;
    }

    outWireFloat = wireFloat;
    return true;
}

bool VEGAFirmwarePlugin::convertIncomingParamValueMessage(mavlink_message_t* message, uint8_t targetComponent)
{
    if (!message || (message->msgid != MAVLINK_MSG_ID_PARAM_VALUE)) {
        return false;
    }

    if ((targetComponent != 0U) && (message->compid != targetComponent)) {
        return false;
    }

    mavlink_param_value_t paramValue{};
    mavlink_msg_param_value_decode(message, &paramValue);
    if (paramValue.param_type != MAV_PARAM_TYPE_INT32) {
        return false;
    }

    qint32 decodedInt = 0;
    if (!decodeVegaFloatEncodedInt32(paramValue.param_value, decodedInt)) {
        qCWarning(VEGAFirmwarePluginLog) << "Rejected non-exact VEGA float-encoded Int32 PARAM_VALUE:"
                                         << QByteArray(paramValue.param_id, MAVLINK_MSG_PARAM_VALUE_FIELD_PARAM_ID_LEN)
                                         << paramValue.param_value;
        return false;
    }

    mavlink_param_union_t paramUnion{};
    paramUnion.type = MAV_PARAM_TYPE_INT32;
    paramUnion.param_int32 = decodedInt;
    paramValue.param_value = paramUnion.param_float;

    mavlink_status_t status{};
    status.current_tx_seq = message->seq;
    if (message->magic == MAVLINK_STX_MAVLINK1) {
        status.flags |= MAVLINK_STATUS_FLAG_OUT_MAVLINK1;
    }

    (void) mavlink_msg_param_value_encode_status(message->sysid, message->compid, &status, message, &paramValue);
    return true;
}

bool VEGAFirmwarePlugin::convertOutgoingParamSetMessage(mavlink_message_t* message, uint8_t mavlinkChannel,
                                                        uint8_t targetComponent)
{
    if (!message || (message->msgid != MAVLINK_MSG_ID_PARAM_SET)) {
        return false;
    }

    mavlink_param_set_t paramSet{};
    mavlink_msg_param_set_decode(message, &paramSet);

    if ((targetComponent != 0U) && (paramSet.target_component != 0U) &&
        (paramSet.target_component != targetComponent)) {
        return false;
    }

    if (paramSet.param_type != MAV_PARAM_TYPE_INT32) {
        return false;
    }

    mavlink_param_union_t paramUnion{};
    paramUnion.param_float = paramSet.param_value;

    float encodedWireFloat = 0.0f;
    if (!encodeVegaInt32AsFloat(paramUnion.param_int32, encodedWireFloat)) {
        return false;
    }

    paramSet.param_value = encodedWireFloat;

    const uint8_t targetSystem = mavlink_msg_get_target_sysid(message, mavlink_get_msg_entry(message->msgid));
    (void) mavlink_msg_param_set_pack_chan(message->sysid, message->compid, mavlinkChannel, message, targetSystem,
                                           paramSet.target_component, paramSet.param_id, paramSet.param_value,
                                           paramSet.param_type);
    return true;
}

bool VEGAFirmwarePlugin::adjustIncomingMavlinkMessage(Vehicle* vehicle, mavlink_message_t* message)
{
    if (!message || (message->msgid != MAVLINK_MSG_ID_PARAM_VALUE)) {
        return true;
    }

    const uint8_t compId =
        vehicle ? static_cast<uint8_t>(vehicle->defaultComponentId()) : static_cast<uint8_t>(MAV_COMP_ID_AUTOPILOT1);
    if (message->compid != compId || mavlink_msg_param_value_get_param_type(message) != MAV_PARAM_TYPE_INT32) {
        return true;
    }
    return convertIncomingParamValueMessage(message, compId);
}

void VEGAFirmwarePlugin::adjustOutgoingMavlinkMessageThreadSafe(Vehicle* vehicle, LinkInterface* outgoingLink,
                                                                mavlink_message_t* message)
{
    if (!outgoingLink || !message || (message->msgid != MAVLINK_MSG_ID_PARAM_SET)) {
        return;
    }

    const uint8_t compId =
        vehicle ? static_cast<uint8_t>(vehicle->defaultComponentId()) : static_cast<uint8_t>(MAV_COMP_ID_AUTOPILOT1);
    QMutexLocker locker(&_adjustOutgoingMavlinkMutex);
    (void) convertOutgoingParamSetMessage(message, outgoingLink->mavlinkChannel(), compId);
}
