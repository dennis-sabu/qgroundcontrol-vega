#pragma once

#include <cmath>

#include <QtCore/QElapsedTimer>
#include <QtCore/QLoggingCategory>
#include <QtCore/QObject>
#include <QtCore/QPointer>
#include <QtCore/QString>
#include <QtCore/QTimer>
#include <QtCore/QVariantList>
#include <QtGui/QVector3D>
#include <QtQmlIntegration/QtQmlIntegration>

#include "MAVLinkMessageType.h"

class BatteryFactGroup;
class Fact;
class Vehicle;

Q_DECLARE_LOGGING_CATEGORY(VEGATelemetryModelLog)

/// \brief Live MAVLink and FactGroup telemetry model for VEGA ARIES vehicles.
///
/// Parses real VEGA ARIES telemetry streams directly where QGC FactGroups lack coverage
/// (SYS_STATUS voltage/load/comm, HEARTBEAT system_status, HIGHRES_IMU, SCALED_IMU,
/// GPS_RAW_INT, GLOBAL_POSITION_INT, RC_CHANNELS, SERVO_OUTPUT_RAW, NAMED_VALUE_FLOAT,
/// and STATUSTEXT) while tracking VehicleFactGroup attitude state. Maintains explicit
/// validity flags and resets live telemetry state on communication or primary link loss.
class VEGATelemetryModel : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("")

    // Link & System / Heartbeat / SYS_STATUS
    Q_PROPERTY(bool linkActive READ linkActive NOTIFY telemetryChanged)
    Q_PROPERTY(bool telemetryStale READ telemetryStale NOTIFY telemetryChanged)
    Q_PROPERTY(qint64 telemetryAgeMs READ telemetryAgeMs NOTIFY telemetryChanged)
    Q_PROPERTY(bool armed READ armed NOTIFY telemetryChanged)
    Q_PROPERTY(int baseMode READ baseMode NOTIFY telemetryChanged)
    Q_PROPERTY(quint32 customMode READ customMode NOTIFY telemetryChanged)
    Q_PROPERTY(QString flightModeLabel READ flightModeLabel NOTIFY telemetryChanged)
    Q_PROPERTY(bool sysStatusValid READ sysStatusValid NOTIFY telemetryChanged)
    Q_PROPERTY(int systemStatus READ systemStatus NOTIFY telemetryChanged)
    Q_PROPERTY(QString systemStatusLabel READ systemStatusLabel NOTIFY telemetryChanged)
    Q_PROPERTY(double cpuLoadPct READ cpuLoadPct NOTIFY telemetryChanged)
    Q_PROPERTY(double commDropRatePct READ commDropRatePct NOTIFY telemetryChanged)
    Q_PROPERTY(int commErrors READ commErrors NOTIFY telemetryChanged)

    // Attitude (VehicleFactGroup + ATTITUDE 30 rates)
    Q_PROPERTY(bool attitudeValid READ attitudeValid NOTIFY telemetryChanged)
    Q_PROPERTY(double rollDeg READ rollDeg NOTIFY telemetryChanged)
    Q_PROPERTY(double pitchDeg READ pitchDeg NOTIFY telemetryChanged)
    Q_PROPERTY(double yawDeg READ yawDeg NOTIFY telemetryChanged)
    Q_PROPERTY(double rollRateDegS READ rollRateDegS NOTIFY telemetryChanged)
    Q_PROPERTY(double pitchRateDegS READ pitchRateDegS NOTIFY telemetryChanged)
    Q_PROPERTY(double yawRateDegS READ yawRateDegS NOTIFY telemetryChanged)

    // IMU (HIGHRES_IMU 105 + SCALED_IMU 26)
    Q_PROPERTY(bool imuTelemetryValid READ imuTelemetryValid NOTIFY telemetryChanged)
    Q_PROPERTY(QVector3D accelMss READ accelMss NOTIFY telemetryChanged)
    Q_PROPERTY(QVector3D gyroRadS READ gyroRadS NOTIFY telemetryChanged)
    Q_PROPERTY(bool imuTempValid READ imuTempValid NOTIFY telemetryChanged)
    Q_PROPERTY(double imuTempC READ imuTempC NOTIFY telemetryChanged)
    Q_PROPERTY(bool scaledImuValid READ scaledImuValid NOTIFY telemetryChanged)
    Q_PROPERTY(QVector3D scaledAccelMg READ scaledAccelMg NOTIFY telemetryChanged)
    Q_PROPERTY(QVector3D scaledGyroMradS READ scaledGyroMradS NOTIFY telemetryChanged)

    // Baro (HIGHRES_IMU 105 + GLOBAL_POSITION_INT 33)
    Q_PROPERTY(bool baroTelemetryValid READ baroTelemetryValid NOTIFY telemetryChanged)
    Q_PROPERTY(double absPressureHpa READ absPressureHpa NOTIFY telemetryChanged)
    Q_PROPERTY(double pressureAltM READ pressureAltM NOTIFY telemetryChanged)
    Q_PROPERTY(bool relativeAltValid READ relativeAltValid NOTIFY telemetryChanged)
    Q_PROPERTY(double relativeAltM READ relativeAltM NOTIFY telemetryChanged)

    // GNSS (GPS_RAW_INT 24 + GLOBAL_POSITION_INT 33) & Airspeed / Altitude
    Q_PROPERTY(bool gnssTelemetryValid READ gnssTelemetryValid NOTIFY telemetryChanged)
    Q_PROPERTY(bool gnssDetected READ gnssDetected NOTIFY telemetryChanged)
    Q_PROPERTY(bool gnssFixValid READ gnssFixValid NOTIFY telemetryChanged)
    Q_PROPERTY(int gnssFixType READ gnssFixType NOTIFY telemetryChanged)
    Q_PROPERTY(QString gnssFixLabel READ gnssFixLabel NOTIFY telemetryChanged)
    Q_PROPERTY(int gnssSatellites READ gnssSatellites NOTIFY telemetryChanged)
    Q_PROPERTY(double gnssLat READ gnssLat NOTIFY telemetryChanged)
    Q_PROPERTY(double gnssLon READ gnssLon NOTIFY telemetryChanged)
    Q_PROPERTY(double gnssAltMslM READ gnssAltMslM NOTIFY telemetryChanged)
    Q_PROPERTY(bool absAltValid READ absAltValid NOTIFY telemetryChanged)
    Q_PROPERTY(double absAltM READ absAltM NOTIFY telemetryChanged)
    Q_PROPERTY(double gnssHdop READ gnssHdop NOTIFY telemetryChanged)
    Q_PROPERTY(bool groundSpeedValid READ groundSpeedValid NOTIFY telemetryChanged)
    Q_PROPERTY(double groundSpeedMs READ groundSpeedMs NOTIFY telemetryChanged)
    Q_PROPERTY(double gnssVelMs READ gnssVelMs NOTIFY telemetryChanged)
    Q_PROPERTY(double gnssCogDeg READ gnssCogDeg NOTIFY telemetryChanged)
    Q_PROPERTY(bool airspeedValid READ airspeedValid NOTIFY telemetryChanged)
    Q_PROPERTY(double airspeedMs READ airspeedMs NOTIFY telemetryChanged)

    // Power (SYS_STATUS + BATTERY_STATUS fallback + PWR_RIP NVF + QGC threshold view)
    Q_PROPERTY(bool batteryVoltageValid READ batteryVoltageValid NOTIFY telemetryChanged)
    Q_PROPERTY(double batteryVoltageV READ batteryVoltageV NOTIFY telemetryChanged)
    Q_PROPERTY(bool batteryCurrentValid READ batteryCurrentValid NOTIFY telemetryChanged)
    Q_PROPERTY(double batteryCurrentA READ batteryCurrentA NOTIFY telemetryChanged)
    Q_PROPERTY(bool batteryRemainingValid READ batteryRemainingValid NOTIFY telemetryChanged)
    Q_PROPERTY(int batteryRemainingPct READ batteryRemainingPct NOTIFY telemetryChanged)
    Q_PROPERTY(bool powerRippleValid READ powerRippleValid NOTIFY telemetryChanged)
    Q_PROPERTY(double powerRippleMv READ powerRippleMv NOTIFY telemetryChanged)
    Q_PROPERTY(PowerHealthState powerHealthState READ powerHealthState NOTIFY telemetryChanged)
    Q_PROPERTY(QString powerHealthLabel READ powerHealthLabel NOTIFY telemetryChanged)
    Q_PROPERTY(QString powerHealthDetail READ powerHealthDetail NOTIFY telemetryChanged)

    // RC & Servo (RC_CHANNELS 65 + SERVO_OUTPUT_RAW 36)
    Q_PROPERTY(bool rcTelemetryValid READ rcTelemetryValid NOTIFY telemetryChanged)
    Q_PROPERTY(QVariantList rcChannels READ rcChannels NOTIFY telemetryChanged)
    Q_PROPERTY(int sbusState READ sbusState NOTIFY telemetryChanged)
    Q_PROPERTY(int rcRawCount READ rcRawCount NOTIFY telemetryChanged)
    Q_PROPERTY(int rcRssiRaw READ rcRssiRaw NOTIFY telemetryChanged)
    Q_PROPERTY(bool rcRssiAvailable READ rcRssiAvailable NOTIFY telemetryChanged)
    Q_PROPERTY(bool servoTelemetryValid READ servoTelemetryValid NOTIFY telemetryChanged)
    Q_PROPERTY(QVariantList servoOutputs READ servoOutputs NOTIFY telemetryChanged)

    // NAMED_VALUE_FLOAT (251) Health & Scheduler Metrics
    Q_PROPERTY(bool healthMetricsValid READ healthMetricsValid NOTIFY telemetryChanged)
    Q_PROPERTY(bool sysHealthValid READ sysHealthValid NOTIFY telemetryChanged)
    Q_PROPERTY(int sysHealthCode READ sysHealthCode NOTIFY telemetryChanged)
    Q_PROPERTY(QString sysHealthLabel READ sysHealthLabel NOTIFY telemetryChanged)
    Q_PROPERTY(bool cpuPctValid READ cpuPctValid NOTIFY telemetryChanged)
    Q_PROPERTY(double cpuPct READ cpuPct NOTIFY telemetryChanged)
    Q_PROPERTY(bool cpuPeakPctValid READ cpuPeakPctValid NOTIFY telemetryChanged)
    Q_PROPERTY(double cpuPeakPct READ cpuPeakPct NOTIFY telemetryChanged)
    Q_PROPERTY(bool ramPctValid READ ramPctValid NOTIFY telemetryChanged)
    Q_PROPERTY(double ramPct READ ramPct NOTIFY telemetryChanged)
    Q_PROPERTY(bool stackPeakValid READ stackPeakValid NOTIFY telemetryChanged)
    Q_PROPERTY(double stackPeakBytes READ stackPeakBytes NOTIFY telemetryChanged)
    Q_PROPERTY(bool boardTempValid READ boardTempValid NOTIFY telemetryChanged)
    Q_PROPERTY(double boardTempC READ boardTempC NOTIFY telemetryChanged)
    Q_PROPERTY(bool loopHzValid READ loopHzValid NOTIFY telemetryChanged)
    Q_PROPERTY(double loopHz READ loopHz NOTIFY telemetryChanged)
    Q_PROPERTY(bool taskMaxValid READ taskMaxValid NOTIFY telemetryChanged)
    Q_PROPERTY(double taskMaxUs READ taskMaxUs NOTIFY telemetryChanged)
    Q_PROPERTY(bool taskImuValid READ taskImuValid NOTIFY telemetryChanged)
    Q_PROPERTY(double taskImuUs READ taskImuUs NOTIFY telemetryChanged)
    Q_PROPERTY(bool taskBaroValid READ taskBaroValid NOTIFY telemetryChanged)
    Q_PROPERTY(double taskBaroUs READ taskBaroUs NOTIFY telemetryChanged)
    Q_PROPERTY(bool taskMavRxValid READ taskMavRxValid NOTIFY telemetryChanged)
    Q_PROPERTY(double taskMavRxUs READ taskMavRxUs NOTIFY telemetryChanged)
    Q_PROPERTY(bool taskMavTxValid READ taskMavTxValid NOTIFY telemetryChanged)
    Q_PROPERTY(double taskMavTxUs READ taskMavTxUs NOTIFY telemetryChanged)

    // STATUSTEXT (253) bounded event ring (newest-first, max 12 entries)
    Q_PROPERTY(QVariantList healthLog READ healthLog NOTIFY healthLogChanged)
    Q_PROPERTY(int healthLogCount READ healthLogCount NOTIFY healthLogChanged)

    // Phase 4: Command Result History, Mission Sync & Telemetry Logging Status
    Q_PROPERTY(QVariantList commandHistory READ commandHistory NOTIFY commandHistoryChanged)
    Q_PROPERTY(int commandHistoryCount READ commandHistoryCount NOTIFY commandHistoryChanged)
    Q_PROPERTY(int unexpectedAckCount READ unexpectedAckCount NOTIFY commandHistoryChanged)
    Q_PROPERTY(int missionItemCount READ missionItemCount NOTIFY missionStatusChanged)
    Q_PROPERTY(QString missionSyncStatus READ missionSyncStatus NOTIFY missionStatusChanged)
    Q_PROPERTY(QString missionLastError READ missionLastError NOTIFY missionStatusChanged)
    Q_PROPERTY(bool missionUploadSupported READ missionUploadSupported CONSTANT)
    Q_PROPERTY(bool tlogSaveEnabled READ tlogSaveEnabled NOTIFY tlogSettingsChanged)
    Q_PROPERTY(bool tlogSaveNotArmedEnabled READ tlogSaveNotArmedEnabled NOTIFY tlogSettingsChanged)
    Q_PROPERTY(QString tlogStatusLabel READ tlogStatusLabel NOTIFY tlogSettingsChanged)

