# VEGA ARIES — Phase 3 Firmware Capability, Telemetry & Command Matrix

**Reference Firmware Repository (Strictly Read-Only)**: `C:\dev\vega-aries-firmware-nidar-2026`
**Firmware `HEAD` Commit**: `afaae987287a86a3068e990573388fc1c58900c7`
**Pre-Existing Local Firmware Workspace State**: `M Makefile`, `M app/main.c`, `M comms/mavlink_usb.{c,h}`, `M comms/sensor_compat.{c,h}`, `M feature_status.md`, `M tests/unit_tests.c`; `?? comms/frame_config.{c,h}` (unmodified by QGC work)
**Authoritative Verification Source**: Cross-verified directly against firmware source files (`app/main.c`, `comms/mavlink_usb.{c,h}`, `comms/sensor_compat.{c,h}`, `comms/frame_config.{c,h}`, `comms/sbus_rx.{c,h}`, `sbus/*`, `common/board.h`, `drivers/drv_adc.c`, `sensors/mag.c`, `health/power_mon.{c,h}`, `health/sys_health.{c,h}`).

> Historical snapshot for firmware commit `afaae987287a86a3068e990573388fc1c58900c7`. The current firmware
> catalog has 105 parameters; the QGC metadata, MockLink fixture, and tests are updated to that catalog in
> `VEGA_QGC_CLONE_VERIFICATION.md`.

---

## 1. Vehicle Identity & MAVLink Transport

| Attribute | Value / Behavior | Source |
| :--- | :--- | :--- |
| Board / SoC | VEGA ARIES v3.0 (`THEJAS32`, RV32IM) | `common/board.h:2,7-8` |
| System / Component ID | `MAV_SYS_ID = 1`, `MAV_COMP_ID_AUTOPILOT1 = 1` | `comms/mavlink_usb.c:52-53` |
| Autopilot / Vehicle Type | `MAV_AUTOPILOT_GENERIC` (`0`), `MAV_TYPE_QUADROTOR` (`2`) | `comms/mavlink_usb.c:131-132,506-507` |
| Firmware Version | `0.2.0` (`0x00020000`), `flight_custom_version = "ARIES020"` | `common/board.h:9`, `comms/mavlink_usb.c:975,986,990` |
| Primary USB MAVLink Port | UART0 @ `115200` baud | `common/board.h:18-19`, `app/main.c:314` |
| Secondary Telemetry Port | UART2 @ `57600` baud (`MAVLINK_RC_ENABLE = 1`, secondary MAVLink endpoint, **not** RC receiver input) | `common/board.h:28-30`, `app/main.c:318-330` |
| `AUTOPILOT_VERSION.capabilities` | `0x200A` (`MAVLINK2 \| COMMAND_INT \| PARAM_FLOAT`), `uid = 0` | `comms/mavlink_usb.c:137-139,982-985` |
| Storage Architecture | XMODEM-CRC RAM boot (`0x210000`); no SPI flash parameter persistence (`CAL_VOLATILE = 1`) | `Makefile:4-7`, `common/board.h:33-48`, `comms/sensor_compat.c:18` |

---

## 2. Emitted MAVLink Telemetry (TX)

