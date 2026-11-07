# Vendored Espressif PWM audio

Source: [Espressif esp-iot-solution](https://github.com/espressif/esp-iot-solution/tree/4c185bab65eb1ece255c77805c8dc354e9215cb5/components/audio/pwm_audio),
commit `4c185bab65eb1ece255c77805c8dc354e9215cb5`, Apache-2.0; LICENSE included.
`provenance.json` records SHA256 of the **unmodified upstream downloads**.
Local library version 1.0.0 describes this PlatformIO wrapper, not an upstream release.
The source's IDF 4.x Timer Group branch is used by Arduino-ESP32 2.0.17.

Local modifications (the working source hashes intentionally differ):

- Include esp_idf_version.h before version-dependent declarations.
- Replace IDF component-manager version macros in a log with the pinned commit;
  PlatformIO's local library builder does not generate those macros.
- Change timer divider 16 to 10: APB 80 MHz / 10 / 16000 = 500 whole ticks,
  avoiding the original 312-tick rounding at 16 kHz.
- Expose pwm_audio_buffered_bytes() to wait for actual EOF drain rather than
  guessing a delay or cutting off queued samples.
- Refresh ring free space **after** waiting for the consumer semaphore. Return
  failure with actual partial byte count when no aligned space is available;
  never silently discard aligned input and report it as written.
- Explicitly place both fast LEDC duty helpers in IRAM. Upstream declares these
  `inline` without IRAM placement; the installed `-Os` compiler emits callable
  functions in flash. A timer interrupt calling them while a LittleFS read
  disables flash cache causes `Cache disabled but cached memory region accessed`.
  `test/audio-iram.py` checks linked local ISR/helper functions, their direct
  call targets, literal references and shared pointers, not just source annotations.

The application reserves low-speed LEDC channel 0 / timer 0 and Timer Group 1 /
timer 0, initializes the driver in a core-0 worker, and explicitly stops LEDC at
idle LOW. Upstream pwm_audio_stop() alone deliberately leaves PWM enabled.
There is one writer/worker, one ISR consumer, and no filesystem operation in ISR.

No claim of physical speaker validation follows from a successful build.
