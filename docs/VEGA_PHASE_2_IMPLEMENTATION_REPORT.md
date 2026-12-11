# VEGA ARIES — QGroundControl Phase 2 Implementation Report

> **Historical snapshot (superseded):** describes the 52-parameter catalog at the time of writing. Current firmware and QGC expose 105 parameters; see ../VEGA_QGC_CLONE_VERIFICATION.md.

**Date**: 2026-12-08
**Status**: **COMPLETE — Verified Build, Unit/UI Tests, Regressions, Boot Check, and Independent Audit Passed**
**Swarm Verification References**: Builder `#12`, `#15`, `#18`; Independent Auditor `#16`

---

## 1. Environment & Git State

- **QGroundControl Repository**: `C:\dev\qgc\qgroundcontrol-vega`
  - **Branch**: `master`
  - **Base Commit (`HEAD`)**: `2f9ad436085d4874adbd391259c110fc16aa6cbf` (`fix(GeoMap): show both sides of the antimeridian`)
  - **Modified Tracked Files (`19`)**:
    - `src/CMakeLists.txt`
    - `src/AutoPilotPlugins/CMakeLists.txt`
    - `src/Comms/MockLink/CMakeLists.txt`, `MockConfiguration.h`, `MockConfiguration.cc`, `MockLink.h`, `MockLink.cc`
    - `src/FirmwarePlugin/CMakeLists.txt`, `FirmwarePluginFactory.h`, `FirmwarePluginManager.h`, `FirmwarePluginManager.cc`
    - `src/Vehicle/Vehicle.h`, `Vehicle.cc`, `VehicleReadiness.cc`, `InitialConnectStateMachine.cc`, `ComponentInformation/RequestMetaDataTypeStateMachine.cc`, `VehicleSetup/VehicleConfigView.qml`
    - `test/AutoPilotPlugins/CMakeLists.txt`, `test/QmlUITests/CMakeLists.txt`
  - **New Untracked Source/Test Files (`42` git-tracked candidates)**:
    - `src/FirmwarePlugin/VEGA/` (`8` files): `CMakeLists.txt`, `VEGAFirmwarePlugin.{h,cc}`, `VEGAFirmwarePluginFactory.{h,cc}`, `VEGAParameterMetaData.{h,cc}`, `VEGAParameterFactMetaData.json`
    - `src/AutoPilotPlugins/VEGA/` (`28` files): `CMakeLists.txt`, `VEGAAutoPilotPlugin.{h,cc}`, `VEGACapabilityModel.{h,cc}`, `VEGAParameterController.{h,cc}`, `VEGAVehicleComponent.{h,cc}`, `VEGATheme.qml`, `VEGACard.qml`, `VEGAKeyValueRow.qml`, `VEGAPageHeader.qml`, `VEGAPageShell.qml`, `VEGAPhaseNoticeBanner.qml`, `VEGAStatusBadge.qml`, `VEGAVehicleConfigView.qml`, and all 11 dedicated setup pages (`VEGASummaryPage.qml`, `VEGAFramePage.qml`, `VEGARadioPage.qml`, `VEGAFlightModesPage.qml`, `VEGASensorsPage.qml`, `VEGAPowerPage.qml`, `VEGAMotorsPage.qml`, `VEGASafetyPage.qml`, `VEGATuningPage.qml`, `VEGAParametersPage.qml`, `VEGAFirmwarePage.qml`)
    - `src/Comms/MockLink/VegaMockLink.params` (`1` file)
    - `test/AutoPilotPlugins/VEGA/` (`3` files): `CMakeLists.txt`, `VEGAPluginTest.{h,cc}`
    - `test/QmlUITests/` (`2` files): `VEGAVehicleConfigUITest.{h,cc}`
- **Reference Firmware Repository (Strictly Read-Only)**: `C:\dev\vega-aries-firmware-nidar-2026`
  - Untouched by QGC work; `git status --short` unchanged with its pre-existing local firmware workspace state (`M Makefile`, `app/main.c`, `comms/mavlink_usb.{c,h}`, `comms/sensor_compat.{c,h}`, `feature_status.md`, `tests/unit_tests.c`; `?? comms/frame_config.{c,h}`).