public:
    enum class PowerHealthState
    {
        Unknown = 0,
        Normal,
        Warning,
        Critical,
        NotDetected,
    };
    Q_ENUM(PowerHealthState)

    static constexpr int MAX_HEALTH_LOG_ENTRIES = 12;
    static constexpr int MAX_COMMAND_HISTORY_ENTRIES = 20;
    static constexpr int DEFAULT_STALE_TIMEOUT_MS = 3500;

    explicit VEGATelemetryModel(Vehicle* vehicle, QObject* parent = nullptr);
    ~VEGATelemetryModel() override;

    Q_INVOKABLE void clearHealthLog();
    Q_INVOKABLE void clearCommandHistory();
    Q_INVOKABLE void requestAutopilotCapabilities();
    Q_INVOKABLE void requestTelemetrySnapshot(int messageId);
    Q_INVOKABLE void refreshMissionFromVehicle();
    Q_INVOKABLE void probeCommand(int commandId, float param1 = 0.0f);
    Q_INVOKABLE void setStaleTimeoutMs(int timeoutMs);
    Q_INVOKABLE void evaluateStaleness();

    [[nodiscard]] bool linkActive() const { return _linkActive; }

    [[nodiscard]] bool telemetryStale() const { return _telemetryStale; }

    [[nodiscard]] qint64 telemetryAgeMs() const
    {
        return _lastTelemetryTimer.isValid() ? _lastTelemetryTimer.elapsed() : -1;
    }

    [[nodiscard]] bool armed() const { return _armed; }

    [[nodiscard]] int baseMode() const { return _baseMode; }

    [[nodiscard]] quint32 customMode() const { return _customMode; }

    [[nodiscard]] QString flightModeLabel() const { return _flightModeLabel; }

    [[nodiscard]] bool sysStatusValid() const { return _sysStatusValid; }

    [[nodiscard]] int systemStatus() const { return _systemStatus; }

    [[nodiscard]] QString systemStatusLabel() const { return _systemStatusLabel; }

    [[nodiscard]] double cpuLoadPct() const { return _cpuLoadPct; }

    [[nodiscard]] double commDropRatePct() const { return _commDropRatePct; }

    [[nodiscard]] int commErrors() const { return _commErrors; }

    [[nodiscard]] bool attitudeValid() const { return _attitudeValid; }

    [[nodiscard]] double rollDeg() const { return _rollDeg; }

    [[nodiscard]] double pitchDeg() const { return _pitchDeg; }

    [[nodiscard]] double yawDeg() const { return _yawDeg; }

    [[nodiscard]] double rollRateDegS() const { return _rollRateDegS; }

    [[nodiscard]] double pitchRateDegS() const { return _pitchRateDegS; }

    [[nodiscard]] double yawRateDegS() const { return _yawRateDegS; }

    [[nodiscard]] bool imuTelemetryValid() const { return _imuTelemetryValid; }

    [[nodiscard]] QVector3D accelMss() const { return _accelMss; }

    [[nodiscard]] QVector3D gyroRadS() const { return _gyroRadS; }

    [[nodiscard]] bool imuTempValid() const { return _imuTempValid; }

    [[nodiscard]] double imuTempC() const { return _imuTempC; }

    [[nodiscard]] bool scaledImuValid() const { return _scaledImuValid; }

    [[nodiscard]] QVector3D scaledAccelMg() const { return _scaledAccelMg; }

    [[nodiscard]] QVector3D scaledGyroMradS() const { return _scaledGyroMradS; }

    [[nodiscard]] bool baroTelemetryValid() const { return _baroTelemetryValid; }

    [[nodiscard]] double absPressureHpa() const { return _absPressureHpa; }

    [[nodiscard]] double pressureAltM() const { return _pressureAltM; }

    [[nodiscard]] bool relativeAltValid() const { return _relativeAltValid; }

    [[nodiscard]] double relativeAltM() const { return _relativeAltM; }

    [[nodiscard]] bool gnssTelemetryValid() const { return _gnssTelemetryValid; }

    [[nodiscard]] bool gnssDetected() const { return _gnssDetected; }

    [[nodiscard]] bool gnssFixValid() const { return _gnssFixValid; }

    [[nodiscard]] int gnssFixType() const { return _gnssFixType; }

    [[nodiscard]] QString gnssFixLabel() const { return _gnssFixLabel; }

    [[nodiscard]] int gnssSatellites() const { return _gnssSatellites; }

    [[nodiscard]] double gnssLat() const { return _gnssLat; }

    [[nodiscard]] double gnssLon() const { return _gnssLon; }

    [[nodiscard]] double gnssAltMslM() const { return _gnssAltMslM; }

    [[nodiscard]] double gnssHdop() const { return _gnssHdop; }

    [[nodiscard]] double gnssVelMs() const { return _gnssVelMs; }

    [[nodiscard]] bool absAltValid() const
    {
        return _gnssTelemetryValid && _gnssFixValid && std::isfinite(_gnssAltMslM);
    }

    [[nodiscard]] double absAltM() const { return _gnssAltMslM; }

    [[nodiscard]] bool groundSpeedValid() const
    {
        return _gnssTelemetryValid && _gnssFixValid && std::isfinite(_gnssVelMs);
    }

    [[nodiscard]] double groundSpeedMs() const { return _gnssVelMs; }

    [[nodiscard]] double gnssCogDeg() const { return _gnssCogDeg; }

    [[nodiscard]] bool airspeedValid() const { return _airspeedValid; }

    [[nodiscard]] double airspeedMs() const { return _airspeedMs; }

    [[nodiscard]] bool batteryVoltageValid() const { return _batteryVoltageValid; }

    [[nodiscard]] double batteryVoltageV() const { return _batteryVoltageV; }

    [[nodiscard]] bool batteryCurrentValid() const { return _batteryCurrentValid; }

    [[nodiscard]] double batteryCurrentA() const { return _batteryCurrentA; }

    [[nodiscard]] bool batteryRemainingValid() const { return _batteryRemainingValid; }

    [[nodiscard]] int batteryRemainingPct() const { return _batteryRemainingPct; }

    [[nodiscard]] bool powerRippleValid() const { return _powerRippleValid; }

    [[nodiscard]] double powerRippleMv() const { return _powerRippleMv; }

    [[nodiscard]] PowerHealthState powerHealthState() const { return _powerHealthState; }

    [[nodiscard]] QString powerHealthLabel() const { return _powerHealthLabel; }

    [[nodiscard]] QString powerHealthDetail() const { return _powerHealthDetail; }

    [[nodiscard]] bool rcTelemetryValid() const { return _rcTelemetryValid; }

    [[nodiscard]] QVariantList rcChannels() const { return _rcChannels; }

    [[nodiscard]] int sbusState() const { return _sbusState; }

    [[nodiscard]] int rcRawCount() const { return _rcRawCount; }

    [[nodiscard]] int rcRssiRaw() const { return _rcRssiRaw; }

    [[nodiscard]] bool rcRssiAvailable() const { return _rcTelemetryValid && (_rcRssiRaw >= 0) && (_rcRssiRaw <= 100); }

    [[nodiscard]] bool servoTelemetryValid() const { return _servoTelemetryValid; }

    [[nodiscard]] QVariantList servoOutputs() const { return _servoOutputs; }

    [[nodiscard]] bool healthMetricsValid() const { return _healthMetricsValid; }

    [[nodiscard]] bool sysHealthValid() const { return _sysHealthValid; }

    [[nodiscard]] int sysHealthCode() const { return _sysHealthCode; }

    [[nodiscard]] QString sysHealthLabel() const { return _sysHealthLabel; }

    [[nodiscard]] bool cpuPctValid() const { return _cpuPctValid; }

    [[nodiscard]] double cpuPct() const { return _cpuPct; }

    [[nodiscard]] bool cpuPeakPctValid() const { return _cpuPeakPctValid; }

    [[nodiscard]] double cpuPeakPct() const { return _cpuPeakPct; }

    [[nodiscard]] bool ramPctValid() const { return _ramPctValid; }

    [[nodiscard]] double ramPct() const { return _ramPct; }

    [[nodiscard]] bool stackPeakValid() const { return _stackPeakValid; }

    [[nodiscard]] double stackPeakBytes() const { return _stackPeakBytes; }

    [[nodiscard]] bool boardTempValid() const { return _boardTempValid; }

    [[nodiscard]] double boardTempC() const { return _boardTempC; }

    [[nodiscard]] bool loopHzValid() const { return _loopHzValid; }

    [[nodiscard]] double loopHz() const { return _loopHz; }

    [[nodiscard]] bool taskMaxValid() const { return _taskMaxValid; }

    [[nodiscard]] double taskMaxUs() const { return _taskMaxUs; }

    [[nodiscard]] bool taskImuValid() const { return _taskImuValid; }

    [[nodiscard]] double taskImuUs() const { return _taskImuUs; }

    [[nodiscard]] bool taskBaroValid() const { return _taskBaroValid; }

    [[nodiscard]] double taskBaroUs() const { return _taskBaroUs; }

    [[nodiscard]] bool taskMavRxValid() const { return _taskMavRxValid; }

    [[nodiscard]] double taskMavRxUs() const { return _taskMavRxUs; }

    [[nodiscard]] bool taskMavTxValid() const { return _taskMavTxValid; }

    [[nodiscard]] double taskMavTxUs() const { return _taskMavTxUs; }

    [[nodiscard]] QVariantList healthLog() const { return _healthLog; }

    [[nodiscard]] int healthLogCount() const { return static_cast<int>(_healthLog.size()); }

    [[nodiscard]] QVariantList commandHistory() const { return _commandHistory; }

    [[nodiscard]] int commandHistoryCount() const { return static_cast<int>(_commandHistory.size()); }

    [[nodiscard]] int unexpectedAckCount() const { return _unexpectedAckCount; }

    [[nodiscard]] int missionItemCount() const { return _missionItemCount; }

    [[nodiscard]] QString missionSyncStatus() const { return _missionSyncStatus; }

    [[nodiscard]] QString missionLastError() const { return _missionLastError; }

    [[nodiscard]] bool missionUploadSupported() const;

    [[nodiscard]] bool tlogSaveEnabled() const;
    [[nodiscard]] bool tlogSaveNotArmedEnabled() const;
    [[nodiscard]] QString tlogStatusLabel() const;

