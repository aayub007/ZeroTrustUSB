# Input-voltage review for the 5.40 V diagnostic cutoff

This is a documentation review of the stated inspection wiring, not measured
rail verification or certification of complete boards. Firmware reports this
review at boot and before manual Start. External power stays off at boot.
The configured stop window is 4.40..5.40 V. It does not regulate adapter voltage.

| Board / relevant connection | Documented operating limits | Interpretation |
| --- | --- | --- |
| Current Limit 5 Click MIC2099 input | 2.5..5.5 V | 5.40 V lies within the IC input operating range; board assembly unverified. |
| MCP4561 logic supply | 1.8..5.5 V | Supplied from 3.3 V; do not confuse the logic supply with switched VBUS. |
| INA219 | Sense common-mode 0..26 V; supply 3..5.5 V | Only VIN+/VIN- see VBUS. VCC remains 3.3 V. |
| Adafruit TS3USB30 #5871 | Schematic U2 AP2127K-3.3 input 2.5..6 V; TS3USB30 IC VCC 3.0..4.3 V | Internal IC limit is BELOW 5.40 V, but the board regulates its VBUS input to 3.3 V. This component-based inference does not certify capacitor ratings or the assembled board at 5.40 V. |
| Adafruit MAX3421E #5858 | MAX VCC 3.0..3.6 V; VL 1.4..3.6 V | These logic limits are BELOW 5.40 V. Keep its logic at 3.3 V. Its pin named 5V controls boost enable; it is not an external supply input. No external backfeed qualification established for its USB/boost output. |
| ESP32-S3 | Recommended supply 3.0..3.6 V | BELOW 5.40 V; powered through computer USB and its regulator. External inspection supply must not reach its 3V3/GPIO or be paralleled onto 5Vin. Clone regulator identity/rating is unknown. |
| Plugged USB device | Reference USB operating ceiling 5.25 V | BELOW 5.40 V. No device-specific extended voltage tolerance has been established. A 5.40 V software cutoff does not establish that tolerance. |

No TPS2116 is present or accessed. Other project peripherals are preserved on
disk but not initialized in this focused build. Additional physically connected
loads are outside this reviewed wiring profile. Firmware cannot identify every
board, verify jumper positions, capacitor markings, wiring continuity or whether
another VBUS source bypasses the limiter. In particular, do not parallel the
FeatherWing boost output with the external switched supply.

The requested 5.40 V limit is experimental, not a claim of conservative margin
for every connected device. A regulated nominal 5 V supply within the USB range
remains the intended source. Physical current protection remains nominal and
unmeasured. FLT shutdown, 4.40 V undervoltage, volatile wiper239 readback, PORT1,
and data-off-before-power-off shutdown are retained.

## Primary sources

- [MIC2099 operating range and Table 2](https://download.mikroe.com/documents/datasheets/MIC2099_datasheet.pdf)
- [Current Limit 5 v101 schematic](https://download.mikroe.com/documents/add-on-boards/click/Current_Limit_5_click/Current_Limit_5_click_v101_Schematic.PDF)
- [MCP4561 datasheet](https://ww1.microchip.com/downloads/en/DeviceDoc/22107B.pdf)
- [INA219 datasheet](https://www.ti.com/lit/ds/symlink/ina219.pdf)
- [Adafruit TS3USB30 board design](https://github.com/adafruit/Adafruit-TS3USB30-PCB)
- [AP2127 input operating range](https://www.diodes.com/assets/Datasheets/AP2127.pdf)
- [TS3USB30 recommended conditions](https://www.ti.com/lit/ds/symlink/ts3usb30.pdf)
- [MAX3421E recommended conditions](https://www.analog.com/media/en/technical-documentation/data-sheets/MAX3421E.pdf)
- [FeatherWing pin functions](https://learn.adafruit.com/adafruit-usb-host-featherwing-with-max3421e/pinouts)
- [ESP32-S3 recommended conditions](https://www.espressif.com/sites/default/files/documentation/esp32-s3_datasheet_en.pdf)
- [USB operating-voltage reference, Table 1](https://www.analog.com/en/resources/technical-articles/usb-battery-charging-overview--maxim-integrated.html)