- **Build Environment & Preset**:
  - Preset: `Windows-debug` (`Ninja`, `QGC_ENABLE_WERROR=ON`, `QGC_BUILD_TESTING=ON`, `QGC_DEBUG_QML=ON`, `QGC_ENABLE_GST_VIDEOSTREAMING=ON`)
  - Toolchain: Visual Studio Community 2026 / MSVC (`cl.exe` x64), Qt `6.12.0` (`C:\Qt\6.12.0\msvc2022_64`), CMake `4.4.2`, GStreamer `1.28.9` (`.cache\CPM\gstreamer-win-x86_64-1.28.9\install`)
  - Free space on `C:`: `33.9 GiB` reported at build (`#12`) / `33.77 GiB` verified at doc generation (above the `15 GiB` minimum gate).

---

## 2. Phase 1 Source Integrity Verification

Independent audit (`#16`) verified all Phase 1 source integrity repairs remain intact:

- `src/AutoPilotPlugins/VEGA/VEGAVehicleConfigView.qml`: uses `/qmlimages/MotorComponentIcon.svg` for the `motors` navigation entry and retains `objectName: "vegaConfig_navFlickable"`.
- `src/AutoPilotPlugins/VEGA/VEGAVehicleComponent.cc`: uses `/qmlimages/MotorComponentIcon.svg` for `Section::Motors`.
- `src/AutoPilotPlugins/VEGA/VEGAFramePage.qml`: uses `/qmlimages/Airframe/QuadRotorPlus.svg` (`Plus (0)`) and `/qmlimages/Airframe/QuadRotorX.svg` (`X (1)`).

---

## 3. 52-Parameter Firmware Audit

Audited against `C:\dev\vega-aries-firmware-nidar-2026` (`comms/sensor_compat.c`, `comms/mavlink_usb.c`, `comms/frame_config.h`, `comms/frame_config.c`, `common/board.h`, `sensors/sensor_filter.h`):

- **Exact 52 `Int32` Catalog (`0..51`)**: `VEGAParameterFactMetaData.json`, `VegaMockLink.params`, and `kFirmwareParamTruth` in `test/AutoPilotPlugins/VEGA/VEGAPluginTest.cc` match the firmware `param_defaults[SENSOR_COMPAT_PARAM_COUNT]` table 1-for-1 in index order, names, defaults, min/max bounds, and read-only semantics (`24` read-only, `28` writable):
  - **IMU Calibration (`0..5`)**: `GYRO_BIAS_{X,Y,Z}_MDPS` (`0`, `[-250000, 250000]`), `ACCEL_BIAS_{X,Y,Z}_MG` (`0`, `[-2000, 2000]`).
  - **Barometer Base (`6`)**: `BARO_BASE_PA` (`101325`, `[30000, 120000]`).
  - **Calibration Metadata (`7..9`, read-only)**: `CAL_SCHEMA` (`1`), `MAG_SUPPORTED` (`0`), `CAL_VOLATILE` (`1`).
  - **IMU Filter (`10..20`)**: `IMU_ACC_ALPHA` (`8192`, `[1, 32768]`), `IMU_GYR_ALPHA` (`16384`, `[1, 32768]`), `IMU_TMP_ALPHA` (`4096`, `[1, 32768]`), `IMU_ACC_MEDIAN` (`0`, `[0, 1]`), `IMU_GYR_MEDIAN` (`0`, `[0, 1]`), `IMU_ACC_MAX_MG` (`4000`, `[500, 8000]`), `IMU_GYR_MAX_MDPS` (`300000`, `[1000, 500000]`), `IMU_ACC_MAX_STEP` (`0`, `[0, 4000]`), `IMU_GYR_MAX_STEP` (`0`, `[0, 300000]`), `IMU_WARMUP` (`4`, `[1, 64]` matching `FILTER_MAX_WARMUP_SAMPLES = 64U`), `IMU_BAD_MAX` (`3`, `[1, 20]`).
  - **Barometer Filter (`21..28`)**: `BARO_P_ALPHA` (`6554`, `[1, 32768]`), `BARO_T_ALPHA` (`4096`, `[1, 32768]`), `BARO_P_MEDIAN` (`1`, `[0, 1]`), `BARO_MIN_PA` (`30000`, `[30000, 120000]`), `BARO_MAX_PA` (`120000`, `[30000, 120000]`), `BARO_MAX_STEP_PA` (`0`, `[0, 120000]`), `BARO_WARMUP` (`4`, `[1, 64]`), `BARO_BAD_MAX` (`3`, `[1, 20]`).
  - **Board Hardware & Scheduling Constants (`29..49`, read-only)**: `SYS_CLK_HZ` (`100000000`), `PERIPH_CLK_HZ` (`100000000`), `CONSOLE_BAUD` (`115200`), `MAVLINK_UART` (`0`), `MAVLINK_BAUD` (`115200`), `RC_UART` (`2`), `RC_BAUD` (`57600`), `RC_ENABLE` (`1`), `GNSS_UART` (`1`), `GNSS_BAUD` (`9600`), `I2C_BUS` (`1`), `I2C_HZ` (`100000`), `LED_GPIO` (`22`), `LOOP_PERIOD_US` (`5000`), `LED_BLINK_MS` (`500`), `BARO_POLL_MS` (`50`), `ADC_POLL_MS` (`50`), `HEALTH_POLL_MS` (`50`), `IMU_CAL_SAMPLES` (`50`), `BARO_CAL_SAMPLES` (`10`), `GNSS_POLL_BYTES` (`256`).
  - **Frame Metadata (`50..51`)**: `FRAME_CLASS` (default `1`, `[1, 1]`, writable exception permitting only `Quad (1)`), `FRAME_TYPE` (default `1`, `[0, 1]`, `Plus (0)` / `X (1)`).
