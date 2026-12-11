# VEGA QGC Fix and Verification Report

Date: 2026-12-11

## Repositories

- Authoritative working clone: `C:\Users\josep\OneDrive\Documents\NIDAR\vega sdk\qgc\qgroundcontrol-vega`
- Push targets: `JosephBoby24/qgroundcontrol-vega` and `dennis-sabu/qgroundcontrol-vega`
- Both `master` branches were verified at `6685df1974b0e27048b35385006c666ccdb070cf` before this change.
- Firmware parameter source: `vega-aries-firmware-nidar-2026`, commit `d07adacf2fee506bb10c6febf4872b4028b386da`.

## QGC defect fixed

The VEGA QGC parameter catalog and MockLink fixture contained only 52 entries, although the current
firmware publishes 105 parameters (`PARAM_VALUE.param_count = 105`). The remaining 53 had no rows
in the VEGA parameter browser, so users could not inspect them there.

The catalog now contains all 105 entries in firmware index order. Each entry's name, Int32 type,
default, and min/max bounds are checked against the firmware parameter table by
`VEGAPluginTest`; the MockLink fixture also supplies all 105 parameters. The parameter page's
refresh message uses the loaded catalog count instead of a stale hard-coded number.

PID and mixer parameters are present but read-only in QGC. Firmware currently accepts these as
RAM metadata, but it has no active PID flight-control or motor-output path; making these controls
editable would suggest that they tune an operating flight stack. Capability flags for arming, modes,
mission upload, RC input, and motor outputs remain disabled for the same reason.

## Validation and related findings

- `VEGAPluginTest` checks the 105-entry metadata, MockLink ordering/defaults, parameter counts,
  parameter Facts, and the read-only policy for inactive PID/mixer entries.
- `VEGAParameterMetaData` is created per vehicle/component by `CompInfoParam`; the metadata lookup
  map is therefore not shared across vehicles. The earlier concern about its one-shot lookup was
  not reproduced as a multi-vehicle defect and was not changed.
- The QGC joystick page configures a game controller connected to the GCS computer. Firmware-side
  RC input and actuator control remain unsupported; that boundary is not repaired by changing the
  QGC joystick page.
- Parameter values remain volatile and reset on firmware reboot. QGC cannot add persistence without
  firmware storage support.
- Physical-board/QGC runtime validation is still required; MockLink tests do not establish hardware
  behavior.

## Push record

Commit and remote branch results will be recorded here after the verified changes are pushed.
