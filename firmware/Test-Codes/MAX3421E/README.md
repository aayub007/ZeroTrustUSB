# Isolated Adafruit #5858 MAX3421E USB host test

Select environment **`max3421e`**. Its sole application entry point is `Test-Codes/MAX3421E/main.cpp`. The dashboard, credentials, previous tests and existing board/memory/USB/upload settings are unchanged; default remains `tps2116`. There is no Wi-Fi, filesystem mounting, ZeroTrustUSB role/security logic, USB data switch or limiter initialization.

## Wiring

| FeatherWing pin | Connection |
|---|---|
| 3Vo | ESP32 3V3 |
| GND | Common GND |
| MO / MOSI | GPIO16 |
| SCK | GPIO17 |
| MI / MISO | GPIO18 |
| CS | GPIO12 |
| IRQ | GPIO13 |
| RST | GPIO14 |
| USB power pin on top edge | External regulated +5 V |
| External supply negative | Common GND with ESP32/FeatherWing |

BAT, EN, GPX and the **centre 5V pad** remain unconnected. That centre pad is the booster-enable control, **not a supply input**. Use the stated top-edge USB power connection. Keep external +5 V off ESP32 5Vin while the ESP32 is powered by programming USB. This firmware does not control or measure the external supply, USB VBUS, current or protection; a successful controller probe does not verify USB power. Keep all other modules disconnected.

## Implementation and verified API

Pinned **Adafruit TinyUSB Library 3.7.7**, Arduino-ESP32 **2.0.17**, existing ESP32-S3 board configuration. Adafruit's `DualRole/Simple/device_info_max3421e` example explicitly lists ESP32-S3 support and uses MAX host root port 1, host task service and enumeration callbacks. Its `Adafruit_USBH_Host::begin(1)` wrapper initializes IRQ/background service; this diagnostic instead preserves the project's existing **lower-level TinyUSB pattern**: `tuh_configure(1, TUH_CFGID_MAX3421, ...)`, `tusb_init(1, ...)`, the MAX SPI/IRQ callback APIs, `tuh_int_handler(1, false)` and nonblocking `tuh_task_ext(0, false)`. Do not add the wrapper's begin call as a second initializer.

The Adafruit ESP32 config header is included before the framework's older TinyUSB header, as in the retained working code. It enables MAX3421 host support. There are no new USB CDC, flash, PSRAM, partition or upload overrides. Official library dependencies may be compiled by PlatformIO; this test never initializes their flash/filesystem/NeoPixel hardware.

Explicit `SPI.begin(17, 18, 16, 12)` is followed by **4 MHz, MSB-first, mode-0 transactions** with CS12. Physical GPIO14 reset is LOW for 10 ms, then HIGH with 20 ms settling. MAX3421E RES is active-low; the datasheet specifies a reset pulse as short as 200 ns, so 10 ms exceeds it. Oscillator readiness is checked separately. Full-duplex MISO is enabled before probing raw REVISION at command address 0x90.

The existing **unchanged** `scripts/bounded_max3421.py` generates a patched HCD inside `.pio/build/max3421e/generated/`: it holds CHIPRES for two millisecond timer ticks, caps OSCOK wait at 100 ms and reports actual startup stages/registers. It does not modify the installed library source. This preserves the previous reset/timeout fix and prevents a missing oscillator from hanging all status output.

IRQ13 is configured as active-low level input, serviced in the main loop (no application SPI ISR/background task). Controller flags are also serviced every 2 ms as a fallback. Host work runs continuously; the library still has bounded synchronous controller operations. Revision 0x00/0xFF prevents initialization; any driver/configuration failure is logged separately. Other raw revisions may respond to SPI but still be rejected by TinyUSB's supported-revision check. If controller communication is lost after startup, host servicing stops and logs the reason; correct wiring/power and reset to retry.

## Build/upload/monitor

From the firmware directory in PowerShell:

```powershell
$pio = "$env:USERPROFILE\.platformio\penv\Scripts\platformio.exe"
& $pio run -e max3421e
& $pio run -e max3421e -t upload --upload-port COM14
& $pio device monitor -e max3421e --port COM14 --baud 115200
```

Close existing monitors before upload. No filesystem upload required. Firmware upload replaces the running program but does not format dashboard storage. Opening the monitor alone does not select/flash this test. Press RESET after opening it for startup capture; Ctrl+C closes the monitor.

