# Isolated PAM8302 speaker diagnostic

Environment **`speaker`** compiles only `Test-Codes/Speaker/main.cpp`. It excludes the main application and existing PWM-audio driver. Dashboard, credentials, saved records, previous component tests and existing board/USB/upload/Serial settings remain unchanged. The default remains `tps2116`; select `speaker` explicitly. No Wi-Fi, filesystem, WAV playback or other module is initialized.

## Current physical wiring

| Connection | Destination |
|---|---|
| ESP32 GPIO15 | Existing 1 kohm series resistor, then PAM8302 A+ |
| A- | Common GND |
| SD | ESP32 3V3, physically tied high; no GPIO control |
| VIN | External regulated 5 V |
| Amplifier GND | External supply negative and ESP32 GND |
| Speaker | Across OUT+ and OUT-; **neither output grounded** |

The schematic's **33 nF input filter capacitor is absent**. All other modules are disconnected. The amplifier may have its separate external supply with common ground; keep that +5 V off ESP32 5Vin while computer USB powers the ESP32.

## Continuous tone and Serial volume

Startup remains silent. Send **`tone`** to run a continuous **1 kHz** tone until **`stop`**. `beep` and `sequence` retain their short automatic completion. No Wi-Fi/dashboard or physical button is added.

Use **`volume 25`**, **`volume 50`**, etc. for live adjustment, **`+`** / **`-`** for 25-percentage-point steps, and **`s`** or **`volume`** to print mode/volume/status. **`volume 0`** requests zero duty/no carrier but retains the selected playback mode; raising volume can resume a continuous tone. **`stop`** cancels it completely.

Volume starts at **25%**, the previous +/-1 count modulation. The range 0..100 is relative to a capped **+/-4 of 256 count** maximum, not full-scale GPIO audio or calibrated acoustic loudness. Amplitude is rounded to whole 8-bit duty counts, so adjustment is coarse: approximately 0..12%=0 counts, 13..37%=1, 38..62%=2, 63..87%=3, 88..100%=4. Current effective amplitude is printed. The duty bias tracks twice the effective amplitude, preserving the existing 2-count bias at startup volume. Maximum duty range is 4..12/256 counts; no full-swing audible square-wave substitute is used. Changing volume may cause clicks with the missing filter, and carrier pulses themselves remain rail-to-rail. Start with the trimmer low and adjust gradually.

## Playback and verified APIs

The installed core is **Arduino-ESP32 2.0.17**. Its local `esp32-hal-ledc.h/.c` supports the channel-based `ledcSetup(channel, frequency, bits)`, `ledcAttachPin(pin, channel)` and `ledcWrite(channel, duty)` APIs. This test deliberately targets that API and stops compilation if the core's major version changes. No classic ESP32 DAC is assumed; ESP32-S3 uses GPIO15 PWM here.

The previous **78,125 Hz / 10-bit** request assumed an 80 MHz carrier source. In the installed ESP32-S3 SDK, `soc/ledc_caps.h` defines `SOC_LEDC_SUPPORT_XTAL_CLOCK`, so this Arduino core's `LEDC_DEFAULT_CLK` is **LEDC_USE_XTAL_CLK**, not APB. With a 40 MHz crystal, the old request requires divider `40,000,000 / (78,125 * 1024) = 0.5`, below the hardware's minimum divider of 1. That explains the reported unachievable-frequency/resolution setup failure. The new **40 kHz / 8-bit** request needs divider **3.90625** at 40 MHz and is achievable. The 1 kHz beep frequency and 8 kHz sample update rate are separate from this PWM carrier.

Startup prints the core-selected clock policy, software-reported XTAL/APB frequencies, requested and returned carrier, and resolution even if setup fails. On success it also reads the ESP32-S3 LEDC clock-selector register (mapping verified in the installed `hal/ledc_ll.h`) and `ledc_get_freq` without changing the clock. The driver query is used because Arduino's `ledcReadFreq` intentionally returns zero when duty is zero. These are software/hardware-register readbacks, not scope measurements. Actual runtime initialization still needs testing after upload.

Configuration:

