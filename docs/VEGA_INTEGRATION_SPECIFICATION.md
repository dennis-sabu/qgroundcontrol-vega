# VEGA ARIES — QGroundControl Integration Specification

**Target Platform**: VEGA ARIES v3.0 (THEJAS32 RISC-V Flight Controller)
**QGroundControl Base Commit**: `2f9ad436085d4874adbd391259c110fc16aa6cbf` (`master`)
**Reference Firmware Repository**: `C:\dev\vega-aries-firmware-nidar-2026` (read-only reference)
**Integration Status**: Phase 1 & Phase 2 Complete (MockLink & Automated Suite Verified; Physical Board Validation Pending)

---

## 1. Identity & Detection Contract

QGroundControl integrates VEGA ARIES while preserving `MAV_AUTOPILOT_GENERIC` and leaving generic MAVLink, PX4, and ArduPilot vehicles completely unaffected.

### Confirmed Identity Signature

| Field | Authoritative Firmware Source | Expected Value |
| :--- | :--- | :--- |
| Autopilot (`HEARTBEAT.autopilot`) | `comms/mavlink_usb.c` | `MAV_AUTOPILOT_GENERIC` (`0`) |
| Vehicle Type (`HEARTBEAT.type`) | `comms/mavlink_usb.c` | `MAV_TYPE_QUADROTOR` (`2`) |
| Flight Software Version (`AUTOPILOT_VERSION.flight_sw_version`) | `comms/mavlink_usb.c` | `0x00020000` (`0.2.0`) |
| Custom Version (`AUTOPILOT_VERSION.flight_custom_version`) | `comms/mavlink_usb.c` | `"ARIES020"` (validated via `^ARIES[0-9]{3}$`) |

### Identification Lifecycle

1. On initial `HEARTBEAT` (`MAV_AUTOPILOT_GENERIC`), `Vehicle` starts with stock `FirmwarePlugin` and `GenericAutoPilotPlugin`.
2. During initial connect, `InitialConnectStateMachine::_handleAutopilotVersionSuccess()` populates `Vehicle::_gitHash` from `AUTOPILOT_VERSION.flight_custom_version` and invokes `Vehicle::_refreshFirmwarePlugin()`.
3. `FirmwarePluginManager::firmwarePluginForVehicle(const Vehicle *)` queries each factory's `matchesVehicle(const Vehicle *)`.
4. `VEGAFirmwarePluginFactory::matchesVehicle()` delegates to `VEGAFirmwarePlugin::isVegaAriesVehicle(const Vehicle *)`, which requires **all** of:
   - Live connected vehicle (`vehicle && !vehicle->isOfflineEditingVehicle()`)
   - `vehicle->firmwareType() == MAV_AUTOPILOT_GENERIC`
   - `vehicle->vehicleType() == MAV_TYPE_QUADROTOR`
   - `VEGAFirmwarePlugin::isVegaCustomVersion(vehicle->gitHash())` (`^ARIES[0-9]{3}$`)
5. When confirmed, `Vehicle` swaps to `VEGAFirmwarePlugin`, recreates `_autopilotPlugin` as `VEGAAutoPilotPlugin` (emitting `autopilotPluginChanged` and `vegaFirmwareChanged`), and `VehicleReadiness` rebinds `setupCompleteChanged`.
6. If a `MAV_AUTOPILOT_GENERIC` autopilot does not present a matching `ARIES<nnn>` `flight_custom_version` (including standard generic autopilots), `VEGAFirmwarePluginFactory` returns `false`/`nullptr`, preserving stock generic QGC behavior.

---

## 2. Firmware Parameter Metadata (`VEGAParameterFactMetaData.json`)

Embedded under `:/FirmwarePlugin/VEGA/VEGAParameterFactMetaData.json` and loaded by `VEGAParameterMetaData`, defining all **105 RAM-only `Int32` parameters** from firmware `comms/sensor_compat.c`:

- **Frame parameters (Phase 1 primary focus, volatile RAM-only)**:
  - `FRAME_CLASS`: `Int32`, default `1` (`1: Quad`)
  - `FRAME_TYPE`: `Int32`, default `1` (`0: Plus`, `1: X`)
