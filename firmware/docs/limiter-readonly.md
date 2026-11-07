# Current Limit 5: read-only register diagnostics

The diagnostic module itself remains read-only and captures startup values.
Current firmware subsequently applies the explicitly authorized VOLATILE nominal
500mA target (volatile code 239) in main.cpp; see controlled-usb-inspection.md. The original raw
snapshot is retained and is not relabelled as a current wiper measurement.

No bench-verified current-limit setting or voltage acceptance interval exists.
These values remain unverified. Read-only diagnostics require only the initialized
shared SDA17/SCL18 bus and completion of the existing scan, not a voltage interval.
EN48 stays LOW, TS3USB30 OE14 HIGH and S15 LOW. Inspection Start stays blocked.

The user's intended path is limiter VOUT+ -> INA219 VIN+ -> INA219 VIN- -> front
USB socket V and TS3USB30 5V. VIN- is the intended switched-VBUS sense point;
physical continuity has NOT been meter-verified. Do not infer isolation from this
description or a voltage reading. Any independent VBUS source must be checked.

## Sources and transactions

- [Official Click schematic v101](https://download.mikroe.com/documents/add-on-boards/click/Current_Limit_5_click/Current_Limit_5_click_v101_Schematic.PDF)
- [Microchip MCP4561 family DS22107B](https://ww1.microchip.com/downloads/en/DeviceDoc/22107B.pdf), Tables 4-1/7-2, registers 4-1/4-2 and section 7.5
- [Manufacturer-linked MIC2099 datasheet](https://download.mikroe.com/documents/datasheets/MIC2099_datasheet.pdf), page 18 equations 4/5 and Table 2

The observed 0x2F responder is a candidate MCP4561. Schematic U2 is MCP4561T-502E/MF,
nominal 5 kohm, with A0 tied HIGH. ACK/register patterns do not provide unique chip
identification. The firmware never sets a wiper or sends a nonvolatile write,
increment/decrement, high-voltage command or general call.

Each transaction sends only `(register << 4) | 0x0C` (READ command), followed by
repeated START and a two-byte read, then STOP. The address-phase I2C write bit
does not make this a setting-write operation. Read commands are:

| Register | Command | Purpose |
| --- | --- | --- |
| 0x00 | 0x0C | Current volatile wiper 0 |
| 0x02 | 0x2C | Saved nonvolatile wiper 0, read only |
| 0x04 | 0x4C | TCON terminal connections/shutdown/general-call bit |
| 0x05 | 0x5C | STATUS: EEPROM activity, wiper lock, write protection |

Serial prints complete raw16 and masked data9 values. Dashboard preserves partial
successful raw reads; failures are null, never substituted with zero. Wiper codes
must be within 0..256. STATUS reserved bits and EEPROM-busy state are checked.
No high-voltage unlock is attempted if a normal read fails. Readback alone never
marks a limiter setting, voltage criterion, physical wiring or protection verified.

## Nominal calculation, not calibration

Schematic R7 is 0 ohm; P0A feeds ILIMIT, while P0W and P0B are tied to ground.
For connected normal TCON terminals and wiper code N:

```
Rtop    = RAB * (256-N)/256
Rbottom = RAB * N/256
Rlimit  ~= Rtop + (Rbottom || Rw) + R7
Ilimit  = CLF / Rlimit
```

This ladder model accounts for B and W being externally shorted. The nominal
assumptions are RAB=5000 ohm, Rw=75 ohm (typical at 5 V / 25 C), R7=0, all
resistor-0 terminal bits connected and R0HW=1. Actual RAB tolerance, wiper/contact
resistance, supply, temperature and populated board revision are unverified.
The firmware does not estimate resistance for unsuitable TCON/status/wiper data.

CLF varies with the intended current; 215 V is the datasheet's typical 1.1 A
example, NOT a universal constant. Firmware optionally interpolates only between
the MIC2099 Table 2 nominal Rlimit/Ilimit pairs (195..1920 ohm, 1.1..0.1 A).
This is an approximate table estimate, not measured current, a programmed
setpoint, an acceptance threshold or proof of protection. Outside this interval
it reports no current estimate and does not extrapolate.

## Running

Build/upload commands are in docs/usb-inspection-test.md. No hardware upload is
implied by a successful build. After upload, reads run once after the I2C scan,
without Serial typing. Open Serial at 115200 and reset to capture
`[limiter read-only]` lines. The dashboard shows the same raw values. Read-only
diagnostics remain available while powered USB inspection is blocked.
