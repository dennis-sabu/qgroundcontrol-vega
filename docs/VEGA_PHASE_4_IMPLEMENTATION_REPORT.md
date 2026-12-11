# VEGA ARIES — Phase 4 Implementation Report

> **Historical snapshot (superseded):** describes the 52-parameter catalog at the time of writing. Current firmware and QGC expose 105 parameters; see ../VEGA_QGC_CLONE_VERIFICATION.md.

**Repository**: `C:\dev\qgc\qgroundcontrol-vega` (branch `master`, base commit `85339d38128a75d7e45f2564a2220048132a4650` + Phase 1–4 working tree)
**Reference Firmware (Read-Only)**: `C:\dev\vega-aries-firmware-nidar-2026` (`HEAD afaae987287a86a3068e990573388fc1c58900c7`)
**Phase 4 Status**: Implementation and software verification complete. Hardware-in-the-loop validation not performed.

---

## 1. Architectural Overview

Phase 4 adds read-only flight operations, honest capability gating, and mission-protocol compatibility for VEGA ARIES v3.0 (`ARIES020`, `0.2.0`) on top of the Phase 1–3 configuration work. The firmware has no actuator mixer, no mode manager, no arming path, and no onboard mission sequencer; Phase 4 makes QGC reflect that explicitly instead of advertising controls that can only fail or time out.

1. **Live Flight Operations Dashboard (`VEGATelemetryModel`)**:
   - Extends the Phase 3 telemetry model with `armed`, `baseMode`, `customMode`, `flightModeLabel`, stale-telemetry watchdog (`telemetryStale`, `telemetryAgeMs`, default `3500 ms`), GNSS speed/altitude validity (`groundSpeedValid`/`groundSpeedMs`, `absAltValid`/`absAltM`), and explicit `airspeedValid = false` because firmware never emits `VFR_HUD`.
   - Adds bounded command history (20 entries), unexpected `COMMAND_ACK` counting, mission sync status/error tracking, and `.tlog` recording status derived from `telemetrySave` / `telemetrySaveNotArmed`.
   - Keeps `linkActive` separate from `telemetryStale`, so a live link with a suspended stream is reported as stale rather than disconnected.
2. **Firmware-Truthful Capability Gating**:
   - `FirmwarePlugin` gains default-true `supportsArming()`, `supportsSetHome()`, and `supportsMissionUpload()`; `VEGAFirmwarePlugin` overrides all three to `false`.
   - `VehicleSupports` exposes `arming`, `setHome`, and `missionUpload` as QML properties with change notifications.
   - `VehicleReadiness` forces `canArm`/`canTakeoff`/`canStartMission` to `false` when firmware has no arming support.
3. **Safety-Aware FlyView & Toolbar UI**:
   - `GuidedActionsController.qml` hides Arm, Force Arm, Start Mission, and Set Home for vehicles whose firmware does not support them.
   - `MainStatusIndicator.qml` hides the Arm button and shows an explicit "Arming disabled by firmware (no actuator path)" notice.
   - `FlightModeIndicator.qml` states that selectable flight modes are unsupported and shows the read-only mode.
4. **Mission Protocol Compatibility**:
   - `PlanMasterController::missionUploadSupported` is false for VEGA; `sendToVehicle()` refuses cleanly with an application message instead of starting a hung transfer, and `removeAllFromVehicle()` falls back to clearing the local editor.
   - `PlanToolBarIndicators.qml` disables Upload and displays `Mission upload unsupported (download empty list only)` with warning color, taking precedence over the generic plan status hint.
   - Offline `.plan`/`.kml` editing and the firmware's download-only `MISSION_REQUEST_LIST -> MISSION_COUNT(0)` handshake remain functional.
5. **Flight Ops Page**:
   - New `VEGAFlightOpsPage.qml` under Vehicle Setup exposes live telemetry, read-only arm/mode state, disabled Takeoff/RTL actions, command reliability history, mission compatibility, and `.tlog` status.
   - `VEGAVehicleConfigView.qml` adds the `flightOps` navigation entry and binds the telemetry model into the page.