- **Calibration / Capability / Config parameters**:
  - `GYRO_BIAS_{X,Y,Z}_MDPS`, `ACCEL_BIAS_{X,Y,Z}_MG`, `BARO_BASE_PA`
  - `CAL_SCHEMA` (`1`), `MAG_SUPPORTED` (`0`), `CAL_VOLATILE` (`1`)
  - IMU filter/limit/health parameters (`IMU_ACC_*`, `IMU_GYR_*`, `IMU_TMP_ALPHA`, `IMU_WARMUP`, `IMU_BAD_MAX`)
  - Barometer filter/limit/health parameters (`BARO_P_*`, `BARO_T_ALPHA`, `BARO_MIN_PA`, `BARO_MAX_PA`, `BARO_MAX_STEP_PA`, `BARO_WARMUP`, `BARO_BAD_MAX`)
  - Board/runtime timing/peripheral constants (`SYS_CLK_HZ`, `PERIPH_CLK_HZ`, `CONSOLE_BAUD`, `MAVLINK_*`, `RC_*`, `GNSS_*`, `I2C_*`, `LED_*`, `LOOP_PERIOD_US`, `BARO_POLL_MS`, `ADC_POLL_MS`, `HEALTH_POLL_MS`, `IMU_CAL_SAMPLES`, `BARO_CAL_SAMPLES`, `GNSS_POLL_BYTES`)
  - IMU hardware settings, attitude-estimator bounds, GNSS thresholds, battery limits, CPU/temperature/memory/stack thresholds, and MAVLink/RC capability flags
  - PID and mixer parameters are catalogued but shown read-only because the current firmware has no active PID flight-control or motor-output path

Because `CAL_VOLATILE == 1` (and firmware has no non-volatile flash parameter storage yet), parameters reset to defaults across board reboots.

### MAVLink Wire Codec & Lifecycle (Phase 2)

- **Float-Encoded `Int32` Wire Adaptation (`VEGAFirmwarePlugin`)**: Firmware `comms/mavlink_usb.c` transmits `MAV_PARAM_TYPE_INT32` parameters over MAVLink using IEEE 754 float value encoding (`put_f32((float)param->value)` / `get_f32()`), whereas QGC `ParameterManager` uses byte-wise `mavlink_param_union_t` bit packing. `VEGAFirmwarePlugin::adjustIncomingMavlinkMessage()` (`PARAM_VALUE`) and `VEGAFirmwarePlugin::adjustOutgoingMavlinkMessageThreadSafe()` (`PARAM_SET`) translate transparently at the plugin boundary for confirmed VEGA ARIES vehicles only, leaving `ParameterManager` and all non-VEGA vehicles untouched.
- **Confirmed-RAM vs. Local-Draft Controller (`VEGAParameterController`)**: Exposed via `VEGAAutoPilotPlugin::parameterController`, separating firmware-confirmed `confirmedValue` from local unapplied `draftText`, enforcing signed `Int32` / range / cross-parameter (`BARO_MIN_PA < BARO_MAX_PA`, `FRAME_CLASS == 1`, `FRAME_TYPE in {0, 1}`) / float32-exactness validation before transmission, blocking concurrent writes, classifying rejections/timeouts/disconnects, and emitting the mandatory RAM-only post-write notice.

---

## 3. Truthful Capability Derivation (`VEGACapabilityModel`)

`VEGACapabilityModel` defines 7 explicit capability states (`CapabilityState` enum):
`Available`, `Connected`, `Supported`, `Unsupported`, `NotDetected`, `Unknown`, `NotYetVerified`.

| Subsystem / Metric | Evidence Source | Current VEGA ARIES Behavior (Phases 1 & 2) |
| :--- | :--- | :--- |
| Connection | `Vehicle` link & heartbeat state | `Connected` when connected (`Unknown` / disconnected otherwise) |
| Firmware Identity | `AUTOPILOT_VERSION` (`gitHash`, `firmwareMajor/Minor/PatchVersion`) | `Available` when confirmed (`ARIES020`, `0.2.0`) |
| Parameter Protocol | `ParameterManager::parametersReady()`, param count, `CAL_VOLATILE` | `Available` (`105` params, RAM-only volatile flag reported) |
| Frame Configuration | `FRAME_CLASS` & `FRAME_TYPE` facts | Metadata `Available` (`Quad (1)`, `Plus (0)` / `X (1)`); operational mixer `NotYetVerified` |
| IMU (Gyro / Accel) | `SYS_STATUS` `3D_GYRO \| 3D_ACCEL` present/enabled/health bits | `Available` when healthy bits reported; `NotDetected` / `Unknown` otherwise |
| Barometer | `SYS_STATUS` `ABSOLUTE_PRESSURE` present/enabled/health bits | `Available` when healthy; `NotDetected` / `Unknown` otherwise |
| Magnetometer | `SYS_STATUS` `3D_MAG` bits + `MAG_SUPPORTED` param | `Unsupported` when `MAG_SUPPORTED == 0` and bit absent |
| GNSS | `SYS_STATUS` GPS bit + `VehicleGPSFactGroup` fix/satellites | `NotDetected` when no GNSS lock/telemetry |
| Battery / Power | `SYS_STATUS` voltage/current/remaining + `BatteryFactGroup` | `NotDetected` when sentinel values (`UINT16_MAX` / `-1`) and no valid voltage |
| RC Input | `RC_CHANNELS` `chancount`, `Vehicle::rcChannels()`, `RC_ENABLE` | `Unsupported` when `chancount == 0` and no receiver telemetry |
| Flight Modes | `VEGAFirmwarePlugin::flightModes()` + `HEARTBEAT` base mode | `Unsupported` (`MAV_CMD_DO_SET_MODE_is_supported() == false`; reports `PreFlight`/`Armed`) |
| Motors / ESC | Firmware motor driver status / telemetry | `Unsupported` (no operational motor/ESC output implemented in firmware) |
| Safety / Arming | Firmware arming path + `MAV_SYS_STATUS_PREARM_CHECK` | `Unsupported` (no arming or pre-arm path implemented) |
| Mission / Tuning | `AUTOPILOT_VERSION.capabilities` (`MISSION_*` bits) & tuning support | `Unsupported` (not advertised or implemented in firmware) |

