# Moderate-gain voice diagnostic

Current main.cpp retains the existing speaker-test dashboard and adds Voice test
(25%), Serial VOICE_TEST, AUDIO_STATUS and STOP at115200 baud. VOICE_TEST plays
/audio/approved.wav once, sets PCM gain25%, unmutes and disables repeating tones.
Startup is quiet. Other WAV buttons, volume and mute remain available. Original
full data/index.html and credentials are unchanged. No filesystem upload needed.

Audit findings: actual environment compiles only main.cpp and speaker_feedback.cpp.
The old speaker_diagnostic.cpp, USB code, Arduino tone/LEDC test and other GPIO16
users are excluded. One worker controls GPIO16 through vendored esp_pwm_audio;
LEDC low-speed channel0/timer0, sample timer TG1:T0. GPIO16 is not driven by main.

Files are mono16000Hz signed little-endian PCM16; parseAudioWav checks RIFF chunks,
format, rate, byte rate and alignment before playback. The driver maps PCM16 to
10bit PWM; it requests78000Hz carrier. Driver volume0 is unity (raw gain16/16),
not mute: moderate gain is signed PCM scaling at25% (~-12dB), with10ms fades.
No additional driver boost is applied. No duplicate driver or sample-format
mismatch was found in the active code. These checks do not establish analog
noise performance or prove that buffering never underruns.

Added actual LEDC frequency readback and driver PCM/gain query at startup and
playback; sample-timer divider/alarm readback calculates its configured timing.
These are register/API readings, not oscilloscope measurements. Playback logs
source/output sample peaks and sample counts. Default idle format is now explicitly
PCM16mono instead of the driver's8bitstereo default, even before first playback.
This is a diagnostic/logging change, not an established static-noise fix.

PAM8302 quiet with A+/A- grounded supports investigating the input path. Raw PWM
on A+ still has an ultrasonic carrier without a reconstruction filter; this test
does not add hardware filtering or prove the amplifier/supply is fault-free.
Espressif documents the filtering requirement:
https://docs.espressif.com/projects/esp-iot-solution/en/latest/audio/pwm_audio.html

Changes: src/main.cpp, src/speaker_feedback.cpp, include/speaker_feedback.h.
Backup: backups/before-voice-audit-20261031-231734/.
Build passed: RAM45376bytes, flash805361bytes. Linked PWM ISR IRAM audit passed;
embedded JavaScript syntax passed. Initial upload failed before writing because
COM14 was absent; waiting for USB reconnection. Final result recorded below.

Final upload succeeded onCOM14 after reconnection. Ran one VOICE_TEST command
and captured22seconds in .pio/voice-diagnostic.log. Actual LEDC readback78125Hz,
10bit resolution. PCM readback16000Hz/16bit/mono, driver raw gain16/16unity;
PCM gain25%. Sample timer readback APB80000000/divider10/alarm500 =>16000Hz.
All3WAV files validated. approved.wav queued126688/126688 samples (7.918s), then
returned quiet. Source peak7578 and output peak1894 of32768: no full-scale digital
clipping observed in this test. No reboot or reported driver/readback failure.
Buffer-underrun counts/physical waveform were not measured. Static and analog
noise remain unverified; successful logs do not establish clean sound.
COM14 released after capture. No filesystem upload was necessary.