- **Read-Only & Cross-Parameter Rules**:
  - `VEGAParameterMetaData::_postProcessMetaData()` and `VEGAParameterController::_loadMetadataCatalog()` mark equal-range parameters (`min == max`) read-only except `FRAME_CLASS`.
  - Both `VEGAParameterController::_validateDraft()` and `MockLink::_validateVegaParamSet()` enforce `BARO_MIN_PA < BARO_MAX_PA`, `FRAME_CLASS == 1`, `FRAME_TYPE in {0, 1}`, and reject writes to read-only parameters before transmission (or on `MockLink` receipt).
  - Audit `#13` detected a JSON key mismatch in `VEGAParameterController::_loadMetadataCatalog()` (`"enumValues"` instead of `"values"` used in `VEGAParameterFactMetaData.json`). Fixed in `#14`/`#15` to read `"values"` (with `"enumValues"` fallback) and verified via unit + UI tests.

---

## 4. MAVLink Float-Encoded Int32 Wire Codec

In `C:\dev\vega-aries-firmware-nidar-2026\comms\mavlink_usb.c`, VEGA ARIES transmits `MAV_PARAM_TYPE_INT32` parameters using IEEE 754 float value encoding (`put_f32(&p[0], (float)param->value)` in `send_param_value()` and `get_f32(payload)` in `handle_param_set()`), whereas QGC's `ParameterManager` uses byte-wise `mavlink_param_union_t` (`param_int32` overlaid on `param_float`).

To bridge this without altering QGC's global `ParameterManager` or any non-VEGA vehicles:

