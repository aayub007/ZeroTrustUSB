# USB inspection controls: blocked pending verified configuration

Historical stage: current controlled nominal-500mA testing is documented in
controlled-usb-inspection.md. Its explicit user-authorized volatile configuration
supersedes the blocked-only implementation described below.

The project contains no verified Current Limit 5 setting/readback and no
validated INA219 output-voltage acceptance range. An I2C ACK (including 0x2F),
FLT HIGH, and a successful MAX3421E oscillator test do not provide these values.
No values or settings were invented. Enumeration is deliberately not enabled.

The dashboard adds Start inspection and Stop inspection buttons. Both use the
existing authenticated administrator session and same-origin POST checks.
Start additionally requires the current bootId. With the current configuration,
Start returns HTTP 409 with the missing-configuration reason. It does not enable
EN, connect data, start the host stack, read descriptors or grant computer access.
Read-only MCP4561 register diagnostics run separately, without requiring any
voltage acceptance interval; see docs/limiter-readonly.md. They never mark the
configuration or protection verified and do not unblock powered inspection.
Stop always commands OE14 HIGH first, EN48 LOW second, and S15 LOW. The FLT ISR
also disables data before load power. There is no automatic retry or serial
override. Previously saved approval/card records remain untouched.

The page displays configuration readiness, cached MAX communication status,
GPIO output readbacks, FLT, and the timestamped start/stop/fault events. Physical
isolation, VBUS and limiter protection are not established by GPIO readbacks.

To enable a later powered inspection test, first supply a bench-verified limiter
setting with readback/verification method, an acceptable switched-VBUS voltage
range, and confirmation that INA219 VIN- monitors that switched output. The
existing preserved full USB host integration prints VID/PID and descriptors;
it is not invoked by these blocked controls. This delivery does not claim USB
enumeration has been implemented or tested in the active component firmware.

Upload firmware and dashboard with Serial Monitor closed:

```powershell
& "$env:USERPROFILE\.platformio\penv\Scripts\platformio.exe" run -e esp32-s3-devkitc-1 -t upload --upload-port COM14
& "$env:USERPROFILE\.platformio\penv\Scripts\platformio.exe" run -e esp32-s3-devkitc-1 -t uploadfs --upload-port COM14
```

Connect to ZeroTrustUSB, open http://192.168.4.1 and sign in with existing admin
credentials. Start must report the missing configuration while OE remains HIGH
and EN LOW. Stop must report stopped. These tests verify controls and gating,
not actual USB inspection. Filesystem layout and auto-format behavior are unchanged.
