> Authorization event behavior is now defined in [authorization-workflow.md](authorization-workflow.md): pending plays one brief tone; granted, denied and fault clips follow the shared state machine. Earlier event descriptions below are historical; audio wiring/player instructions still apply.

# PAM8302 buffered WAV alerts and first speaker test

Implemented for the existing esp32-s3-devkitc-1 environment: Espressif32 7.1.3,
Arduino-ESP32 2.0.17 / IDF 4.4. ESP32-S3 has no classic ESP32 analog DAC.
The pinned, locally vendored [Espressif PWM audio driver](https://docs.espressif.com/projects/esp-iot-solution/en/release-v2.0/audio/pwm_audio.html)
supports S3 and uses a Timer Group ISR, LEDC and a PCM ring buffer.
See lib/esp_pwm_audio/README.md for provenance and the small port patches.

## Existing hardware and resources

All GPIOs remain unchanged: SPI MOSI11/MISO13/SCK12; TFT CS6/DC5/reset=-1;
RFID CS8/RST7; MAX3421E CS10/IRQ9/**RST4** (actual existing reset handling);
I2C SDA17/SCL18; NeoPixel42; insertion switch2; audio16.
The MAX's existing delayed reset/startup and shared SPI ownership are preserved.

| PAM8302 | Connection |
| --- | --- |
| VIN | Separate external regulated +5 V, powering the amplifier |
| GND | External supply GND and ESP32 GND, all common |
| SD | ESP32 3V3 |
| A- | Common GND |
| A+ | GPIO16 directly for the initial brief tone test; filtered signal for voice |
| Output + and - | Speaker + and - only; neither output goes to GND |

The computer USB currently powers the ESP32. The separate +5 V goes to the
amplifier VIN, **not ESP32 5Vin**. These are separate positive supply rails with
common ground; keep external power disconnected from ESP32 5Vin for computer
USB upload/Serial testing. Do not apply 5 V to GPIO16, 3V3, SD or audio inputs.
Power off before altering wiring. Adafruit's inputs already have 1 uF AC-coupling
capacitors; its output is bridge tied. [Adafruit pinouts](https://learn.adafruit.com/adafruit-pam8302-mono-2-5w-class-d-audio-amplifier/pinouts).

The player exclusively reserves low-speed LEDC channel0/timer0 and Timer Group1 /
timer0. No other active project module uses LEDC or Arduino tone(). NeoPixel uses
its existing RMT implementation. No USB, SPI or sensor interrupt is reassigned.
Future changes must not allocate these audio resources again.

## First test and trimmer minimum

Upload both firmware and LittleFS below. Sign into the existing dashboard at
http://192.168.4.1/ from the ESP32 AP. Open **Physical speaker test** and use
**Test Tone (200 ms)** first. It generates one nominal 1 kHz sine burst, with
10 ms fades and low software gain. It does not loop or play automatically at boot.
The tone does not require a WAV file; the worker must still initialize successfully.

Keep the trimmer at its current minimum. If its direction is unknown, do not assume
clockwise or counterclockwise means minimum. With short manual tone presses,
make tiny adjustments toward the quieter direction; mark the quiet endpoint MIN.
Stop if the level is unexpectedly high and turn it back down. Never force a stop.
A muted endpoint will produce no audible tone; raise it slightly to hear the test.
The position depends on the actual board/pot orientation.

Direct GPIO-to-A+ is only a temporary brief tone-test arrangement. PWM contains
an ultrasonic carrier even at low software audio gain. Before repeated tests or
recorded voice playback, install the reconstruction filter/attenuator below.
Neither a successful firmware build nor a 'playing' dashboard label proves that
sound is audible. No microphone or amplifier-presence feedback is installed.

## Proposed voice reconstruction filter / PCB wiring

The configured PWM is 10 bit, nominal **78 kHz**; the actual LEDC frequency is
reported in /api/state.speaker.carrierHz (clock quantization may differ slightly).
PCM is mono 16 kHz. Use two isolated RC stages for approximately 3.1 kHz overall
voice bandwidth, followed by a conservative attenuator:

```text
GPIO16 -- R1 1.00 kohm -- N1 --> MCP6002 buffer A
                         |
                      C1 33 nF
                         |
                        GND

buffer A OUT -- R2 1.00 kohm -- N2 --> MCP6002 buffer B
                                |
                             C2 33 nF
                                |
                               GND

buffer B OUT -- R3 22 kohm -- N3 --> PAM8302 A+
                             |
                          R4 2.2 kohm
                             |
                            GND
PAM8302 A- ------------------ GND
```

Use one dual **MCP6002**, powered from ESP32 3V3 and common GND. Each amplifier
is a unity-gain follower: its node N1/N2 goes to non-inverting (+) input, and its
output connects directly to its own inverting (-) input. For MCP6002 PDIP/SOIC-8:
VDD8=3V3, VSS4=GND, A+3=N1, A-2=AOUT1; B+5=N2, B-6=BOUT7.
Place a 100 nF ceramic directly across pins8/4 and a 1 uF ceramic nearby.
Use 1% resistors and stable 33 nF capacitors (C0G/film preferred). Keep audio return
and wiring short, away from USB/SPI; retain the board's AC coupling, SD and power
wiring above. Do not connect GPIO16 directly to A+ in parallel with this filter.

Each buffered pole has fc=1/(2*pi*1000*33nF)=4823 Hz; the two-pole cascade has
about -3 dB at3104 Hz and **-48.4 dB at78 kHz**, before divider attenuation.
R3/R4 gives nominal 1/11 signal gain unloaded; the PAM input loads it further.
The buffers prevent the second RC from changing the first pole. The MCP6002 is
a rail-to-rail device suitable for 3.3 V unity-gain buffering; see its
[Microchip datasheet](https://ww1.microchip.com/downloads/aemDocuments/documents/MSLD/ProductDocuments/DataSheets/MCP6001-1R-1U-2-4-1-MHz-Low-Power-Op-Amp-DS20001733L.pdf).
These are calculated design values, not measured hardware results. Validate
carrier residue, loudness, startup/stop clicks and stability before final PCB release.
SD tied high means software cannot guarantee click-free amplifier power-up/mute.

## Files, conversion and filesystem

The supplied originals were found under these longer names and archived byte for
byte in audio-originals/, outside the uploaded data/. SHA256 records are in
audio-originals/conversion.json. FFmpeg/SoX were unavailable. Conversion actually
ran using scripts/prepare_audio.py: stereo average to mono, 64-tap Blackman-windowed
sinc antialias filtering/resampling (7.2 kHz cutoff), PCM16 little endian at16000 Hz.
No external Python packages were required. Re-run exactly in PowerShell:

```powershell
& "$env:USERPROFILE\.platformio\penv\Scripts\python.exe" scripts/prepare_audio.py
```

| Original archive name | Uploaded path | Seconds | Bytes |
| --- | --- | ---: | ---: |
| fahhhhhhhhhhhhhh.wav | /audio/fah.wav | 1.92725 | 61,716 |
| nope-meme-sound-effect.wav | /audio/nope.wav | 1.11456 | 35,710 |
| meme-okay-lets-go.wav | /audio/approved.wav | 7.91800 | 253,420 |

The real partition table has a1572864-byte LittleFS partition (legacy label spiffs)
at0x670000. No partition layout was changed. The built image contains the existing
HTML, gzip and CSP plus all three WAVs:572200 bytes of file payload total,
350846 of those audio. Metadata consumes additional space; buildfs succeeded in
the unchanged1.5 MiB partition. LittleFS.begin(false) is retained: no auto-format.
Uploading a filesystem image replaces that partition's content; the packaged
dashboard is included and NVS card/settings storage is a separate partition.

## Playback and event policy

One priority1/core0 worker owns all file/PWM operations and an8192-byte buffer
(approximately256 ms PCM16 mono). Main-loop requests use one overwrite slot:
a new command interrupts the current sound, latest pending command wins, no
overlap or accumulating queue. Writes use small blocks and10 ms waits; sample
output occurs in the driver's16 kHz ISR, never in an application blocking loop.
Filesystem reads and waveform generation are in the worker, never the ISR.
Software gain starts at **1/16 (6.25%)**, plus the hardware trimmer/divider.
The driver's volume(-15) means this linear factor, not -15 dB.

The WAV parser scans RIFF chunks, handles odd padding/metadata, and validates
bounds, PCM format, mono16000 Hz/16-bit, block alignment and nonempty data. It
does not assume a44-byte header. Missing/unsupported/truncated files produce
Serial [audio] errors and dashboard errors, never fake playback. Finish, Stop,
preemption and failure pause/flush the driver and drive GPIO16 idle LOW. Brief
switching transients remain a hardware test item because SD is permanently high.

| Actual event / transition | Clip |
| --- | --- |
| Wrong/unregistered card or employee attempting new-USB enrollment | nope once |
| New fault/denial (light/tamper/reader, USB host loss, system enrollment failure, dashboard denial) | fah once |
| Access changes from not granted to granted through existing USB/card policy | approved once |
| Waiting/yellow, admin/blue recognition alone, employee recognition alone | Silent |
| Unchanged red state, unchanged approval, unchanged held card, ordinary unplug | Silent |

Fresh wrong-card events suppress generic fah for that same event. Existing RFID
debounce is unchanged: four absent120 ms polls release a held card, then a new tap
can alert again. Approval revocation interrupts any active/pending approval clip.
The existing authorization checks remain authoritative; employee recognition
never enrolls a new USB. Existing USB access is still simulation-only: no new
physical PC USB route/power disconnect mechanism is claimed.

## Dashboard and upload

Physical speaker test has Test Tone, Play Fah, Play Nope, Play Approved and Stop.
All use the existing administrator session and same-origin request protections
on POST /api/audio/control. Allowed actions: tone/fah/nope/approved/stop.
Manual playback never grants USB access, registers a USB, or changes USB routing.
The UI disables controls without fresh authenticated telemetry; missing file
buttons are disabled while tone/Stop remain available. Selected filename,
worker state and missing/unsupported errors are displayed. These buttons operate
the physical speaker, not browser audio. Telemetry playbackVerified remains false.

Close Serial Monitor first. From this firmware directory, run in PowerShell:

```powershell
& "$env:USERPROFILE\.platformio\penv\Scripts\platformio.exe" run -e esp32-s3-devkitc-1 -t upload
& "$env:USERPROFILE\.platformio\penv\Scripts\platformio.exe" run -e esp32-s3-devkitc-1 -t uploadfs
& "$env:USERPROFILE\.platformio\penv\Scripts\platformio.exe" device monitor -b 115200
```

Both uploads are required. Firmware contains the player/API/events; LittleFS
contains the updated dashboard and audio. They have been built, **not uploaded**.
If port selection fails, use device list then add --upload-port COMx to each
upload and --port COMx to monitor, substituting the actual port.

## Validation

Software checks completed: actual firmware build, unchanged-partition buildfs,
RIFF parser malformed/chunk/padding tests against the firmware's parser, event
priority/held-state/new-tap assertions, original/output hash and duration checks,
resampler12 kHz alias rejection (-83.5 dB in the synthetic check), authenticated
mock-API Chrome dashboard regression including speaker buttons and USB state
preservation. Browser mocks do not test the hardware or firmware HTTP execution.

On hardware, first hear the200 ms tone at low trim. Stop and correct wiring if
inaudible; a playing label is not proof. Install the filter before voice testing.
Then test each file and Stop during approved.wav. During its8-second playback,
confirm USB enumeration/polling, deliberate RFID taps, TFT, sensor Serial output
and Wi-Fi dashboard remain responsive. Check wrong-card nope only, new fault
fah only, waiting silent, admin/employee recognition alone silent, actual grant
approved once, held card no repeats, remove/retap new event, revocation stopping
stale approval, and missing/bad file error with quiet output. Power-cycle and
confirm no continuous boot tone or automatic clip loop. Audibility, carrier
filtering, supply behavior, exact stop latency and task timing remain unverified
until tested on the actual device. No hardware upload or physical test was run.