- **Scoped Hooks on `VEGAFirmwarePlugin`** (`src/FirmwarePlugin/VEGA/VEGAFirmwarePlugin.{h,cc}`):
  - `adjustIncomingMavlinkMessage(Vehicle*, mavlink_message_t*)` delegates `MAVLINK_MSG_ID_PARAM_VALUE` for the vehicle's default component to `convertIncomingParamValueMessage()`.
  - `convertIncomingParamValueMessage()` decodes `MAV_PARAM_TYPE_INT32` messages via `decodeVegaFloatEncodedInt32()` (rejecting `NaN`, `+/-Inf`, non-integral fractions, or values outside `[-2147483648.0f, 2147483648.0f)`), packs the `qint32` bit pattern into `mavlink_param_union_t.param_int32`, and re-encodes using stack-local `mavlink_msg_param_value_encode_status()` (preserving sequence number and MAVLink 1/2 framing without touching shared channel state).
  - `adjustOutgoingMavlinkMessageThreadSafe(Vehicle*, LinkInterface*, mavlink_message_t*)` protects `convertOutgoingParamSetMessage()` with `_adjustOutgoingMavlinkMutex`, extracting `mavlink_param_union_t.param_int32` from outgoing `MAVLINK_MSG_ID_PARAM_SET` (`MAV_PARAM_TYPE_INT32`), converting via `encodeVegaInt32AsFloat()`, and repacking on the link's MAVLink channel.
- **Isolation**: `VEGAFirmwarePluginFactory` attaches `VEGAFirmwarePlugin` exclusively when `VEGAFirmwarePlugin::isVegaAriesVehicle()` confirms a live `MAV_AUTOPILOT_GENERIC` + `MAV_TYPE_QUADROTOR` vehicle with `^ARIES[0-9]{3}$` `flight_custom_version`. Generic MAVLink, PX4, and ArduPilot vehicles never execute VEGA's wire codec.

---

## 5. VEGA MockLink Enhancements & Fault Modes

`src/Comms/MockLink/MockConfiguration.{h,cc}`, `src/Comms/MockLink/MockLink.{h,cc}`, and `src/Comms/MockLink/VegaMockLink.params` implement faithful Phase 2 firmware emulation:

- **Wire Encoding Parity**: `MockLink::_floatUnionForParam()` encodes `MAV_PARAM_TYPE_INT32` as `static_cast<float>(paramVar.toInt())` when `_vegaAries` is active, and `MockLink::_handleParamSet()` decodes incoming `PARAM_SET` values via `VEGAFirmwarePlugin::decodeVegaFloatEncodedInt32()`.
- **Firmware Validation & Rejection Behavior**: `MockLink::_loadVegaParamBounds()` loads bounds from `:/FirmwarePlugin/VEGA/VEGAParameterFactMetaData.json`. On invalid `PARAM_SET`, `MockLink::_validateVegaParamSet()` rejects the write, **echoes the active unchanged `PARAM_VALUE`**, and emits `STATUSTEXT` matching `mavlink_usb.c` (`"Frame class rejected: only Quad (1) supported"`, `"Frame type rejected: use Plus (0) or X (1)"`, or `"Sensor parameter update rejected"`). On accepted writes, it emits the updated `PARAM_VALUE` and `MAV_SEVERITY_NOTICE` `STATUSTEXT` (`"Frame config applied in RAM; not saved; no motors"` or `"Sensor parameter applied in RAM; not saved"`).
- **Honest Capability & Command Boundaries**: Suppresses fake battery, ESC, RC channel (`chancount = 0`), and GNSS telemetry; returns `MAV_RESULT_UNSUPPORTED` for `MAV_CMD_PREFLIGHT_STORAGE` and `MAV_CMD_PREFLIGHT_REBOOT_SHUTDOWN`.
- **Phase 2 Fault & Lifecycle Simulation Helpers** (`MockLink.h`):
  - `simulateVegaReboot()` (resets all 52 parameters to `VegaMockLink.params` defaults and emits reboot `STATUSTEXT`)
  - `setVegaOutOfOrderParamStream(bool)` and `setVegaDuplicateParamStreamIndex(int)` (for `PARAM_REQUEST_LIST` ordering/duplicate resilience)
  - `setVegaParamSetDelayedAckMs(int)`, `setVegaParamSetDuplicateAck(bool)`, `setVegaParamSetWrongTypeAck(bool)`
  - `emitVegaSyntheticParamValue(const QString&, qint32, MAV_PARAM_TYPE)` (late/unsolicited `PARAM_VALUE` injection)
  - `FailMissingParamOnAllRequests` (skips `BARO_POLL_MS` for VEGA) and `FailParamNoResponseToRequestList` / `FailParamSetNoAck` support.

