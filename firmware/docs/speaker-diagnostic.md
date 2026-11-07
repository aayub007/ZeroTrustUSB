# Standalone PAM8302 beep test

`speaker-diagnostic` builds only `src/speaker_diagnostic.cpp`. The working RFID,
TFT, light and dashboard firmware remains in `src/main.cpp`; its default
environment is unchanged. Neither main.cpp nor speaker_feedback.cpp is compiled
into the diagnostic, and the vendored PWM audio library is explicitly ignored.
There is no WAV playback, filesystem mount, Wi-Fi, authorization or application
audio timer interrupt. Only hardware LEDC drives GPIO16.

The installed Arduino-ESP32 version is 2.0.17. The test uses its ledcSetup()
channel API and the bundled IDF LEDC channel/duty/stop calls with checked return
codes. S3 low-speed channel0/timer0 generates 800 Hz, at 10-bit resolution with
standard square-wave duty512/1024 after the first quiet16/1024 test was reported
inaudible. Turn the amplifier trimmer down before this stronger test. Duty is not
a calibrated loudness setting. A software
millis() schedule now starts a two-note test every 3000 ms: 800 Hz for 200 ms,
a 100 ms quiet gap, then 1200 Hz for 200 ms. It drives the output LOW
between notes and sequences; setup waits 500 ms for Serial but never waits for a USB host.
The 50% duty already maximizes the square wave's fundamental at the fixed GPIO
voltage; increasing duty beyond it is not a way to increase volume. This test
changes the sound pattern, not its voltage. A trimmer that requires lifting to
make contact still needs physical inspection; software cannot repair that contact.
Each attempt, start/stop and setup/output error is printed at115200 baud.

Use the supplied wiring: GPIO16 -> PAM A+; A- and amplifier GND -> common ground;
SD physically tied to ESP32 3V3; amplifier VIN -> separate regulated external5V;
speaker only between OUT+ and OUT-. Keep the external positive supply away from
ESP32 5Vin during computer-USB upload/testing. The amplifier's separate5V supply
and common ground are required; SD is not controlled by a firmware GPIO.
Start with the onboard volume trimmer low and raise it gently during the short
bursts. Do not force its end stops. This remains a temporary direct-GPIO tone
test; it does not validate a PWM reconstruction filter for later voice playback.

Close Serial Monitor and upload:

```powershell
& "$env:USERPROFILE\.platformio\penv\Scripts\platformio.exe" run -e speaker-diagnostic -t upload --upload-port COM14
& "$env:USERPROFILE\.platformio\penv\Scripts\platformio.exe" device monitor -e speaker-diagnostic --port COM14 -b 115200
```

No filesystem upload is needed. Existing LittleFS and NVS records are retained.
To stop the repeated diagnostic and restore normal firmware, close the monitor
and upload the existing environment:

```powershell
& "$env:USERPROFILE\.platformio\penv\Scripts\platformio.exe" run -e esp32-s3-devkitc-1 -t upload --upload-port COM14
```

Successful build, upload, Serial attempts, LEDC setup or duty readback do not
prove audible sound. Hearing the beep must be confirmed by the user before
restoring or adding WAV playback/approval sounds.