---

## 4. Scoped Branding & Vehicle Setup Architecture

### Visual Palette (`VEGATheme.qml` Singleton)

Applied strictly inside `src/AutoPilotPlugins/VEGA/` so QGC's global `QGCPalette` remains untouched for all non-VEGA vehicles:

- Background primary: `#090D14`
- Secondary surface: `#111925`
- Elevated surface: `#182333`
- Primary text: `#E8EEF7`
- Secondary text: `#91A0B5`
- Accent cyan: `#00C8E8`
- Success: `#36C98F`
- Warning: `#F2B84B`
- Error / Unsupported: `#F06464`

### 11-Section Setup Navigation (`VEGAVehicleConfigView.qml`)

Activated inside `src/Vehicle/VehicleSetup/VehicleConfigView.qml` exclusively when `_activeVehicle.vegaFirmware` is `true`. All 11 sections remain visible in the left navigation rail at all times:

1. **Summary** (`VEGASummaryPage.qml`) — Vehicle identity, live attitude/baro/CPU/battery telemetry, `HEARTBEAT`/`SYS_HLTH` health badge, and hardware/subsystem capability summary
2. **Frame** (`VEGAFramePage.qml`) — Confirmed `FRAME_CLASS` (`Quad (1)` fixed) and `FRAME_TYPE` (`Plus (0)` / `X (1)`) state, draft selection, `Apply Frame to RAM` / `Revert` / `Retry`, live `SERVO_OUTPUT_RAW` (`0` safe defaults), disabled unsupported motor test and flash-save controls, RAM-only notice
3. **Radio** (`VEGARadioPage.qml`) — Live `RC_CHANNELS` monitor (`chancount = 0`, `rssi = 255` unavailable), explicit UART2 secondary MAVLink endpoint clarity (`RC_UART=2`, `RC_BAUD=57600`, `RC_ENABLE=1`), and disabled unsupported RC calibration
4. **Flight Modes** (`VEGAFlightModesPage.qml`) — `HEARTBEAT` mode readback (`PreFlight`/`Armed`) & unsupported command notice
5. **Sensors** (`VEGASensorsPage.qml`) — Live IMU (`HIGHRES_IMU` / `SCALED_IMU`), barometer, GNSS, and `MAG_SUPPORTED = 0` status; disabled unsupported runtime calibration buttons (`MAV_CMD_PREFLIGHT_CALIBRATION`); boot-time calibration notes and inline RAM bias/filter/health parameter editors (`VEGAParamRowEditor`)
6. **Power** (`VEGAPowerPage.qml`) — Live `SYS_STATUS.voltage_battery` (with `BATTERY_STATUS` fallback), `PWR_RIP` ripple (`NAMED_VALUE_FLOAT`), firmware `power_mon` threshold view, read-only `ADC_POLL_MS`, and explicit `Unsupported` current/SoC/calibration state
7. **Motors** (`VEGAMotorsPage.qml`) — Actuator/ESC capability notice (motor test safely withheld)
8. **Safety** (`VEGASafetyPage.qml`) — Live `HEARTBEAT.system_status` and `sys_health` metrics (`SYS_HLTH`, `CPU_PCT`, `CPU_PEAK`, `RAM_PCT`, `STK_PEAK`, `TMP_BRD`, `LOOP_HZ`, task timings), bounded `STATUSTEXT` diagnostic log with Clear action, and disabled unsupported arming/failsafe/RTL controls
9. **Tuning** (`VEGATuningPage.qml`) — PID/filter tuning placeholder & parameter exposure state
10. **Parameters** (`VEGAParametersPage.qml`) — Full 105-parameter split browser/editor (`VEGAParameterController`), search & multi-axis filters (Category/Group, Type, Writable/Read-Only, State), discrete enum selector & signed `Int32` draft editor, validation, `Apply to RAM` / `Revert` / `Retry`, and permanent RAM-only storage warning
11. **Firmware** (`VEGAFirmwarePage.qml`) — Verified `ARIES020` / `0.2.0` identity, `MAV_AUTOPILOT_GENERIC`, advertised capabilities, XMODEM-CRC bootloader note