---

## 6. Parameter State Model & Controller (`VEGAParameterController`)

Implemented in `src/AutoPilotPlugins/VEGA/VEGAParameterController.{h,cc}` and exposed via `VEGAAutoPilotPlugin::parameterController`:

- **Confirmed vs. Draft Separation**: Each `VEGAParameterEntry` keeps `confirmedValue` (updated only from confirmed MAVLink `PARAM_VALUE` / `ParameterManager::_paramSetSuccess` / `Fact::vehicleUpdated`) separate from `draftText`, `dirty`, and `draftValid`. Fact setters are invoked only on explicit `applyParameter()` / `retryWrite()`, and failed/rejected/disconnected writes restore the underlying `Fact` via `containerSetRawValue()` without clobbering the user's draft or fabricating a confirmed value.
- **Read Lifecycle (`ReadState`)**: `NotLoaded`, `Loading`, `Loaded`, `PartialMissing`, `FailedTimeout`, `Disconnected`, tracking `loadedCount`, `missingCount`, `missingParameterNames`, `readProgress`, and `refreshParameters()`.
- **Write Lifecycle (`WriteState`)**: `Loaded`, `ModifiedLocally`, `WritePending`, `WriteConfirmed`, `WriteRejected`, `WriteTimedOut`, `ConnectionLost`.
- **Guards & Classification**:
  - Blocks concurrent writes (`_writeInProgress || paramMgr->pendingWrites()`).
  - Validates signed `Int32` syntax, range `[min, max]`, `FRAME_CLASS == 1`, `FRAME_TYPE in {0, 1}`, `BARO_MIN_PA < BARO_MAX_PA`, and float32 exact representability before sending `PARAM_SET`.
  - Listens to `Vehicle::mavlinkMessageReceived` (`PARAM_VALUE`, `PARAM_ERROR`, `STATUSTEXT`) and `VehicleLinkManager` signals to classify mismatched-value rejections, wrong-type ACKs, timeouts, late ACKs, and mid-write disconnects cleanly.
  - Emits mandatory post-write notice: `"Parameter updated in firmware RAM. This change will not survive a reboot."`
- **Filterable List Model (`VEGAParameterListModel`)**: Supports real-time search across name, short/long description, and group, plus filters for Category/Group (`availableCategories`), Type (`availableTypes`), Editability (`All`, `Writable`, `Read-Only`), and State (`All`, `Modified`, `Pending / Failed`, `Missing`).

---

## 7. Parameter Browser UI (`VEGAParametersPage.qml`)

Implemented in `src/AutoPilotPlugins/VEGA/VEGAParametersPage.qml` (`objectName: "vegaParams_root"`):

- **Header & Status**: Displays read state badge (`vegaParams_readStateBadge`), read status summary (`vegaParams_readStatusLabel`), and `Refresh` / `Retry Read` button (`vegaParams_refreshButton`).
- **Permanent RAM-Only Warning & Dynamic Operation Banner**: `vegaParams_ramWarningBanner` permanently warns that writes are RAM-only and lost on reboot; `vegaParams_statusBanner` / `vegaParams_statusBannerText` displays live write outcomes and firmware notices.
- **Search & Multi-Filter Bar**: `vegaParams_searchField`, `vegaParams_categoryFilter`, `vegaParams_typeFilter`, `vegaParams_editableFilter`, `vegaParams_stateFilter`, and `vegaParams_clearFiltersButton`.
- **Split Master-Detail Browser**:
  - Left pane (`vegaParams_listView`): virtualized `ListView` showing `Showing X of 52 parameters (Y loaded from vehicle)`, parameter name, group/type, `Read-Only` badge, write-state badge, short description, and `confirmedDisplayValue` (including enum labels such as `"X (1)"`).
  - Right pane (`vegaParams_detailPane` / `vegaParams_detailFlickable`): full description, confirmed RAM value, category/firmware index/type, valid range & default, discrete enum `QGCComboBox` (`vegaParams_enumCombo` when `hasEnumValues`), signed `Int32` draft input (`vegaParams_draftInput`, disabled for read-only/unloaded/pending writes), inline validation/firmware status box (`vegaParams_detailStatusLabel`), and `Apply to RAM` (`vegaParams_applyButton`), `Revert` (`vegaParams_revertButton`), and `Retry` (`vegaParams_retryButton`) actions.