6. **Test Support**:
   - `MockLink` gains deterministic VEGA Phase 4 helpers for GNSS fix/speed/altitude, telemetry suspension, dropped/duplicate command ACKs, unexpected mission ACKs, and interrupted mission downloads.
   - Unit and Qt Quick UI tests cover mode/readiness gating, staleness, GNSS validity, command retry/timeout/denial, mission download-only behavior, and the rendered Flight Ops / Plan View UI.

---

## 2. Stage Implementation Summary

| Stage | Scope | Implemented Files | Key Capabilities & Safeguards | Status |
| :--- | :--- | :--- | :--- | :--- |
| **4.1 Capability Gating** | Firmware plugin + vehicle support/readiness | `FirmwarePlugin.h`, `VEGAFirmwarePlugin.{h,cc}`, `VehicleSupports.{h,cc}`, `VehicleReadiness.{h,cc}` | Default-true firmware hooks overridden to false for VEGA; QML-visible `supports.arming` / `supports.setHome` / `supports.missionUpload`; readiness cannot report arm/takeoff/start-mission ready. | Complete |
| **4.2 Flight Operations UI Gating** | FlyView, toolbar, guided actions | `GuidedActionsController.qml`, `MainStatusIndicator.qml`, `FlightModeIndicator.qml` | Arm/Force Arm/Start Mission/Set Home hidden when unsupported; Arm button hidden with explanatory notice; read-only mode label; no dead `SET_MODE` path. | Complete |
| **4.3 Mission Protocol** | Plan controller + plan toolbar | `PlanMasterController.{h,cc}`, `PlanToolBarIndicators.qml` | Upload disabled and refused cleanly for VEGA; vehicle clear falls back to local clear; explicit warning hint; offline editing and empty download preserved; reacts to `firmwareTypeChanged`. | Complete |
| **4.4 Telemetry & Reliability Model** | `VEGATelemetryModel` expansion | `VEGATelemetryModel.{h,cc}` | Flight state, staleness watchdog, GNSS speed/MSL validity, airspeed unavailable, bounded command history, unexpected ACK count, mission sync state, `.tlog` status. | Complete |
| **4.5 Flight Ops Dashboard** | New Vehicle Setup section | `VEGAFlightOpsPage.qml`, `VEGAVehicleConfigView.qml`, `CMakeLists.txt`, `VEGAAutoPilotPlugin.{h,cc}` | New `flightOps` nav entry; live dashboard, safety banner, command history, mission download-only status, `.tlog` status; plugin exposes `telemetry`. | Complete |
| **4.6 Connection Noise** | Standard modes | `StandardModes.cc` | VEGA `MAV_RESULT_UNSUPPORTED` for `AVAILABLE_MODES` logs at debug level, not warning; non-VEGA behavior unchanged. | Complete |
| **4.7 Test Enablement** | MockLink + unit/UI tests | `MockLink.{h,cc}`, `VEGAPluginTest.{h,cc}`, `VEGAVehicleConfigUITest.{h,cc}` | Deterministic GNSS/staleness/ACK/mission fault injection; Phase 4 unit and UI coverage. | Complete |
| **4.8 Hardware Validation** | Physical VEGA ARIES controller | — | Not performed; no controller attached to this workstation. | Not started (out of software scope) |

---

## 3. Complete File Inventory (Phase 4)

### Created Files

- `src/AutoPilotPlugins/VEGA/VEGAFlightOpsPage.qml`
- `docs/VEGA_PHASE_4_FIRMWARE_CAPABILITY_MATRIX.md`
- `docs/VEGA_PHASE_4_IMPLEMENTATION_REPORT.md`
- `docs/VEGA_PHASE_4_TEST_REPORT.md`

### Modified / Extended Files

