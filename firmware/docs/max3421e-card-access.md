> Superseded workflow: see [authorization-workflow.md](authorization-workflow.md) for the current inspection-only state machine, employee-only reuse, dashboard approval and hardware fault handling. The earlier integration notes below are historical.

# MAX3421E identification and card authorization

The Adafruit USB Host FeatherWing #5858 uses shared SPI SCK12/MOSI11/MISO13,
CS10, IRQ9 and reset4. RFID stays CS8/reset7; TFT stays CS6/DC5; NeoPixel stays42.
VEML7700 and INA219 remain on SDA17/SCL18. No existing device pins were reassigned.

This implements real USB enumeration and a card policy. **It does not bridge a
USB peripheral to a computer, switch USB data lines, cut USB power, inspect USB
files, or authenticate cryptographic device identity.** Descriptors and RFID UIDs
can be copied. The display and browser explicitly label computer access simulated.
TPS2116 and USB data-routing hardware are not integrated.

## Power and diagnostics

On this exact FeatherWing, the pin marked **5V is boost enable**, not a supply
input. Pulling it low disables port power. Leave it unchanged for this test; do not
feed external 5V into it. See [Adafruit's pinout documentation](https://learn.adafruit.com/adafruit-usb-host-featherwing-with-max3421e/pinouts).

**Power correction:** the supplied 3V3/GND wiring powers the MAX3421E logic only.
In Adafruit's #5858 schematic, the boost converter input VIN is fed through
separate diodes from the Feather header's USB/VBUS and BAT/VBAT pins. It is not
connected to the3V logic rail. Thus3V/GND alone does not power the USB-A5V output.
The controller can initialize successfully while the green5V LED is off and no
peripheral enumerates. This corrects the earlier assumption that the converter
was automatically powered by the connected3V pin.
See the [official schematic](https://github.com/adafruit/Adafruit-USB-Host-FeatherWing-PCB/blob/main/Adafruit%20USB%20Host%20FeatherWing.sch).

The pin marked5V near GPX/IRQ is still **enable**, not the USB/VBUS supply input.
Identify the exact Feather header USB/BAT pins and the ESP32's available power
output before adding a power wire. A verified supply with sufficient current is
needed; do not assume the ESP32's3V3 regulator can supply a boosted USB load.
Keep external ESP325Vin disconnected during computer USB testing. Do not connect
an adapter and computer USB to the ESP32 simultaneously for this test.

Firmware does not measure VBUS or assert that the boost supply is working.
`/api/state.usbHost` separately reports:

- `controllerConnected` and `revision`: valid SPI revision-register response.
- `ready`: host driver initialized, including oscillator startup.
- `enumerated` / `present`: a directly attached device reached the mount callback.
- `identified`: optional serial lookup finished, failed, or timed out.
- `approved`: persistent descriptor-and-serial fingerprint matched or was saved.
- `accessGranted`: current card policy grant, **simulation only**.
- `vbusVerified: null`: VBUS remains unverified, including after enumeration.

Serial at115200 prints SPI response and host status separately from enumeration.
The probe and host now both use4MHz SPI. `[usb init]` messages report configuration
acceptance, entry into the driver, the driver's own revision read, oscillator wait,
an explicit100ms OSCOK timeout (with USBIRQ value), or successful driver startup.
A successful external revision probe alone does not establish driver startup.
The generated driver also holds CHIPRES across two millisecond timer increments
before releasing reset. This backports the reset-hold correction described in
[upstream TinyUSB's MAX3421E driver](https://github.com/hathach/tinyusb/blob/master/src/portable/analog/max3421/hcd_max3421.c):
the old immediate assert/release sequence can prevent OSCOKIRQ from relatching.
The firmware still requires the real OSCOK flag within100ms; it never fabricates
readiness or continues after an oscillator timeout. Electrical success requires
checking the new startup log on the board after uploading firmware.
If OSCOK still times out, the log also reads USBCTL while reset is asserted
(expected0x20) and after release (expected0x00). At timeout it reads PINCTL
(expected0x18), REVISION, and the reset/power-down bits again. This distinguishes
an oscillator-ready failure from reset writes or SPI configuration not sticking;
it does not by itself diagnose a defective oscillator or prove the power supply.
TFT shows MAX3421E state, VID:PID and the card decision. Dashboard shows the same
cached status and explicitly marks VBUS unverified. A missing controller does not
stop Wi-Fi. A controller lost after startup requires a restart after reconnecting.
Check the FeatherWing's green 5V LED; verify the port supply with suitable
measurement equipment if enumeration fails. Software readiness alone proves no
port voltage. Resolve the boost converter's input/enable supply before repeating
USB enumeration tests when its green5V LED stays off. Missing5V output requires
electrical verification; an LED alone does not establish the precise fault.

## Card behavior

The ring now follows the current physical USB attachment instead of the last
card role: no USB is red, pending card approval is yellow, an employee tap on a
new device is red with “Denied: admin rights required”, successful admin
approval is blue, and successful employee authorization of an approved USB is
green. Removing USB returns it to red even if the last scanned card was admin
or employee. Reconnecting a saved approved USB prompts “Approved USB: employee
ID required” and waits yellow for a fresh tap. TFT and dashboard show the same
decision; the brief300ms scan indication is yellow except a denial stays red.
Faults retain their red override. Legacy browser-only simulations do not drive
the physical ring or enroll actual USB devices.

1. Connect a USB peripheral directly to the FeatherWing USB-A port. Wait for its
   VID:PID and identity lookup to finish. A previously held/tapped card is never
   reused for a newly attached device: remove and tap it again.
2. For a new serial-bearing device, an enabled registered **admin card** saves its
   device descriptor, configuration descriptor and full serial fingerprint in NVS.
   Successful saving grants simulated access for the current connection.
3. An employee card cannot enroll a new USB device. Its attempt is denied/red.
4. Disconnect and reconnect an approved device. Tap an enabled **employee card**
   (or admin card) to grant simulated access. Every connection needs a new tap.
5. Without a usable unique USB serial, an admin may authorize only the current
   attachment. Nothing is saved and employee access on later attachments is denied.
6. Unknown cards, removal, controller loss, reader failure, missing/stale light,
   tamper, card-registry edits and explicit last-card reset revoke the active grant.
   Restoring conditions requires another card tap. Existing light/tamper policy
   still applies; registration cannot bypass it.

Up to16 fingerprints are saved in namespace `ztusb-usb`. Storage errors/full
registry deny new enrollment. Hubs/downstream devices and oversized or malformed
configurations are unsupported. No browser enrollment endpoint exists; dashboard
login alone cannot approve the attached USB. Legacy demo approval buttons are
disabled/rejected while a real peripheral is attached.

## Upload and hardware acceptance test

Nothing is uploaded automatically. From the project folder in a PlatformIO terminal:

```powershell
pio run -e esp32-s3-devkitc-1 --target upload
pio run -e esp32-s3-devkitc-1 --target uploadfs
pio device monitor -b 115200
```

Disconnect external ESP32 **5Vin** power before connecting computer USB for these
steps. Close Serial Monitor before uploading. The filesystem upload is required for
the changed page. Connect the phone to the existing ESP32 AP and open
`http://192.168.4.1`; existing credentials are unchanged.

Check SPI revision/host initialization first with no peripheral. A ready host with
no enumerated device is a separate result; do not infer VBUS from it. Then attach
a known USB peripheral and compare VID:PID and decisions in Serial, TFT and browser.
Test employee denial for new USB, admin enrollment, disconnect/reconnect, employee
grant for approved USB, unknown-card denial, restart persistence, and revocation on
removal/light fault. Test a second unapproved USB to confirm no stale card grant.
Test serial-less devices with admin-per-attachment behavior. Verify RFID/TFT/current
graph remain responsive while connecting and disconnecting peripherals.

For standalone testing, disconnect computer USB first, then power the ESP32
externally. Reconnect the phone to the AP and repeat; no laptop server or Internet
is used. Hardware/SPI/enumeration/VBUS success must be checked on the board; build
and browser tests do not establish those electrical results.

## Software validation

`test/usb-policy.cpp` checks concrete decisions and all128 combinations of policy
inputs at compile time using the ESP32 toolchain (`-std=c++17 -fsyntax-only -Iinclude`).
`node test/dashboard-browser.cjs` runs the existing mock API/Chrome regression and
adds new-device/admin-required, denial, approved-device/employee, simulated grant,
stale telemetry and removal checks. It does not simulate electrical USB behavior.

The host uses TinyUSB's C API with main-loop SPI hooks instead of the library's
background interrupt worker, so shared TFT/RFID chip selects remain safe. IRQ is
configured active-low level and polled; host task uses a zero wait. Serial strings
are asynchronous, with a three-second identity fallback. An additional2ms
main-loop polling fallback services the driver's actual interrupt flags even when
IRQ9 is high; it never generates synthetic USB connection events. Every2seconds
`[usb bus]` reports IRQ9, HIRQ, HIEN, MODE, HRSL, CPUCTL and mount state. The
`[usb enumerate]` lines show actual device/configuration descriptors received
before mount, so descriptor-transfer failures can be distinguished from an absent
mount callback. These register reports do not verify VBUS.
Init has a100ms oscillator
timeout through a generated build middleware copy; installed dependency sources
are unchanged. The library version is pinned so this patch fails visibly if its
expected source changes. The middleware uses the documented
[PlatformIO build middleware mechanism](https://docs.platformio.org/en/latest/scripting/middlewares.html).