---

## 8. Frame Configuration UI Integration (`VEGAFramePage.qml` & `VEGACapabilityModel`)

- **`VEGACapabilityModel`** (`src/AutoPilotPlugins/VEGA/VEGACapabilityModel.{h,cc}`): Tracks watched parameters (`FRAME_CLASS`, `FRAME_TYPE`, `MAG_SUPPORTED`, `CAL_VOLATILE`, `CAL_SCHEMA`, `RC_ENABLE`) strictly via confirmed `Fact::vehicleUpdated` values (`_confirmedWatchedParams`) rather than optimistic local `Fact` mutations, ensuring capability labels and frame state update only on firmware confirmation.
- **`VEGAFramePage.qml`** (`src/AutoPilotPlugins/VEGA/VEGAFramePage.qml`):
  - Preserves `/qmlimages/Airframe/QuadRotorPlus.svg` and `/qmlimages/Airframe/QuadRotorX.svg`.
  - Displays `vegaFrame_ramBanner` warning that frame configuration is RAM-only with no motor mixer or flash persistence.
  - Shows confirmed active `FRAME_CLASS`, `FRAME_TYPE`, and operational mixer capability (`NotYetVerified`) alongside interactive `Quad Plus (0)` (`vegaFrame_selectPlus`) and `Quad X (1)` (`vegaFrame_selectX`) draft selectors and `Apply Frame to RAM` (`vegaFrame_applyButton`), `Revert` (`vegaFrame_revertButton`), and `Retry` (`vegaFrame_retryButton`) controls wired to `VEGAParameterController`.
  - Confirmed SVG icon (`vegaFrame_airframeSvg`) and confirmed frame labels remain at the active firmware RAM value until `PARAM_VALUE` ACK confirms the change, and revert to `Quad X (1)` after `simulateVegaReboot()` + `refreshParameters()`.

---

## 9. Automated Verification Results (Post-Final-Edit `#14`/`#15`/`#18`)

All test executables were run directly against the final `Windows-debug` build (`QGC_ENABLE_WERROR=ON`, exit `0`, `0` errors, `0` warnings) using writable temp/appdata directories under `build\Windows-debug\test-tmp\vega`, `QT_ASSUME_STDERR_HAS_CONSOLE=1`, `QT_FORCE_STDERR_LOGGING=1`, `QT_QPA_PLATFORM=windows`, `QSG_RHI_BACKEND=d3d11`, `QT_QUICK_BACKEND` unset, and `PATH` prefixed with Qt `6.12.0` `bin`, GStreamer `1.28.9` `bin`, and `build\Windows-debug\Debug`.

### A. Phase 2 VEGA Unit & QML UI Suites

*(Verified by both `@builder` in `#15`/`#18` and independently by `@auditor` in `#16`; Qt Test totals include `initTestCase` and `cleanupTestCase`.)*

| Suite | Scope Verified | Builder Result (`#15`/`#18`) | Auditor Independent Result (`#16`) |
| --- | --- | --- | --- |
| `VEGAPluginTest` | Custom version detection, non-VEGA generic preservation, VEGA ID & capabilities, 52-param metadata/MockLink/controller audit, enum display values, float-encoded Int32 codec & edge cases, out-of-order/duplicate/partial/timeout/disconnect read lifecycle, validation/ACK/wrong-type/rejection/timeout/retry/late-ACK/reboot/disconnect write lifecycle | **9 passed, 0 failed, 0 skipped** (`19353ms`, exit `0`) | **9 passed, 0 failed, 0 skipped** (`19335ms`, exit `0`) |
| `VEGAVehicleConfigUITest` | All 11 VEGA setup sections, stock fallback for non-VEGA generic vehicle, 52-param browser search & category/editable filters, read-only guard, invalid input guard, RAM apply & notice, timeout dialog & retry, `vegaParams_enumCombo` selection/apply, `VEGAFramePage` draft/confirmed separation & reboot reset | **6 passed, 0 failed, 0 skipped** (`52035ms`, exit `0`) | **6 passed, 0 failed, 0 skipped** (`51532ms`, exit `0`) |