- `src/AutoPilotPlugins/VEGA/CMakeLists.txt`
- `src/AutoPilotPlugins/VEGA/VEGAAutoPilotPlugin.h`
- `src/AutoPilotPlugins/VEGA/VEGAAutoPilotPlugin.cc`
- `src/AutoPilotPlugins/VEGA/VEGATelemetryModel.h` (Phase 3 file, extended in Phase 4)
- `src/AutoPilotPlugins/VEGA/VEGATelemetryModel.cc` (Phase 3 file, extended in Phase 4)
- `src/AutoPilotPlugins/VEGA/VEGAVehicleConfigView.qml`
- `src/FirmwarePlugin/FirmwarePlugin.h`
- `src/FirmwarePlugin/VEGA/VEGAFirmwarePlugin.h`
- `src/FirmwarePlugin/VEGA/VEGAFirmwarePlugin.cc`
- `src/Vehicle/VehicleSupports.h`
- `src/Vehicle/VehicleSupports.cc`
- `src/Vehicle/VehicleReadiness.h`
- `src/Vehicle/VehicleReadiness.cc`
- `src/MissionManager/PlanMasterController.h`
- `src/MissionManager/PlanMasterController.cc`
- `src/PlanView/PlanToolBarIndicators.qml`
- `src/FlyView/GuidedActionsController.qml`
- `src/Toolbar/MainStatusIndicator.qml`
- `src/Toolbar/FlightModeIndicator.qml`
- `src/Vehicle/StandardModes.cc`
- `src/Comms/MockLink/MockLink.h`
- `src/Comms/MockLink/MockLink.cc`
- `test/AutoPilotPlugins/VEGA/VEGAPluginTest.h`
- `test/AutoPilotPlugins/VEGA/VEGAPluginTest.cc`
- `test/QmlUITests/VEGAVehicleConfigUITest.h`
- `test/QmlUITests/VEGAVehicleConfigUITest.cc`
- `docs/VEGA_INTEGRATION_SPECIFICATION.md`

> The working tree still contains the uncommitted Phase 1–3 implementation. Phase 4 changes are layered on top and do not revert any Phase 1–3 file.

---

## 4. Phase 1–3 Integrity Preservation

All previously verified Phase 1–3 behavior remains intact:

- **VEGA-only activation**: the custom configuration view is used only when `activeVehicle.vegaFirmware` is true; generic vehicles keep the stock setup UI (covered by `_testGenericVehicleUsesStockConfigView`).
- **Navigation integrity**: the Phase 3 Summary, Frame, Radio, Flight Modes, Sensors, Power, Motors, Safety, Tuning, Parameters, and Firmware sections remain reachable. Phase 4 adds Flight Ops as a twelfth section after Summary; no existing page was removed.
- **Summary/Frame/Sensors/Power/Radio/Safety telemetry**: Phase 3 live readings, fault transitions, disabled unsupported controls, and `STATUSTEXT` log behavior are unchanged and re-passed.
- **Parameters**: all 52 RAM-only `MAV_PARAM_TYPE_INT32` parameters, the float-encoded integer wire codec, draft/apply/revert/retry lifecycle, validation, and reboot-reset behavior are untouched.
- **Framework behavior**: Phase 4 hooks default to true for non-VEGA plugins, so PX4/ArduPilot/Generic behavior is unchanged (`FirmwarePluginTest`, `ParameterManagerTest`, `VehicleLinkManagerTest`, `VehicleReadinessTest`, `GenericFirmwareCommandFallbackTest` all pass).
- **Visual source integrity**: `/qmlimages/MotorComponentIcon.svg` and `/qmlimages/Airframe/QuadRotorPlus.svg` / `QuadRotorX.svg` references are unchanged.
- **Build hygiene**: `QGC_ENABLE_WERROR=ON` remains in force; the final build completes with zero warnings-as-errors.

---

## 5. Build & Defect Repair Notes