| Message (ID) | Schedule / Slot | Emission Condition | Populated vs. Sentinel / Placeholder Fields | Source |
| :--- | :--- | :--- | :--- | :--- |
| `HEARTBEAT (0)` | Slot 0 / `1000 ms` (`1 Hz`) | Always | `type=2`, `autopilot=0`, `custom_mode=0`, `base_mode=0` (`SAFETY_ARMED=128` only if `armed`), `system_status`: `STANDBY (3)`, `ACTIVE (4)` if armed, `CRITICAL (5)` if `SYS_HEALTH_CRITICAL` | `comms/mavlink_usb.c:122,479-513` |
| `SYS_STATUS (1)` | Slot 1 / `500 ms` (`2 Hz`) | Always | `present`/`enabled`: `3D_GYRO \| 3D_ACCEL` (`imu_ok`), `ABSOLUTE_PRESSURE` (`baro_ok`), `GPS` (`gnss_detected`); `health`: `imu_sample_valid`, `baro_valid`, `gnss_active`; `load = cpu.util_permille`; `voltage_battery = voltage_mv` if `battery_voltage_valid` (`>= 500 mV`) else `UINT16_MAX`; `current_battery = -1`; `battery_remaining = 255`; `drop_rate_comm`/`errors_comm` from `tx_drops`/`tx_frames` | `comms/mavlink_usb.c:123,515-574` |
| `SYSTEM_TIME (2)` | Slot 3 / `1000 ms` (`1 Hz`) | Always | `time_unix_usec = gnss_unix_usec` (`0` in `app/main.c`), `time_boot_ms = uptime_ms` | `comms/mavlink_usb.c:124,576-584` |
| `ATTITUDE (30)` | Unslotted (`slot_for_msg(30) == 0` -> `MAVLINK_SCHED_DEFAULT`) | `attitude_valid` | `roll/pitch/yaw` (rad from 6-DOF Mahony), `rollspeed/pitchspeed/yawspeed` (rad/s); runs every `mavlink_endpoint_step()` tick unless interval set | `comms/mavlink_usb.c:328-372,586-600,1471-1474` |
| `GPS_RAW_INT (24)` | Slot 2 (shared) / `200 ms` (`5 Hz`) | Always | `fix_type`: `0` (`NO_GPS`) if `!gnss_detected`, `1` (`NO_FIX`), `2` (`2D`), `3` (`3D`); `sats = 255` if `!gnss_detected`; `lat/lon/alt = 0` and `hdop/vel/cog = UINT16_MAX` if `!gnss_fix_valid`; `epv = UINT16_MAX` always | `comms/mavlink_usb.c:126,779-803`, `app/main.c:540-567` |
| `GLOBAL_POSITION_INT (33)` | Slot 2 (shared) / `200 ms` (`5 Hz`) | Always | `lat/lon = 0` if `!gnss_fix_valid`; `alt = gnss_fix_valid ? alt_msl_mm : relative_alt_mm`; `relative_alt = relative_alt_mm` (baro AGL); `vx/vy/vz = 0` always; `hdg = UINT16_MAX` if invalid | `comms/mavlink_usb.c:126,805-823` |
| `HIGHRES_IMU (105)` | Slot 4 / `200 ms` (`5 Hz`) | `imu_sample_valid \|\| baro_valid` | `xacc/yacc/zacc` (`m/s^2`), `xgyro/ygyro/zgyro` (`rad/s`, `0x003F`) when `imu_sample_valid`; `abs_pressure` (`hPa`), `pressure_alt` (`m`, `0x0A00`) when `baro_valid`; `temperature` (`0x1000`) from `board_temp` or `baro`; mag & `diff_pressure` = `0` | `comms/mavlink_usb.c:127,602-641` |
| `NAMED_VALUE_FLOAT (251)` | Slot 5 / `125 ms` (`8 Hz` round-robin over `30` metrics) | `health_valid` | `CPU_PCT`, `CPU_PEAK`, `RAM_PCT`, `STK_PEAK`, `TMP_BRD` (or `PWR_RIP` when `!board_temp_valid`), `LOOP_HZ`, `TASK_MAX`, `SYS_HLTH` (`0=NORMAL, 1=WARNING, 2=CRITICAL`), `RX_ISR`, `RX_HW`, `RX_ERR`, `RX_OVF`, `RX_PBYTES`, `RX_PGOOD`, `RX_PBAD`, `RX_PRESET`, `RX_STATE`, `RX_PIDX`, `RX_B0..RX_B7`, `T_IMU`, `T_BARO`, `T_MAVRX`, `T_MAVTX` | `comms/mavlink_usb.c:128,157,643-777` |
| `SCALED_IMU (26)` & `RAW_IMU (27)` | Slot 6 (shared) / `200 ms` (`5 Hz`) | `imu_sample_valid` | Converted `accel_mg` & `gyro_mrad_s` (`RAW_IMU` reports scaled values, not raw ADC counts); mag = `0`; `SCALED_IMU` byte 20 = `0xFF` | `comms/mavlink_usb.c:302,832-869,1546-1555` |
| `RC_CHANNELS (65)` & `RC_CHANNELS_RAW (35)` | Slot 7 (shared) / `100 ms` (`10 Hz`) | Always | `chancount = 0`, all channels `UINT16_MAX`, `rssi = 255` (`rc_chancount` never populated in `app/main.c`) | `comms/mavlink_usb.c:303,871-899,1558-1567` |
| `SERVO_OUTPUT_RAW (36)` | Slot 7 (shared) / `100 ms` (`10 Hz`) | Always | `servo1..8_raw = 0`, `port = 0` (no actuator path wired) | `comms/mavlink_usb.c:901-912,1569-1570` |
| `PARAM_VALUE (22)` | On-demand (max `2`/step on list) | `PARAM_REQUEST_*` / `PARAM_SET` | `param_count = 52`, `param_index = 0..51`, `param_type = 6` (`MAV_PARAM_TYPE_INT32`), IEEE 754 float-encoded integer payload (`put_f32((float)param->value)`) | `comms/mavlink_usb.c:1057-1070,1480-1491` |
| `AUTOPILOT_VERSION (148)` | On-demand | `REQUEST_MESSAGE (148)` or `CMD (520)` | `60 B` base payload (`ARIES020`, `0.2.0`, `caps = 0x200A`, `uid = 0`) | `comms/mavlink_usb.c:275,972-993` |
| `STATUSTEXT (253)` | Event / `diag_log` drain | Boot, param ops, `diag_log` (when `tx_count <= 512`) | `"ARIES 0.2.0 MAVLink ready"`, RAM-only param accept/reject notices, `sys_health` transitions | `app/main.c:316,614`, `comms/mavlink_usb.c:914-943,1154-1171` |
| `MISSION_COUNT (44)` | On-demand | `MISSION_REQUEST_LIST` | `count = 0`, `mission_type = 0` | `comms/mavlink_usb.c:945-955` |
| `COMMAND_ACK (77)` | On-demand | `COMMAND_LONG` / `COMMAND_INT` | `command`, `result`, `target_system`, `target_component` | `comms/mavlink_usb.c:957-970` |
| **Not Emitted** | — | — | `VFR_HUD (74)` and `BATTERY_STATUS (147)` have ID/CRC macros (`mavlink_usb.c:73,79,110,113`) but are never sent; `SCALED_PRESSURE (29)` absent | `comms/mavlink_usb.c:995-1049` |