Complete-line commands (Enter; CR/LF/CRLF supported): **`status`**, **`h`**. A heartbeat every five seconds reports uptime, revision, host initialization, separate stack USB-configured / all-class-callback / MSC-ready counts, attach/remove event counts, IRQ and raw bus registers. An empty socket is expected to have no configured device; that alone cannot distinguish an empty socket from an attached device failing enumeration. A changing uptime and advancing host-task/IRQ-service counters show application/host servicing activity.

## Enumeration versus MSC readiness: investigation and diagnostics

The original `configured devices` counter counted only our `tuh_mount_cb()` flags. That label was misleading for mass storage. Inspection of the **installed 3.7.7 source and linked firmware** found:

- `CFG_TUH_MSC=1`; `msch_open` and `msch_set_config` are linked. `08/06/50` matches the enabled SCSI-transparent, bulk-only MSC driver. Our configuration-descriptor callback returns true and does not reject that interface.
- `host/usbh.c` sets `dev->configured=1` after the SET_CONFIGURATION transfer completes, before parsing/configuring class drivers. `tuh_mounted(address)` returns that flag, so it is not proof of completed class setup.
- The same file calls `tuh_mount_cb()` only after all class drivers finish. The old count of zero proves this callback had not run, not that SET_CONFIGURATION failed.
- `class/msc/msc_host.c` first sends GET_MAX_LUN, then SCSI TEST UNIT READY, optional REQUEST SENSE/retries and READ CAPACITY. Only successful capacity discovery sets MSC mounted, calls `tuh_msc_mount_cb()` and completes class setup. A GET_MAX_LUN STALL alone is accepted upstream as one LUN; it is not automatically fatal.
- The upstream unit-ready/sense retry path has no retry limit, and some failed class transfers/assertions can leave class setup pending without the generic mounted callback. Existing application logs could not identify that stage. We have not inferred a physical fault or changed MAX SPI/reset/IRQ timing or NAK configuration.
- Host IRQ processing and `tuh_task_ext(0, false)` are continuously serviced in the existing main-loop pattern. The new service counters make stalled servicing distinguishable from class setup still pending.

The corrected heartbeat now reports:

| Field | Evidence |
|---|---|
| `stack USB-configured` | Actual `tuh_mounted()` flags, before class completion; compare the separate SET_CONFIG result |
| `all-class callbacks` | Application flags set only by the real `tuh_mount_cb()` |
| `MSC ready` | Actual `tuh_msc_mounted()` state following MSC capacity discovery |

Per-address status also shows `tuh_connected()`, expected MSC interface, last traced progress/arguments, the actual SET_CONFIGURATION completion result and any reported enumeration failure. SET_CONFIG result 0 is SUCCESS; 0xFF means no completion observed yet. Check this separately from the stack flag: this installed stack explicitly exits on FAILED, but some other non-success control results can continue into its next enumeration state. The diagnostic does not silently reinterpret them as an acknowledgement. A one-time warning after ten seconds says class setup is still incomplete; this is an **observation deadline**, not a forced failure/success or power shutdown. No callback is fabricated to make the count green. A SET_CONFIGURATION flag alone is never labelled complete enumeration.

`trace_enumeration.py` is enabled **only in `max3421e`**, generating traced build copies of TinyUSB `host/usbh.c` and `class/msc/msc_host.c`. Original library files and the existing bounded-HCD script remain unchanged. Instrumentation logs named enumeration callback states/results, control request/value/index, SET_CONFIGURATION completion result, descriptor parse result, class setup queue acceptance, MSC GET_MAX_LUN completion, bulk CBW/data/CSW stages, SCSI opcode/status/residue, sense key/ASC/ASCQ, capacity discovery and final enumeration result. Patch sites must match exactly or the build stops for review. Transfer sequencing, command selection, readiness decisions and retries are not changed. The synthetic address-zero kickoff transfer has uninitialized setup/length fields upstream; the trace explicitly avoids inspecting those fields.

Trace fields are labelled in each message. Enumeration `a=result`, `b=actual bytes`, `c=state`; results: 0 SUCCESS, 1 FAILED, 2 STALLED, 3 TIMEOUT, 4 INVALID. Bulk stages: 1 CBW, 2 DATA, 3 CSW. SCSI opcodes: 0x00 TEST UNIT READY, 0x03 REQUEST SENSE, 0x25 READ CAPACITY. CSW status: 0 PASS, 1 FAIL, 2 PHASE ERROR. Ordinary trace printing is capped at 80 lines per insertion to avoid endless retry output; status retains latest progress and a suppressed-line count. Explicit terminal/error events still print.