The Phase 4 implementation was recovered from the existing uncommitted working tree (branch `master`, base `85339d381`). No code was reset or reverted. The following issues were diagnosed and repaired during verification:

| Issue | Root Cause | Repair |
| :--- | :--- | :--- |
| `cl.exe` fatal `C1083: Cannot open include file: 'chrono'` | The build shell had no MSVC environment (`INCLUDE` empty); headers were not on the compiler search path. | Build inside `vcvars64.bat` before invoking `cmake --build --preset Windows-debug --parallel 8`. No source change. |
| Test process exit `0xc0000135` (DLL not found) | Runtime `PATH` did not include the Qt, GStreamer, and build output directories. | Launch with the pinned Qt `bin`, GStreamer `install\bin`, and `build\Windows-debug\Debug` prefixes. No source change. |
| Flight Ops page failed to load (`vegaFlightOps_root` missing) | `VEGAFlightOpsPage.qml` set a non-existent `badgeLabelOverride` property on `VEGACard`, so the page failed at instantiation. | Changed both occurrences to the existing `badgeLabel` property. |
| Plan View showed the generic status hint instead of the mission-upload limitation | `PlanToolBarIndicators.qml` displayed `PlanView.statusHint` unconditionally, masking the unsupported-upload message. | Made `Mission upload unsupported (download empty list only)` take precedence when the controller is online and upload is unsupported; use `warningText` color. |
| Strict-log unit failures | Two expected warnings (`setFlightMode` on base class, command-queue retry exhaustion) were treated as test failures. | Added targeted `ignoreLogMessage` entries for those exact warnings; assertions were not weakened. |
| Formatting drift in changed C++ | New declarations/definitions exceeded line-length rules. | Applied `clang-format` to the changed regions in `PlanMasterController.{cc,h}` and `VehicleSupports.h`; formatting check now passes. |

---

## 6. Firmware-Verified Mission Protocol Limits

Read-only inspection of `C:\dev\vega-aries-firmware-nidar-2026` (`HEAD afaae987...`) establishes the following limits, which the QGC gating matches:

- Incoming MAVLink is accepted only for `PARAM_*`, `COMMAND_INT`, `COMMAND_LONG`, and `MISSION_REQUEST_LIST` (`incoming_crc_extra()`).
- `MISSION_REQUEST_LIST` is answered with an empty mission count (`MISSION_COUNT = 0`); there is no mission upload, item transfer, clear, current-item, or reached-item support.
- `COMMAND_LONG`/`COMMAND_INT` accept only query/interval/capability requests; `COMPONENT_ARM_DISARM` returns `DENIED`; `DO_SET_MODE` and `DO_SET_HOME` return `UNSUPPORTED`.
- `SET_MODE` is dropped at the RX parser; no selectable flight modes or onboard sequencer exist.
- `VFR_HUD` is not emitted, so airspeed/throttle/climb rate are unavailable.
- GNSS requires an external uBlox receiver on UART1; without a fix, MSL altitude and ground speed remain invalid while barometric AGL remains available.

Accordingly, Phase 4 permits offline mission editing and empty download, and blocks upload/clear-at-vehicle, arming, takeoff, RTL, mode changes, and Set Home before any command is sent.

---

## 7. Scope Boundaries

- No physical VEGA ARIES v3.0 controller was attached during Phase 4 verification; all behavior was verified against firmware source ground truth and `MockLink` simulation.
- The firmware repository was read only. Its pre-existing uncommitted working-tree changes were not modified.
- Phase 5 was not started.

---

## 8. Conclusion

Phase 4 is implemented and software-verified. QGC now presents VEGA ARIES flight operations as monitor-only, keeps offline mission planning usable, and refuses unsupported vehicle actions cleanly instead of timing out. Build, unit tests, Qt Quick UI tests, boot/smoke checks, and static analysis all pass; hardware-in-the-loop validation remains the outstanding external step.