- LEDC channel 0/timer 0, **8-bit PWM**, carrier requested at **40,000 Hz**. Startup reports requested/returned frequency, resolution, hardware-selected clock source and driver frequency readback. A zero return, readback mismatch or >1% frequency error leaves playback disabled and GPIO15 LOW. `ledcAttachPin`/`ledcWrite` return void, so physical output is not claimed verified.
- An **ESP timer task** updates samples every **125 microseconds** (8 kHz nominal). This is task dispatch, not an ISR: the installed Arduino `ledcWrite` is not marked IRAM-safe. No blocking main-loop sample generator or delay-based sound sequence is used. Timing/jitter have not been scope measured.
- At the initial 25% volume, the tone is a small quantized sine modulation of **+/-1 count** around **2/256 duty**, giving a 1..3 count range at full envelope. These are the previous 10-bit ratios rescaled to 8 bits; the ordinary half-scale midpoint would be 128 but is intentionally unused to avoid a 1.65 V average on/off step. Signed rounding preserves both small positive and negative samples. An ideal reconstructed signal at this starting volume would be about **25.8 mV peak-to-peak**, assuming 3.3 V GPIO levels; the capped maximum is about 103.1 mV peak-to-peak. These are calculated, not measured, and are **not** the actual unfiltered GPIO pulse amplitude.
- The waveform still consists of rail-to-rail pulses. **Low duty alone does not guarantee quiet acoustic output**; carrier feedthrough, amplifier gain/trimmer, input filtering, supply and speaker all matter. The amplitude is capped. `beep` and `sequence` have duration limits; explicitly requested `tone` continues until `stop`.
- Tone envelopes ramp over **10 ms** at each end. This reduces abrupt average-voltage changes but does not guarantee pop/noise suppression with the missing analog filter.
- `beep`: **1000 Hz**, **150 ms**, then zero duty/no carrier.
- `sequence`: **1000, 1200, 800 Hz**, each **150 ms**, with **150 ms silent gaps**; total **750 ms**, then zero duty.
- `tone`: **1000 Hz continuously until stop**, with a startup ramp and live Serial volume adjustment. No automatic continuous sound at boot.
- Idle/startup/completion uses duty **0**, not a continuous carrier. No timer is started automatically at boot. SD remains physically high, so this is signal silence, not amplifier shutdown/mute. The amplifier may still have its own hiss/noise.

The timer callback enforces elapsed-time playback completion independently of main-loop Serial processing. It uses a short shared critical section around state/output writes to prevent a stale sample restoring sound after `stop`. Serial logs occur outside the callback/critical section. New playback replaces previous playback; there is no queue or overlap. Missed timer samples are skipped rather than emitted in a catch-up burst. Extreme scheduler delays can affect waveform timing; no hard real-time/acoustic latency guarantee is claimed.

## Missing filter limitation

The absent 33 nF capacitor means the intended input PWM reconstruction filter is incomplete; the 1 kohm series resistor alone is not that filter. PWM carrier/harmonics, clicks, distorted tones or weak sound may remain. PAM8302's filterless **speaker-output** design does not establish that an unfiltered ESP32 PWM **input** is clean. This test does not verify the complete schematic audio circuit, sound quality, calibrated loudness or speaker power. Do not label the amplifier defective merely from this incomplete-filter test.

Start the amplifier's onboard trimmer at its minimum-volume setting and raise it gently only as needed. Do not assume a particular turning direction or force it past its stops. No audibility or noise improvement is claimed until you listen.

## Build/upload/Serial Monitor

From the firmware directory in PowerShell:

```powershell
$pio = "$env:USERPROFILE\.platformio\penv\Scripts\platformio.exe"
& $pio run -e speaker
& $pio run -e speaker -t upload --upload-port COM14
& $pio device monitor -e speaker --port COM14 --baud 115200
```

Close other Serial Monitors before upload. No filesystem upload is needed. Upload replaces the running firmware without formatting/erasing stored dashboard data. Opening a monitor alone does not select/upload this program. Press RESET after opening the monitor to capture startup; Ctrl+C closes it.

Expected startup is no scheduled sound and PWM duty zero, plus wiring/core/carrier information. Complete-line commands (Enter; LF/CR/CRLF accepted):

| Command | Action |
|---|---|
| `beep` | One short 1 kHz low-modulation tone, then silence |
| `sequence` | Three short tones with pauses, then silence |
| `tone` | Continuous 1 kHz until stop |
| `volume N` | Set relative volume 0..100; applies live |
| `+` / `-` | Increase/decrease by 25 percentage points, bounded 0..100 |
| `s` / `volume` | Print playback/volume/effective amplitude |
| `stop` | Cancel any tone/sequence promptly and request zero duty |
| `h` | Help |

Try `beep` first, then `tone`. Use `volume 25`, `+`, `-`, `volume 0` and `stop`. `stop` cancels even while muted. `sequence` remains a short three-tone check. Logs report that output was scheduled/stopped, **not** that sound was physically produced. No automatic boot beep, automatic looping or file access occurs.

Reference: [Adafruit PAM8302 amplifier inputs, trimmer, SD and bridge-tied speaker outputs](https://learn.adafruit.com/adafruit-pam8302-mono-2-5w-class-d-audio-amplifier/overview). API verification used the installed Arduino-ESP32 2.0.17 core and ESP timer headers.
