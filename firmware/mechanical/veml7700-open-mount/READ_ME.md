# Open four-post VEML7700 lid mount

This revision supersedes the sensor hood/backing/optical-seal versions. It keeps the ZeroTrustUSB enclosure, display and other components, and changes only the VEML7700 mounting arrangement.

- Four posts are integral with the removable lid. There is no separate printed sensor box, cover or bracket.
- The sensor's component face points down into the enclosure. Its broad sensing face is exposed to the enclosure interior.
- The five-pin header points down and remains accessible. Both STEMMA QT connectors are uncovered and accessible.
- Source PCB outline: 25.4 × 17.78 mm; thickness 1.57 mm assumed. Source four mounting holes: diameter 2.5 mm; local coordinates (2.54,2.54), (22.86,2.54), (2.54,15.24), (22.86,15.24) mm. [Adafruit source PCB](https://github.com/adafruit/Adafruit-VEML7700-PCB).
- Four integral posts: 4 mm outside diameter, 1.6 mm blind pilots, 9.5 mm long. Nominal M2 × 6 mm screws enter from below, through the PCB, providing approximately 4.43 mm engagement. Screw fit depends on print/material; verify before assembly.
- Five-pin pitch: 2.54 mm. Header and female plug are nominal editable references, not exact purchased-part CAD. Check the actual connector and wire dimensions. Lift the lid before unplugging.
- The component-face-down rotation mirrors source X coordinates. Do not infer the electrical pin order from the former top-facing assembly. Follow the breakout's actual VIN, 3Vo, GND, SCL, SDA silkscreen and the existing project wiring. No connections, GPIO assignments, schematic, electronics PCB or firmware were changed.

Only print `PRINT_Base_mm.stl` and `PRINT_Lid_mm.stl`, in millimetres at 100% scale. The four sensor posts print as part of the lid. Do not print electronic models, screws or connector references. The base and removable lid remain separate parts and can share a printer build plate if space permits.

The original optical hood/channel/base occluder features are suppressed in the editable history. Old tape/backing/mask references are hidden for rollback, excluded from the working assembly and exports. No optical isolation is claimed; the user will account for ESP32/RGB light. Existing firmware is unchanged.

The full editable assembly is in `ZeroTrustUSB_VEML7700_OpenMount_EDITABLE.f3d`; STEP files contain the printable components. The backup named `BEFORE_Open_Mount.f3d` preserves the prior version. The enclosure remains 150 × 120 × 76 mm externally.
