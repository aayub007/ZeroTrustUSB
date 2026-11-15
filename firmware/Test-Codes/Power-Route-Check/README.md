# power_route_check — isolated, fail-closed power diagnosis

Entry point: `Test-Codes/Power-Route-Check/main.cpp`. Select **`power_route_check`** explicitly. The default environment, main application, dashboard, credentials and existing tests are unchanged. No upload or serial/hardware access was performed for this implementation.

The damaged MAX3421E stays **completely disconnected**. No flash drive is inserted. This environment does not initialize SPI, USB host, RFID, TFT, NeoPixel, speaker, Wi-Fi, filesystem or authorization logic. It sets the three shared-SPI CS GPIOs inactive HIGH but does not configure SPI clock/data, MAX reset or IRQ. It provides **no active host/PC data-route commands**.

## Startup and wiring

Firmware establishes these requests in this order, before Serial/I2C:

1. OE41 OUTPUT HIGH.
2. SELECT40 OUTPUT LOW, with OE requested HIGH.
3. Limiter EN6 OUTPUT LOW.
4. TPS PR1=21 OUTPUT HIGH to request VIN1 (MODE physically 3V3).
5. CS12/MAX, CS8/RFID and CS10/TFT OUTPUT HIGH. ST47/FLT7 are inputs; their documented physical pull-ups are used.

GPIO readback reports the GPIO level, **not physical isolation or functional power switching**. ST/FLT are labelled RAW. ST LOW is not automatically a fault, and an unpowered module's pin state does not prove health.

```
laptop VBUS -> TPS VIN1 -> TPS VOUT -> Click VEXT+
Click VOUT+ -> INA219 VIN+ -> shunt -> INA219 VIN- -> female USB 5V / TS3 USBHOST 5V
```

INA219 VIN− is a **positive downstream supply node**, not ground. SDA4/SCL5 operate at 100 kHz; logic VCC is 3V3, grounds common. INA219 is expected at 0x40, MCP4561 at 0x2F. VIN2, TPS USB-C, TS3 USB-C and PORT1/PORT2 5 V pads remain as specified in the request. The male adapter intended for MAX stays unplugged from that disconnected board.

The user's earlier meter readings—VIN1 5.27 V, TPS VOUT 5.20 V and INA VIN− 5.20 V—are **historical manual measurements**. They are not populated into telemetry. This firmware cannot measure VIN1 or TPS VOUT independently and does not measure MAX consumption. With no flash drive, a reported current applies only to whatever load actually exists on the monitored downstream branch; no 1 kΩ load is assumed by this diagnostic.

## Why power_on is locked

The current `power_chain` implementation only probes MCP4561's address without verifying its registers. `include/inspection_budget.h` retains an older **nominal** 500 mA / wiper239 model; that is neither a live readback nor independent verification of this module. It is **not imported, applied, or treated as permission to enable**.

The official v101 schematic identifies MIC2099-1 (active-HIGH EN), MCP4561T-502E/MF, A0 tied to VCC (seven-bit address 0x2F), and a 10 kΩ pull-up on the active-low open-drain fault signal. The MCP4561 documentation provides a read command, allowing these snapshots without reconfiguring the potentiometer:

| Address | Value | READ command byte |
| --- | --- | --- |
| 0x00 | Volatile wiper0 | 0x0C |
| 0x02 | Nonvolatile wiper0 | 0x2C |
| 0x04 | Volatile TCON | 0x4C |
| 0x05 | STATUS | 0x5C |

The transmitted byte has command bits `CC=11` (READ), followed by a repeated START and two-byte read. `Wire.write()` here sends the **READ selector**, not a wiper/EEPROM write. There are no write, increment, decrement, WiperLock or protection-setting commands. A complete raw snapshot and its age are shown by `status`; failed/partial snapshots are invalidated. An address ACK, even with plausible registers, is not unique chip identification.

Readback can establish which digital values are returned. It cannot prove the installed resistance, analog connections, accepted current budget, or actual current-limit trip behavior. MIC2099 Table 2 includes substantial current-limit variation: its nominal 0.5 A entry uses 412 Ω and lists 0.369–0.638 A. Consequently, neither a historical nominal target nor an arbitrary live wiper number is a verified safe laptop-port current setting.

**This build has `LIMIT_CONFIGURATION_ESTABLISHED=false`, enforced by a compile-time assertion and no EN HIGH code path.** `power_on` explicitly rejects while keeping OE HIGH / EN LOW and reasserting the VIN1 request. There is no Serial override/unlock command. Establishing an accepted target and reviewing actual register/physical evidence requires a deliberate future configuration revision. This diagnostic does not invent a setting to make power turn on. It does not claim that an absent current-limited supply has been replaced by software protection.

Primary sources inspected:

