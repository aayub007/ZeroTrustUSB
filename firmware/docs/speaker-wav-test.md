# WAV playback in the speaker dashboard

Extends the existing temporary speaker-test dashboard in main.cpp. The original
full data/index.html is unchanged. Connect to ZeroTrustUSB, open192.168.4.1 and
use the existing login. Added Play Fah / Play Nope / Play Approved / Stop and
Pause/Resume repeating beep. Playing a file or manual tone pauses the repeating
beep; press Resume to restore it. Nothing approves USB or initializes USB hardware.

Existing data/audio/fah.wav (1.927s), nope.wav (1.115s), approved.wav (7.918s)
are already mono16000Hz signed PCM16. No conversion/replacement was performed;
archive hashes and conversion tests passed. Originals remain in audio-originals/.
Proper RIFF chunk parsing is reused from include/wav_reader.h, not a44byte-header
assumption. Missing/unreadable/unsupported files show per-file errors and disable
that play button; missing LittleFS does not disable the manual tone test.
LittleFS.begin(false) never formats a failed mount.

One FreeRTOS worker owns GPIO16 and the existing Espressif PWM player. No second
Arduino tone/LEDC driver runs concurrently. Main application only queues bounded
requests (one overwrite slot); Stop interrupts, drains are bounded, and output is
quiet after completion or failure. PCM is buffered at16kHz with10bit PWM carrier;
volume25% initially,0..100 PCM gain, mute supported. Signed PCM arithmetic preserves
negative samples.64ms ring buffer plus one sample block means gain/mute changes
have a short buffered delay. One voice at a time. No boot WAV/autolooping files.
The800Hz200ms periodic test tone remains available through the same audio engine.
The speaker waveform now uses high-rate PWM reconstruction; hearing the earlier
square-wave beep does not verify speech quality. The amplifier trimmer still sets
maximum gain; start low. Actual sound quality requires user confirmation.

## Build / upload

ESP32 must be powered by computer USB only; external5V must not feed ESP32 5Vin
or the USB load circuit. PAM8302 may use its separate5V supply with shared GND.
Close Serial Monitor. From firmware/:

```powershell
& "$env:USERPROFILE\.platformio\penv\Scripts\platformio.exe" run -e esp32-s3-devkitc-1
& "$env:USERPROFILE\.platformio\penv\Scripts\platformio.exe" run -e esp32-s3-devkitc-1 -t uploadfs --upload-port COM14
& "$env:USERPROFILE\.platformio\penv\Scripts\platformio.exe" run -e esp32-s3-devkitc-1 -t upload --upload-port COM14
& "$env:USERPROFILE\.platformio\penv\Scripts\platformio.exe" device monitor --port COM14 --baud 115200 --dtr 0 --rts 0
```

Use --baud 115200 --dtr 0 --rts 0 (with spaces) for the monitor arguments.
Filesystem upload writes the existing data tree, including unchanged dashboard
files and3WAVs. Partition layout is unchanged: LittleFS0x180000 bytes (1.5MiB),
source data597090 bytes. No automatic formatting or EEPROM writes.
Backup: backups/before-speaker-wav-20261031-230139/.

Validation: firmware build passed, RAM45336bytes, flash802117bytes. Filesystem
build and upload passed. Audio archive/conversion test passed; linked PWM ISR
IRAM audit passed; embedded JavaScript syntax passed. Filesystem fits existing
partition. Further upload/startup results recorded below.


Both filesystem and firmware uploads to COM14 succeeded. Startup capture:
.pio/speaker-wav-startup.log. LittleFS mounted with626688/1572864bytes used,
PWM worker ready, AP ZeroTrustUSB at192.168.4.1. Repeated800Hz tone requests
completed and returned GPIO16 quiet; no WAV parse/missing-file errors or reboot
appeared. WAV-button operation and audible WAV quality still require phone/user
testing; files were not automatically played. Serial capture released COM14.