---

## 3. Handled RX Messages & `MAV_CMD_*` Responses

### 3A. Incoming MAVLink Messages (`comms/mavlink_usb.c:231-244,1275-1310`)

- **Handled**: `PARAM_REQUEST_READ (20)`, `PARAM_REQUEST_LIST (21)`, `PARAM_SET (23)`, `MISSION_REQUEST_LIST (43)`, `COMMAND_INT (75)`, `COMMAND_LONG (76)`.
- **Ignored (CRC lookup returns `0` -> `-1`)**: `SET_MODE (11)`, `MANUAL_CONTROL (69)`, `RC_CHANNELS_OVERRIDE (70)`, all other `MISSION_*`, `TIMESYNC`, `PING`.

### 3B. `MAV_CMD_*` Handlers (`comms/mavlink_usb.c:1174-1273`)

| Command (ID) | `MAV_RESULT` Returned | Notes / Source |
| :--- | :--- | :--- |
| `MAV_CMD_REQUEST_MESSAGE (512)` | `ACCEPTED (0)` / `TEMPORARILY_REJECTED (1)` / `UNSUPPORTED (3)` | Sends `{0,1,2,24,26,27,30,33,35,36,65,105,148}`; `TEMPORARILY_REJECTED` if IMU/att/baro invalid; `UNSUPPORTED` for `147`, `74`, `29`, `410`, etc. (`mavlink_usb.c:995-1049,1184-1194`) |
| `MAV_CMD_SET_MESSAGE_INTERVAL (511)` | `ACCEPTED (0)` / `UNSUPPORTED (3)` | `ACCEPTED` for slotted IDs `{0,1,2,24,26,27,33,35,36,65,105,251}`; `UNSUPPORTED` for `ATTITUDE (30)` and unslotted IDs (`mavlink_usb.c:328-347,1195-1203`) |
| `MAV_CMD_REQUEST_AUTOPILOT_CAPABILITIES (520)` | `ACCEPTED (0)` (`p1 == 0 \|\| 1`) / `UNSUPPORTED (3)` | Emits `AUTOPILOT_VERSION (148)` (`mavlink_usb.c:1204-1210`) |
| `MAV_CMD_COMPONENT_ARM_DISARM (400)` | **`DENIED (2)`** | No actuator/output path wired (`mavlink_usb.c:1214-1216`) |
| `MAV_CMD_DO_SET_MODE (176)` | **`UNSUPPORTED (3)`** | No mode manager (`mavlink_usb.c:1217-1219`) |
| `MAV_CMD_DO_SET_HOME (179)` | **`UNSUPPORTED (3)`** | No home/position manager (`mavlink_usb.c:1220-1222`) |
| `MAV_CMD_PREFLIGHT_REBOOT_SHUTDOWN (246)` | **`UNSUPPORTED (3)`** | RAM-XMODEM workflow (`mavlink_usb.c:1223-1225`) |
| `MAV_CMD_CONTROL_HIGH_LATENCY (2600)` | **`UNSUPPORTED (3)`** | No high-latency link (`mavlink_usb.c:1211-1213`) |
| All Other (`PREFLIGHT_CALIBRATION (241)`, `PREFLIGHT_STORAGE (245)`, `DO_MOTOR_TEST (209)`, `DO_SET_SERVO (183)`, `NAV_RETURN_TO_LAUNCH (20)`, etc.) | **`UNSUPPORTED (3)`** | `default` branch (`mavlink_usb.c:1226-1228,1268-1272`) |