- [Official MikroE Current Limit 5 Click v101 schematic](https://download.mikroe.com/documents/add-on-boards/click/Current_Limit_5_click/Current_Limit_5_click_v101_Schematic.PDF).
- [Microchip MCP454X/456X/464X/466X DS22107B](https://ww1.microchip.com/downloads/en/DeviceDoc/22107B.pdf), memory map/Table4-1, address/Table6-2, command/Table7-2 and Read Data section7.5/Figure7-5. The table specifies STATUS=0x05; a contradictory prose reference to 0x04 in section7.5 is not used as the map.
- [Microchip MIC2095/2097/2098/2099 datasheet](https://ww1.microchip.com/downloads/en/DeviceDoc/mic2095.pdf), ordering/EN/FAULT information and MIC2099 current-limit Table2.
- [Pololu #3729 TPS2116 carrier](https://www.pololu.com/product/3729), source selection/MODE/PR1 operation. TPS ST is source-selection telemetry, not a general fault signal.

The MIC2099 documentation references EN/FLT voltage limits to its VIN. The board pulls FLT up to logic VCC; therefore missing VEXT with 3V3 logic present is not automatically a qualified healthy power sequence. Raw signal reporting cannot settle that electrical question. No wiring changes are made by this diagnostic.

## INA219 sampling and failure handling

Official Adafruit INA219 **1.2.3** is pinned. The existing **32 V / 2 A** preset and assumed **0.1 Ω** shunt are retained: calibration0x1000. The working power-chain bus ADC16x configuration is reused and verified as config0x3E1F. Its nominal bus-plus-shunt conversion cycle is about 9.042 ms; software allows20 ms settling without a wait loop.

Every250 ms, the main loop validates config/calibration, reads bus/CNVR/OVF, then shunt/current/power. Power is read last because it clears CNVR. Bus voltage is `(raw >> 3) * 0.004 V`; signed current is `raw * 0.1 mA`, power `raw * 2 mW`, shunt `raw * 0.01 mV`, matching the retained calibration. No offset, clipping or fake zero is introduced. Sequential register reads are not claimed to be a simultaneous latched snapshot.

Sample age means time since the **last accepted register snapshot**. Missing CNVR does not refresh that time. Reads older than1000 ms are labelled STALE and excluded from live measurement output; a failed read invalidates the snapshot immediately. Device/config failures retry every2 seconds without enabling power. No original application's voltage thresholds or power policy are modified: this separate environment never energizes the branch, so it does not attempt a powered voltage-qualification test.

I²C scanning checks one address per main-loop iteration and stops on a bus error instead of declaring unchecked addresses absent. Wire calls are synchronous with a25 ms timeout; no conversion wait, timed load-on delay, serial-input wait or blocking full-address scan loop is used. OFF remains the first command case and requests OE HIGH before EN LOW. Serial/I²C operations have finite latency; this is not a zero-latency protection claim.

## Build, confirm the port, upload, monitor

From the firmware directory in PowerShell:

```powershell
$pio = "$env:USERPROFILE\.platformio\penv\Scripts\platformio.exe"
& $pio run -e power_route_check
& $pio device list
# Confirm the ESP32 programming interface is actually COM14; otherwise substitute its current port.
# Close any Serial Monitor before performing your manual upload:
& $pio run -e power_route_check -t upload --upload-port COM14
& $pio device monitor -e power_route_check --port COM14 --baud 115200
```

`device list` enumerates ports; it does not flash the controller. COM14 is the previously used port, not guaranteed to remain its assignment. Match the ESP32 programming interface/device in that list or Windows Device Manager. The separate VBUS supply cable is not the programming/monitor interface. No filesystem upload is required. Generic IDE upload still targets the unchanged default; select this environment explicitly.

After opening the monitor, press RESET to capture startup. Expected **format**, not a captured hardware result:

```text
POWER_ROUTE_CHECK | MAX DISCONNECTED | Serial115200 | NO ACTIVE USB ROUTES
[startup] Requests: OE41 HIGH -> SELECT40 LOW -> EN6 LOW -> PR1 HIGH; CS12/8/10 HIGH
[limit] UNKNOWN: power_on LOCKED; no pot/EEPROM/current-limit changes
[I2C] SDA4/SCL5 100kHz; scanning 0x08..0x77 one address per loop
...
[scan] ACK 0x2F (expected MCP4561); ACK alone does not identify a device
[scan] ACK 0x40 (expected INA219); ACK alone does not identify a device
[scan] Complete: <actual count> ACK(s)
[MCP4561] 0x2F <actual ACK/error> ...
[INA219] 0x40 <actual ACK/error> ...
[INA219] Initialized 0x40 | CONFIG=0x3E1F CAL=0x1000 | ...
```

ACK/initialized lines appear **only if the hardware actually responds and passes the checks**. Missing devices produce NACK/error messages instead.

## First command and what to send back

Wait about one second after initialization, then type **`status`** and press Enter. Send:

1. The startup banner, scan result and INA initialization/error lines.
2. One entire `--- power_route_check STATUS ---` block, including actual GPIOs, raw ST/FLT, live/invalid INA values and sample age, raw INA words, raw MCP wiper/NV/TCON/STATUS, and the limit-lock line.
3. If readings are missing/stale or a bus error appears, wait2 seconds and send `status` again; include that second complete block and all intervening errors.

Keep the damaged MAX disconnected and the female USB socket empty. Do not send a routing command; none exists. `power_on` is expected to print REJECTED in this build. `power_off` and `route_off` are safe-state requests, not evidence that switching physically succeeded. If a live downstream voltage persists with EN reading LOW, retain that observation rather than substituting zero or assuming that the GPIO proves power is off.

## Commands

| Command | Behavior |
| --- | --- |
| `status` | Requests/readbacks, raw ST/FLT, I²C state, timestamped INA and read-only MCP snapshot |
| `power_on` | Rejected while configuration is unknown; leaves EN LOW and OE HIGH |
| `power_off` | OE HIGH before EN LOW, regardless of sensor availability |
| `route_off` | Request OE HIGH; no route-enable counterpart exists |
| `help` | Commands, measurement points and limitations |

Complete lines accept LF, CRLF or CR; case and surrounding whitespace are ignored. Overlong lines are discarded without an action. No automatic cycling or enabling takes place. Compilation success is not a hardware test result.