For the Kingston VID=0951/PID=1666 observation, descriptor reception alone does **not** establish whether SET_CONFIGURATION or MSC setup completed. After uploading this diagnostic yourself, capture startup, insert once, wait at least ten seconds, send `status`, then remove. Interpret actual logs:

- USB-configured=0, all-class-ready=0: SET_CONFIGURATION has not completed (or device disconnected); inspect named control-stage result/parse trace.
- USB-configured=1 with SET_CONFIG result=0, all-class-ready=0, MSC-ready=0: USB configuration was acknowledged but class setup is incomplete; the last MSC/control trace identifies the stage. A pending operation is not automatically a hardware failure.
- USB-configured=1, all-class-ready=1, MSC-ready=1: USB and MSC setup completed. This still does not mount a filesystem or test stored content.
- Explicit `ENUM finished: success` with `a=0`, rejected parse/setup queue or failed transfer: a concrete firmware/transfer failure was reported; preserve the exact preceding trace rather than guessing a cause.

No hardware capture/upload was performed while implementing these diagnostics. Successful compilation cannot establish which branch the physical stick reaches. Existing and added callbacks do not authenticate, mount or write storage.

## Staged physical test

1. **Socket empty:** verify wiring and external power arrangement first. Upload when ready, open the monitor and reset. Expect a plausible raw controller revision, OSCOK observed, host initialization SUCCESS and continuing status heartbeats with zero configured devices. A version probe/host initialization alone is not a USB-device test.
2. **Insert one simple USB device directly into the FeatherWing USB-A socket:** look for a bus attachment event, device descriptor VID/PID/address/class, interface class logs, then **ENUMERATION SUCCESS / configured device attached**. Device class 0 means class information is specified per interface. Manufacturer/product strings are requested asynchronously using the first actual language ID reported by the device; text prints only after successful descriptor retrieval. Missing, failed or busy requests are labelled, not fabricated. Non-ASCII UTF-16 code units are escaped; string buffers are bounded and may truncate long strings. A raw attachment or partial descriptor is not completed enumeration.
3. **Remove it:** expect a bus removal event and, for an enumerated device, a removed/unmounted address message. Device count should return to zero. If removal occurred before enumeration, only the bus event may exist. Repeat with one device at a time.

## Actual limitations

- MAX3421E handles USB **low/full speed**, not native high-speed transfers. A high-speed-capable device must support full-speed fallback. This is not a USB-C/USB3 or computer-passthrough test.
- Retained Adafruit ESP32 configuration enables hub, HID, MSC and CDC host support, with a 256-byte enumeration buffer and four non-hub device slots. Large/complex configurations, unsupported classes or endpoint limits can prevent full enumeration. Start directly connected, without a hub.
- No HID reports are requested or executed by the application. No keyboard input is sent to a computer. Class drivers can exchange their normal setup/control requests during enumeration.
- MSC support may perform normal class discovery (for example capacity/inquiry); the test never mounts a filesystem or issues application storage writes/formatting. CDC defaults can set line coding/control signals during class setup. It is not a custom passive USB sniffer.
- This test reports USB descriptors, not trusted identity, content safety, storage functionality, electrical protection or computer access. It does not automatically power-cycle devices or operate the centre booster-enable pad.
- Manufacturer/product retrieval is best-effort; unsupported language/string descriptors, truncation, concurrent control activity or unplugging can leave them unavailable. No strings are invented. One simple device at a time is the intended test.
- Build success does not verify wiring, VBUS, oscillator or physical enumeration. Those require the staged test above.

Sources: [Adafruit ESP32-S3/MAX device-info example](https://github.com/adafruit/Adafruit_TinyUSB_Arduino/blob/3.7.7/examples/DualRole/Simple/device_info_max3421e/device_info_max3421e.ino), [Adafruit ESP32 host configuration](https://github.com/adafruit/Adafruit_TinyUSB_Arduino/blob/3.7.7/src/arduino/ports/esp32/tusb_config_esp32.h), [FeatherWing pinouts and centre 5V enable control](https://learn.adafruit.com/adafruit-usb-host-featherwing-with-max3421e/pinouts), [MAX3421E datasheet: RES/reset and USB speed support](https://www.analog.com/media/en/technical-documentation/data-sheets/MAX3421E.pdf).