---

## 4. Module-by-Module Capability Matrix (Phase 3 Targets)

| Phase 3 Module | Real Firmware Support (Implemented & Verifiable) | Absent / Unsupported (Must Never Be Fabricated) |
| :--- | :--- | :--- |
| **3.1 Summary** | `HEARTBEAT` (`MAV_TYPE_QUADROTOR`, `MAV_AUTOPILOT_GENERIC`, `PreFlight`/disarmed, `system_status` `STANDBY`/`ACTIVE`/`CRITICAL`), `AUTOPILOT_VERSION` (`0.2.0`, `ARIES020`), `SYS_STATUS` sensor health & voltage, `FRAME_CLASS`/`FRAME_TYPE`, `ATTITUDE`, `NAMED_VALUE_FLOAT` (`SYS_HLTH`, `CPU_PCT`, `LOOP_HZ`). | Operational flight readiness, armed flight, flight modes, RC channels, motor output, flash persistence. |
| **3.2 Frame** | `FRAME_CLASS` (`1 = Quad` only, `[1..1]`) and `FRAME_TYPE` (`0 = Plus`, `1 = X`, `[0..1]`, default `1`) in RAM (`comms/frame_config.{c,h}`, `comms/sensor_compat.c:59-64`). Invalid values rejected with `STATUSTEXT` and current value echoed (`mavlink_usb.c:1118-1171`). | Hexa/Octa/non-Quad frames, operational motor mixer/PWM (`frame_config_operational_support()` returns `0` at `frame_config.c:92-96`; `drivers/drv_pwm.c` linked in `Makefile:40` but unused by `app/main.c`), motor test, non-volatile save. |
| **3.3 Sensors & Calibration** | **IMU**: MPU6050 (`0x68`, I2C1, `50 Hz`, `100 ms` error backoff, `imu_filter` `warmup=4`/`bad_max=3`, 6-DOF Mahony attitude, `app/main.c:41-42,404-467`). **Baro**: BMP180 (`0x77`, I2C1, async `~20 Hz`, `baro_filter` `warmup=4`/`bad_max=3`, `app/main.c:474-508`). **GNSS**: uBlox NMEA on UART1 @ `9600`, `5 s` `GNSS_ACTIVE_TIMEOUT_MS` (`app/main.c:46,515-569`). **Boot-only calibration**: `run_imu_calibration` (`50` samples) & `run_baro_calibration` (`10` samples) at boot (`app/main.c:65-142`), plus live RAM bias/filter params (`0..28`, `app/main.c:145-229,354-366`). | **Magnetometer**: `sensors/mag.c:4-19` stub (`mag_is_supported() = 0`, `MAG_SUPPORTED = 0`). **Runtime calibration**: `MAV_CMD_PREFLIGHT_CALIBRATION (241)` returns `UNSUPPORTED`; `sensor_compat_operation_request()` returns `SENSOR_COMPAT_NOT_FOUND` (`sensor_compat.c:282-292`). Flash calibration save (`CAL_VOLATILE = 1`). |
| **3.4 Power & Battery** | `adc_read(0)` @ `20 Hz` (`ADC_POLL_MS = 50`, `4.0x` divider on `3.3 V` 12-bit ADC -> `13200 mV` FS; `battery_voltage_valid = (mv >= 500)`, `app/main.c:574-594`). Voltage reported in `SYS_STATUS.voltage_battery` (`UINT16_MAX` if invalid, `mavlink_usb.c:565`). `power_mon` (`power_mon.c:5-17`, `power_mon.h:22-51`) monitors `warn_low=10500`, `crit_low=9900`, `warn_high=12750`, `crit_high=13050`, `max_step_dv=400`, `max_ripple=600 mV` -> `SYS_REASON_PWR_*` + `PWR_RIP` NVF (when `!board_temp_valid`, `mavlink_usb.c:681-686`). | Current sensing (`current_supported = 0`, `SYS_STATUS.current_battery = -1`), battery percentage/SoC (`SYS_STATUS.battery_remaining = 255`), `BATTERY_STATUS (147)` message (never emitted), configurable battery parameters (`0` power params in `sensor_compat.c`). |
| **3.5 Radio / RC** | `MAVLINK_RC_ENABLE = 1` opens UART2 @ `57600` as a secondary **MAVLink telemetry endpoint** (`board.h:28-30`, `app/main.c:318-330`); `RC_UART = 2`, `RC_BAUD = 57600`, `RC_ENABLE = 1` are read-only (`sensor_compat.c:43-45`). | Live RC receiver input (`comms/sbus_rx.c` compiled in `Makefile:44` but unused by `app/main.c`; `sbus/sbus_config.h:7-13` has `SBUS_HARDWARE_ENABLED = 0` & standalone UART2 conflict), CRSF/PPM/IBUS, `RC_CHANNELS_OVERRIDE (70)`, `MANUAL_CONTROL (69)`, RC channel values or RSSI (`RC_CHANNELS` emits `chancount = 0`, `UINT16_MAX`, `rssi = 255`). |
| **3.6 Safety** | `sys_health` (`health/sys_health.c:58-215`) classifies `NORMAL`/`WARNING`/`CRITICAL` across CPU, temperature, RAM/stack canary, task deadlines, power, and IMU fault (`SYS_REASON_SENSOR_FAULT`), logs transitions via `diag_log` -> `STATUSTEXT`, and sets `HEARTBEAT.system_status = MAV_STATE_CRITICAL`. | Arming state machine (`COMPONENT_ARM_DISARM` -> `DENIED`), pre-arm checks, RC-loss failsafe, battery failsafe action, geofence, RTL (`UNSUPPORTED`), flight termination, safety parameters, PWM/motor outputs (`SERVO_OUTPUT_RAW = 0`). |