### B. Phase 1 / Core QGC Regression Suites

*(Verified post-final-edit `#14` by `@builder` in `#18`.)*

| Suite | Result |
| --- | --- |
| `FirmwarePluginTest` | **15 passed, 0 failed, 0 skipped** (`27ms`, exit `0`) |
| `GenericFirmwareCommandFallbackTest` | **3 passed, 0 failed, 0 skipped** (`595ms`, exit `0`) |
| `VehicleLinkManagerTest` | **8 passed, 0 failed, 0 skipped** (`17500ms`, exit `0`) |
| `VehicleReadinessTest` | **31 passed, 0 failed, 0 skipped** (`51ms`, exit `0`) |
| `ParameterManagerTest` | **42 passed, 0 failed, 0 skipped** (`48744ms`, exit `0`) |

### C. Application Boot & Live GUI Check

*(Verified post-final-edit `#14` by `@builder` in `#18`.)*

- `QGroundControl.exe --simple-boot-test --allow-multiple`: **Passed** (exit `0`).
- Live GUI launch (`QGroundControl.exe --allow-multiple`): `alive=True`, `windowReady=True` (`hwnd=5769258`, `pid=37756`), remained healthy 3s, `CloseMainWindow=True` with clean termination.

### D. Lint, Formatting, QML Lint, Line Endings & Diff Hygiene

*(Verified by `@builder` in `#15`/`#18` and audited by `@auditor` in `#16`.)*

- `tools\.venv\Scripts\python.exe tools\analyzers\clang_format.py` (all `30` modified/new C/C++ files): **Passed** (exit `0`).
- `tools\.venv\Scripts\clang-format.exe --dry-run --Werror` (all `18` new C/C++ files): **Passed** (exit `0`).
- `C:\Qt\6.12.0\msvc2022_64\bin\qmllint.exe -I C:\Qt\6.12.0\msvc2022_64\qml -I build\Windows-debug\qml src\AutoPilotPlugins\VEGA\*.qml` (`19` QML files): **Passed** (exit `0`, `0` errors; `13` pre-existing Phase 1 warnings in `VEGACard.qml`, `VEGAStatusBadge.qml`, `VEGAVehicleConfigView.qml`).
- Line endings: `42/42` new files under `src/` and `test/` verified LF (`0` CRLF); all `19` modified tracked files verified `i/lf` in Git index.
- Golden rules audit (`#16`): `0` `Q_ASSERT` in VEGA production code; `0` `QTest::ignoreMessage` and `0` fixed `QTest::qWait` in VEGA tests.
- `git diff --check`: **Passed** (exit `0`).

---

## 10. Strict RAM-Only & Phase 3 Boundaries

- **Volatile RAM-Only Storage**: `CAL_VOLATILE = 1` and `VEGAParameterFactMetaData.json` / `VEGAParametersPage.qml` / `VEGAFramePage.qml` / `VEGAParameterController` explicitly state that all parameter changes live in firmware RAM only and reset on board reboot. No fake flash persistence or `MAV_CMD_PREFLIGHT_STORAGE` save support is simulated or claimed.
- **No Unimplemented Subsystems Fabricated**: Motors/ESC, arming/pre-arm, RC input, GNSS lock (without external GPS), magnetometer, flight mode switching (`MAV_CMD_DO_SET_MODE`), and mission execution remain honestly reported as `Unsupported` or `NotDetected`. Changing `FRAME_TYPE` updates frame metadata in RAM only and does not enable motor outputs.
- **Phase 3 Not Started**: Hardware-in-the-loop USB/UART verification against a physical VEGA ARIES v3.0 (THEJAS32) board, plus any future flash persistence, actuator/mixer, RC, or arming UI work, remains deferred beyond Phase 2.
