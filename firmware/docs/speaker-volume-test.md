> Extended with buffered WAV playback and PCM volume; see speaker-wav-test.md. Pulse-width tone-only details below describe the earlier build.

# Speaker volume dashboard

Current main.cpp serves a small speaker-test page directly from firmware.
Connect to the existing ZeroTrustUSB AP, open http://192.168.4.1 and use the
existing dashboard credentials in include/secrets.h. No password is logged.
No filesystem upload or Internet connection is required. Existing data/index.html
and other project sources are preserved; this focused build does not serve the
old full inspection dashboard or initialize its peripherals.

Slider0..100%, Mute/Unmute and Beep now control the physical speaker onGPIO16.
The800Hz/200ms beep repeats every3seconds. Initial volume25%, not persisted.
The amplifier trimmer sets maximum loudness;100% matches the original50% duty
square-wave tone. This is pulse-width control of a tone, with approximate
perceived loudness and changing harmonics, not amplitude control of WAV audio.
Zero or mute sets PWM duty0. Playback never overlaps, and Beep now cannot extend
an active burst. Dashboard handlers require existing credentials; mutation also
requires a custom same-origin request header. Server validates integer volume0..100.
No Wi-Fi/dashboard passwords are sent to browser JavaScript or stored in data/.

Build environment esp32-s3-devkitc-1 uses Arduino-ESP32 2.0.17, core WiFi/WebServer
and LEDC. No external audio library, filesystem or USB host is used.

Backup: backups/before-speaker-volume-20261031-225219/.

Validation: final build and COM14 upload succeeded. RAM45164bytes, flash755581bytes.
Embedded dashboard JavaScript syntax check passed. Startup log
.pio/speaker-volume-startup.log confirms AP ZeroTrustUSB at192.168.4.1 and
speaker READY800Hz, repeated beeps with25% software volume and OFF gaps.
The computer could not reach192.168.4.1, so authenticated browser/API operation
and audible volume changes remain for phone testing. No filesystem upload.
Serial capture ended and released COM14.

