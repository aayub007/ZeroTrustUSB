# Light-triggered Fah tamper test

Extends current speaker dashboard/main.cpp with existing EnclosureLight driver
and Adafruit VEML7700 2.1.6. Shared Wire begins once: SDA17/SCL18,100kHz,25ms
transaction timeout. Samples scheduled about500ms apart. Checked config/data
register transfers distinguish a real zero from a failed read; invalid/saturated
reads are unavailable. Initialization/integration can make startup briefly show
SENSOR ERROR until a valid sample is ready. Recovery retries configuration.

Valid lux <3.0: TAMPER DETECTED, latch event, pause repeating beep and request
/audio/fah.wav once through the existing worker. Pending request waits for worker
initialization if necessary; no unbounded queue. Valid lux >=3.0: NORMAL, re-arm.
Sensor failure: SENSOR ERROR, JSON lux:null. Preserve the latch across an error,
so a dark->error->dark sequence does not replay Fah. Valid bright recovery is
required to re-arm. First valid dark sample after boot creates one event.
Fah uses current volume/mute settings; it does not override user mute. Missing
Fah/audio errors remain visible through the existing player status. No USB/data
or power switching is added.3lux is the requested test threshold, not calibrated
tamper detection. Entire original data/index.html and audio files remain unchanged.

Existing authenticated /api/speaker update carries tamper status, live enclosure
lux and sample id to the existing speaker page. Label: Enclosure light. Audio
controls/login/Wi-Fi and all PWM resources are preserved.

Changed src/main.cpp and platformio.ini; reused include/enclosure_light.h without
editing it. Backup: backups/before-light-tamper-20261031-233655/.
Compile-time checks exercise threshold3.0, repeated dark, error persistence,
normal recovery/re-arm and invalid-zero rejection. Node VM checks verify actual
embedded dashboard render code shows correct state/lux for all3conditions.
Build/upload/startup results recorded below. No filesystem upload required.

Phone test: connect ZeroTrustUSB, open192.168.4.1 and refresh. Leave above3lux:
NORMAL. Cover below3lux: TAMPER DETECTED, Fah once. Keep covered: no repeat.
Expose to>=3lux: NORMAL. Cover again: exactly one new Fah. With power off,
disconnect/reconnect sensor wiring for a separate error/recovery test; missing
sensor must show SENSOR ERROR, not0lux or a false tamper event. Physical threshold,
Fah audibility and cover/recovery behavior need live hardware verification.

Validation completed: build passed (RAM46280bytes, flash846461bytes), policy
compile-time assertions passed, actual dashboard render checks passed, and linked
PWM ISR IRAM audit passed. Firmware upload toCOM14 succeeded. No filesystem upload.
.pio/light-tamper-startup.log shows LittleFS/audio ready, Wi-Fi AP started and
real VEML7700 samples every500ms. First integration/configuration sample was
SENSOR ERROR, followed by valid readings about17.5..63.1lux and NORMAL, with no
Fah falsely queued during the error. No below3lux sample occurred in this15second
capture; the physical dark transition, one-shot Fah and recovery/re-arm still
need a cover/uncover test. No fake sensor injection or calibration claim made.
COM14 released after capture.

NORMAL audio extension: src/main.cpp now requests approved.wav once on the first
valid NORMAL sample after boot and on each tamper->NORMAL recovery. Repeated
normal readings and NORMAL->SENSOR ERROR->NORMAL do not repeat it. Error->dark
while already latched does not repeat Fah. New valid dark cancels a pending
normal clip; normal recovery replaces pending Fah with Approved. A pending normal
clip is not queued while the current sensor reading is unavailable. Both use
existing volume/mute and bounded audio worker. No USB authorization is implied.
Compile-time assertions cover first NORMAL, persistent NORMAL, recovery and errors.
Backup: backups/before-normal-audio-20261031-234646/.

NORMAL extension validation: build/upload passed onCOM14 (RAM46280bytes,
flash846749bytes).20second capture .pio/normal-approved-startup.log showed first
validNORMAL at7.83lux, one Approved request/start, full126688samples completed,
and38validNORMAL samples with no repeat. Startup sensor-error sample caused no
false alert. Compile-time event assertions passed. Tamper-to-normal physical
cycle remains for user testing; no below3lux occurred during capture. No filesystem
upload or change to audio files/dashboard data was needed. Serial port released.

Subsequent user reversal: automatic Approved-on-NORMAL playback has been removed.
Current main.cpp keeps NORMAL silent and retains one-shot Fah on new tamper events.
Manual Play Approved and Voice test remain available. The NORMAL audio extension
and its capture above are historical validation of the reverted behavior.