signals:
    void telemetryChanged();
    void healthLogChanged();
    void commandHistoryChanged();
    void missionStatusChanged();
    void tlogSettingsChanged();

private slots:
    void _onMavlinkMessageReceived(const mavlink_message_t& message);
    void _onLinkStateChanged();
    void _onAttitudeFactChanged();
    void _onBatteriesChanged();
    void _onFallbackBatteryChanged();
    void _onVehicleModeOrArmChanged();
    void _onMavCommandResult(quint32 vehicleId, int targetComponent, int command, int ackResult, int failureCode);
    void _onMissionItemsAvailable(bool removeAllRequested);
    void _onMissionError(int errorCode, const QString& errorMsg);
    void _onMissionInProgressChanged(bool inProgress);
    void _onStaleWatchdogTimeout();

private:
    void _connectVehicleSignals();
    void _connectPrimaryBatteryFallback();
    void _resetLiveTelemetry();
    void _updateLinkActiveState();
    bool _handleHeartbeat(const mavlink_message_t& message);
    bool _handleSysStatus(const mavlink_message_t& message);
    bool _handleAttitude(const mavlink_message_t& message);
    bool _handleHighresImu(const mavlink_message_t& message);
    bool _handleScaledImu(const mavlink_message_t& message);
    bool _handleGpsRawInt(const mavlink_message_t& message);
    bool _handleGlobalPositionInt(const mavlink_message_t& message);
    bool _handleRcChannels(const mavlink_message_t& message);
    bool _handleServoOutputRaw(const mavlink_message_t& message);
    bool _handleNamedValueFloat(const mavlink_message_t& message);
    bool _handleVfrHud(const mavlink_message_t& message);
    void _handleStatusText(const mavlink_message_t& message);
    void _markTelemetryFresh();
    void _appendCommandHistory(int command, const QString& resultLabel, const QString& detail, bool isError);
    bool _syncBatteryFromSources();
    int _confirmedPowerSetting(const QString& name, int fallback) const;
    bool _updatePowerHealthView();
    bool _syncAttitudeFromFactGroup();

    QPointer<Vehicle> _vehicle;
    QPointer<BatteryFactGroup> _fallbackBattery;

    bool _linkActive = false;
    bool _telemetryStale = false;
    int _staleTimeoutMs = DEFAULT_STALE_TIMEOUT_MS;
    QElapsedTimer _lastTelemetryTimer;
    QTimer _staleWatchdogTimer;

    bool _armed = false;
    int _baseMode = 0;
    quint32 _customMode = 0;
    QString _flightModeLabel = QStringLiteral("PreFlight");

    // SYS_STATUS / HEARTBEAT raw tracking
    bool _sysStatusValid = false;
    int _systemStatus = -1;
    QString _systemStatusLabel = QStringLiteral("Unknown");
    double _cpuLoadPct = 0.0;
    double _commDropRatePct = 0.0;
    int _commErrors = 0;

    bool _sysStatusVoltageValid = false;
    double _sysStatusVoltageV = 0.0;
    bool _sysStatusCurrentKnown = false;
    double _sysStatusCurrentA = 0.0;
    bool _sysStatusRemainingKnown = false;
    int _sysStatusRemainingPct = -1;

    // Attitude
    bool _attitudeValid = false;
    double _rollDeg = 0.0;
    double _pitchDeg = 0.0;
    double _yawDeg = 0.0;
    double _rollRateDegS = 0.0;
    double _pitchRateDegS = 0.0;
    double _yawRateDegS = 0.0;

    // IMU
    bool _imuTelemetryValid = false;
    QVector3D _accelMss;
    QVector3D _gyroRadS;
    bool _imuTempValid = false;
    double _imuTempC = 0.0;
    bool _scaledImuValid = false;
    QVector3D _scaledAccelMg;
    QVector3D _scaledGyroMradS;

    // Baro
    bool _baroTelemetryValid = false;
    double _absPressureHpa = 0.0;
    double _pressureAltM = 0.0;
    bool _relativeAltValid = false;
    double _relativeAltM = 0.0;

    // GNSS
    bool _gnssTelemetryValid = false;
    bool _gnssDetected = false;
    bool _gnssFixValid = false;
    int _gnssFixType = 0;
    QString _gnssFixLabel = QStringLiteral("Unknown");
    int _gnssSatellites = -1;
    double _gnssLat = qQNaN();
    double _gnssLon = qQNaN();
    double _gnssAltMslM = qQNaN();
    double _gnssHdop = qQNaN();
    double _gnssVelMs = qQNaN();
    double _gnssCogDeg = qQNaN();
    bool _airspeedValid = false;
    double _airspeedMs = 0.0;

    // Power
    bool _batteryVoltageValid = false;
    double _batteryVoltageV = 0.0;
    bool _batteryCurrentValid = false;
    double _batteryCurrentA = 0.0;
    bool _batteryRemainingValid = false;
    int _batteryRemainingPct = -1;
    bool _powerRippleValid = false;
    double _powerRippleMv = 0.0;
    PowerHealthState _powerHealthState = PowerHealthState::Unknown;
    QString _powerHealthLabel = QStringLiteral("Unknown");
    QString _powerHealthDetail = QStringLiteral("Awaiting SYS_STATUS power telemetry");

    // RC & Servo
    QElapsedTimer _rcTimer;
    QElapsedTimer _sbusTimer;
    QVariantList _rcChannels;
    int _sbusState = -1;
    bool _rcTelemetryValid = false;
    int _rcRawCount = 0;
    int _rcRssiRaw = 255;
    bool _servoTelemetryValid = false;
    QVariantList _servoOutputs;

    // Health & Scheduler NVFs
    bool _healthMetricsValid = false;
    bool _sysHealthValid = false;
    int _sysHealthCode = -1;
    QString _sysHealthLabel = QStringLiteral("Unknown");
    bool _cpuPctValid = false;
    double _cpuPct = 0.0;
    bool _cpuPeakPctValid = false;
    double _cpuPeakPct = 0.0;
    bool _ramPctValid = false;
    double _ramPct = 0.0;
    bool _stackPeakValid = false;
    double _stackPeakBytes = 0.0;
    bool _boardTempValid = false;
    double _boardTempC = 0.0;
    bool _loopHzValid = false;
    double _loopHz = 0.0;
    bool _taskMaxValid = false;
    double _taskMaxUs = 0.0;
    bool _taskImuValid = false;
    double _taskImuUs = 0.0;
    bool _taskBaroValid = false;
    double _taskBaroUs = 0.0;
    bool _taskMavRxValid = false;
    double _taskMavRxUs = 0.0;
    bool _taskMavTxValid = false;
    double _taskMavTxUs = 0.0;

    QVariantList _healthLog;
    QVariantList _commandHistory;
    int _unexpectedAckCount = 0;
    int _missionItemCount = 0;
    QString _missionSyncStatus = QStringLiteral("Idle");
    QString _missionLastError;
};