---

## 5. Complete 52-Parameter Catalog (`comms/sensor_compat.c:8-64`)

All `52` parameters use `MAV_PARAM_TYPE_INT32` (`6`), IEEE 754 float wire encoding (`put_f32((float)param->value)` / `get_f32()`), and volatile RAM-only storage (`CAL_VOLATILE = 1`). Equal-range entries (`min == max`) are read-only (`sensor_compat.c:181-183`) except `FRAME_CLASS` (`[1..1]`), which validates `Quad (1)` explicitly.

- **0..5 (Writable IMU Supplemental Bias)**: `GYRO_BIAS_{X,Y,Z}_MDPS` (`0`, `[-250000..250000]`), `ACCEL_BIAS_{X,Y,Z}_MG` (`0`, `[-2000..2000]`).
- **6 (Writable Baro Reference)**: `BARO_BASE_PA` (`101325`, `[30000..120000]`).
- **7..9 (Read-Only Schema/Flags)**: `CAL_SCHEMA = 1`, `MAG_SUPPORTED = 0`, `CAL_VOLATILE = 1`.
- **10..20 (Writable IMU Filter/Health)**: `IMU_ACC_ALPHA` (`8192`, `[1..32768]`), `IMU_GYR_ALPHA` (`16384`, `[1..32768]`), `IMU_TMP_ALPHA` (`4096`, `[1..32768]`), `IMU_ACC_MEDIAN` (`0`, `[0..1]`), `IMU_GYR_MEDIAN` (`0`, `[0..1]`), `IMU_ACC_MAX_MG` (`4000`, `[500..8000]`), `IMU_GYR_MAX_MDPS` (`300000`, `[1000..500000]`), `IMU_ACC_MAX_STEP` (`0`, `[0..4000]`), `IMU_GYR_MAX_STEP` (`0`, `[0..300000]`), `IMU_WARMUP` (`4`, `[1..64]`), `IMU_BAD_MAX` (`3`, `[1..20]`).
- **21..28 (Writable Baro Filter/Health)**: `BARO_P_ALPHA` (`6554`, `[1..32768]`), `BARO_T_ALPHA` (`4096`, `[1..32768]`), `BARO_P_MEDIAN` (`1`, `[0..1]`), `BARO_MIN_PA` (`30000`, `[30000..120000]`, must be `< BARO_MAX_PA`), `BARO_MAX_PA` (`120000`, `[30000..120000]`, must be `> BARO_MIN_PA`), `BARO_MAX_STEP_PA` (`0`, `[0..120000]`), `BARO_WARMUP` (`4`, `[1..64]`), `BARO_BAD_MAX` (`3`, `[1..20]`).
- **29..49 (Read-Only Board/Scheduling Constants)**: `SYS_CLK_HZ` (`100000000`), `PERIPH_CLK_HZ` (`100000000`), `CONSOLE_BAUD` (`115200`), `MAVLINK_UART` (`0`), `MAVLINK_BAUD` (`115200`), `RC_UART` (`2`), `RC_BAUD` (`57600`), `RC_ENABLE` (`1`), `GNSS_UART` (`1`), `GNSS_BAUD` (`9600`), `I2C_BUS` (`1`), `I2C_HZ` (`100000`), `LED_GPIO` (`22`), `LOOP_PERIOD_US` (`5000`), `LED_BLINK_MS` (`500`), `BARO_POLL_MS` (`50`), `ADC_POLL_MS` (`50`), `HEALTH_POLL_MS` (`50`), `IMU_CAL_SAMPLES` (`50`), `BARO_CAL_SAMPLES` (`10`), `GNSS_POLL_BYTES` (`256`).
- **50..51 (Writable Frame Metadata)**: `FRAME_CLASS` (`1`, `[1..1]`, `1=Quad`), `FRAME_TYPE` (`1`, `[0..1]`, `0=Plus`, `1=X`).
