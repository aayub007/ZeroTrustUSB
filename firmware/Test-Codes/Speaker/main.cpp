// ZeroTrustUSB: developed with ChatGPT assistance.
// PAM8302 diagnostic ONLY. SD is physically tied HIGH, never GPIO-controlled.
#include <Arduino.h>
#include <esp_arduino_version.h>
#include <esp_timer.h>
#include <driver/ledc.h>
#include <soc/ledc_struct.h>
#include <ctype.h>
#include <string.h>
#include <stdlib.h>

#if ESP_ARDUINO_VERSION_MAJOR != 2
#error "Review the channel-based LEDC API before building on a different core major version"
#endif

namespace {
constexpr uint8_t AUDIO_GPIO = 15, PWM_CHANNEL = 0, PWM_BITS = 8;
constexpr uint32_t CARRIER_HZ = 40000, SAMPLE_US = 125; // Carrier != 1kHz audio; 8kHz sampling.
constexpr int32_t PWM_PERIOD_COUNTS = 1 << PWM_BITS;
// Small DC bias avoids switching a 1.65V average on/off at tone boundaries.
// This is not signed PCM: rescaled 8-bit duty varies 1..3 of 256 counts.
constexpr int32_t BIAS_DUTY = PWM_PERIOD_COUNTS / 128;
constexpr int32_t MODULATION_PEAK = PWM_PERIOD_COUNTS / 256;
constexpr int32_t MAX_MODULATION_PEAK = 4; // Capped at +/-4/256, never full-scale audio.
uint8_t volumePercent = 25; // Maps to the previous +/-1 count starting amplitude.
constexpr uint32_t TONE_US = 150000, GAP_US = 150000, RAMP_US = 10000;
constexpr uint16_t FREQUENCIES[] = {1000, 1200, 800};
constexpr int8_t SINE[] = {0,49,90,117,127,117,90,49,0,-49,-90,-117,-127,-117,-90,-49};
static_assert(MODULATION_PEAK < BIAS_DUTY, "Modulation must stay inside PWM range");
static_assert(MODULATION_PEAK > 0 && BIAS_DUTY + MODULATION_PEAK < PWM_PERIOD_COUNTS - 1,
              "Avoid zero modulation and LEDC full-on duty special case");
static_assert(3 * MAX_MODULATION_PEAK < PWM_PERIOD_COUNTS - 1, "Volume cap must not reach full-scale PWM duty");
enum class Playback { None, Beep, Sequence, Continuous };
esp_timer_handle_t sampleTimer = nullptr;
portMUX_TYPE outputLock = portMUX_INITIALIZER_UNLOCKED;
bool ready = false, active = false, completionPending = false;
Playback playback = Playback::None;
int64_t beganAtUs = 0;
uint32_t actualCarrier = 0;
char command[20] = {};
size_t commandLength = 0;
bool discardCommand = false;

const char *playbackName(Playback value) {
  return value == Playback::Continuous ? "continuous tone" : value == Playback::Sequence ? "sequence" : value == Playback::Beep ? "beep" : "none";
}

int32_t volumePeak(uint8_t percent) {
  return (MAX_MODULATION_PEAK * percent + 50) / 100;
}

void printStatus() {
  portENTER_CRITICAL(&outputLock);
  const uint8_t percent = volumePercent;
  const bool playing = active;
  const Playback current = playback;
  portEXIT_CRITICAL(&outputLock);
  Serial.printf("[speaker] mode=%s | active=%s | volume=%u%% | quantized peak=+/-%ld/256 counts | carrier=%lu Hz\n",
                playbackName(current), playing ? "YES" : "NO", unsigned(percent), (long)volumePeak(percent), (unsigned long)actualCarrier);
}

void setVolume(unsigned percent) {
  if (percent > 100) { Serial.println("Use volume 0..100; no change"); return; }
  portENTER_CRITICAL(&outputLock);
  volumePercent = uint8_t(percent);
  // Muting is synchronous with sample writes; no stale callback restores sound.
  if (!volumePeak(volumePercent) && ready) ledcWrite(PWM_CHANNEL, 0);
  portEXIT_CRITICAL(&outputLock);
  printStatus();
  Serial.println("Volume changes live; 8-bit PWM gives coarse steps. Low modulation does not guarantee quiet unfiltered audio.");
}

// Runs in the ESP timer TASK, not an ISR. The installed core's ledcWrite is
// not marked IRAM-safe, so do not move this callback into a hardware ISR.
// No Serial, allocation, filesystem or application sample loop here.
void sampleTick(void *) {
  // Serialize the short duty write with manual stop, preventing a stale sample
  // from restoring PWM after stop has set zero. Never print while holding lock.
  portENTER_CRITICAL(&outputLock);
  if (!active) { portEXIT_CRITICAL(&outputLock); return; }
  const int64_t now = esp_timer_get_time();
  const uint64_t elapsed = uint64_t(now - beganAtUs);
  const bool continuous = playback == Playback::Continuous;
  const uint32_t count = playback == Playback::Sequence ? 3 : 1;
  const uint32_t duration = count * TONE_US + (count - 1) * GAP_US;
  if (!continuous && elapsed >= duration) {
    active = false;
    completionPending = true;
    ledcWrite(PWM_CHANNEL, 0); // No carrier during silence/completion.
    portEXIT_CRITICAL(&outputLock);
    return;
  }
  const uint32_t slot = continuous ? 0 : elapsed / (TONE_US + GAP_US);
  const uint32_t local = continuous ? elapsed % 1000000 : elapsed % (TONE_US + GAP_US);
  uint32_t duty = 0;
  const int32_t peak = volumePeak(volumePercent);
  if (peak && (continuous || local < TONE_US)) {
    // Bias and modulation fade together over 10ms at both edges to reduce
    // transitions. This cannot eliminate clicks/noise without analog filtering.
    uint32_t envelope = RAMP_US;
    if (continuous) {
      if (elapsed < RAMP_US) envelope = uint32_t(elapsed);
    } else if (local < RAMP_US) envelope = local;
    else if (TONE_US - local < RAMP_US) envelope = TONE_US - local;
    const uint32_t phase = uint32_t((uint64_t(local) * FREQUENCIES[slot] * 16 / 1000000) % 16);
    const int32_t numerator = int32_t(SINE[phase]) * peak * int32_t(envelope);
    const int32_t denominator = 127 * int32_t(RAMP_US);
    // Signed rounding keeps small positive/negative 8-bit samples symmetric;
    // truncation would erase most samples at the conservative +/-1 count gain.
    const int32_t modulation = (numerator >= 0 ? numerator + denominator / 2 : numerator - denominator / 2) / denominator;
    duty = uint32_t((2 * peak) * int32_t(envelope) / int32_t(RAMP_US) + modulation);
  }
  ledcWrite(PWM_CHANNEL, duty);
  portEXIT_CRITICAL(&outputLock);
}

void stopPlayback(const char *reason, bool alwaysReport = true) {
  portENTER_CRITICAL(&outputLock);
  const Playback previous = playback;
  const bool wasPlaying = active || completionPending;
  active = completionPending = false;
  playback = Playback::None;
  if (ready) ledcWrite(PWM_CHANNEL, 0);
  portEXIT_CRITICAL(&outputLock);
  if (sampleTimer) {
    const esp_err_t result = esp_timer_stop(sampleTimer);
    if (result != ESP_OK && result != ESP_ERR_INVALID_STATE)
      Serial.printf("[speaker] Timer stop ERROR: %s; output requested zero\n", esp_err_to_name(result));
  }
  if (alwaysReport || wasPlaying)
    Serial.printf("[speaker] STOP %s: %s | GPIO15 PWM duty requested 0, no waveform | audibility not verified\n", playbackName(previous), reason);
}

void startPlayback(Playback next) {
  if (!ready || !sampleTimer) {
    Serial.println("[speaker] Rejected: LEDC/sample timer initialization unavailable; reset after resolving error");
    return;
  }
  stopPlayback("replaced by new command", false); // No queue or overlapping sounds.
  portENTER_CRITICAL(&outputLock);
  playback = next;
  beganAtUs = esp_timer_get_time();
  active = true;
  completionPending = false;
  portEXIT_CRITICAL(&outputLock);
  const esp_err_t result = esp_timer_start_periodic(sampleTimer, SAMPLE_US);
  if (result != ESP_OK) {
    stopPlayback("sample timer could not start");
    Serial.printf("[speaker] Timer start FAILED: %s\n", esp_err_to_name(result));
    return;
  }
  Serial.printf("[speaker] START %s | %s | output scheduled, NOT physically verified\n",
                playbackName(next), next == Playback::Continuous ? "1000 Hz until stop" : next == Playback::Beep ? "1000 Hz for 150ms" : "1000/1200/800 Hz, 150ms tones/gaps, 750ms total");
  printStatus();
}

void serviceCompletion() {
  portENTER_CRITICAL(&outputLock);
  const bool completed = completionPending;
  portEXIT_CRITICAL(&outputLock);
  if (completed) stopPlayback("duration complete; returned to silence");
}

void help() {
  Serial.println("Complete-line commands (Enter): tone | beep | sequence | volume 0..100 | + | - | s | stop | h");
  Serial.println("tone: continuous 1kHz UNTIL stop; volume N: live adjustment; +/-: 25 percentage-point steps; s: status");
  Serial.println("beep: low-modulation 1kHz/150ms; sequence: three 150ms tones with pauses; stop: cancel promptly");
  Serial.println("No automatic sound at boot. Continuous tone requires tone command; stop also cancels while muted. No queue.");
  Serial.println("Start amp volume trimmer at minimum, then raise gently. Low PWM duty alone is NOT a guarantee of quiet sound.");
  Serial.println("33nF external filter capacitor ABSENT: carrier/noise/clicks may remain; complete schematic audio circuit NOT verified.");
}

void runCommand() {
  command[commandLength] = '\0';
  char *start = command;
  while (*start == ' ' || *start == '\t') ++start;
  char *end = start + strlen(start);
  while (end > start && (end[-1] == ' ' || end[-1] == '\t')) *--end = '\0';
  if (!strcmp(start, "beep")) startPlayback(Playback::Beep);
  else if (!strcmp(start, "tone")) startPlayback(Playback::Continuous);
  else if (!strcmp(start, "sequence")) startPlayback(Playback::Sequence);
  else if (!strcmp(start, "volume")) printStatus();
  else if (!strncmp(start, "volume ", 7)) {
    char *number = start + 7;
    while (*number == ' ' || *number == '\t') ++number;
    char *tail = number;
    const long value = strtol(number, &tail, 10);
    if (tail == number || *tail || value < 0 || value > 100)
      Serial.println("Use volume 0..100, for example volume 25; no change");
    else setVolume(unsigned(value));
  } else if (!strcmp(start, "+")) setVolume(volumePercent > 75 ? 100 : volumePercent + 25);
  else if (!strcmp(start, "-")) setVolume(volumePercent < 25 ? 0 : volumePercent - 25);
  else if (!strcmp(start, "s")) printStatus();
  else if (!strcmp(start, "stop")) stopPlayback("manual stop");
  else if (!strcmp(start, "h")) help();
  else if (*start) Serial.println("Unknown command; send h + Enter");
}
}

void setup() {
  digitalWrite(AUDIO_GPIO, LOW);
  pinMode(AUDIO_GPIO, OUTPUT);
  digitalWrite(AUDIO_GPIO, LOW);
  Serial.begin(115200);
  Serial.println("\nPAM8302 SPEAKER ONLY | GPIO15 | startup SILENT / no automatic playback");
  Serial.println("GPIO15->1k series->A+; A- common GND; SD physically 3V3 (not controlled)");
  Serial.println("VIN external regulated 5V; common external/ESP32 GND; speaker across OUT+/OUT-, neither grounded");
  Serial.printf("[core] Arduino-ESP32 %u.%u.%u | ledcSetup/ledcAttachPin/ledcWrite channel API\n",
                ESP_ARDUINO_VERSION_MAJOR, ESP_ARDUINO_VERSION_MINOR, ESP_ARDUINO_VERSION_PATCH);
  Serial.printf("[PWM request] GPIO15 channel0/timer0 | carrier=%lu Hz | resolution=%u bits (%ld counts) | audible beep=1000 Hz, separate from carrier\n",
                (unsigned long)CARRIER_HZ, unsigned(PWM_BITS), (long)PWM_PERIOD_COUNTS);
#ifdef SOC_LEDC_SUPPORT_XTAL_CLOCK
  Serial.printf("[PWM clock] Installed ledcSetup selects LEDC_USE_XTAL_CLK | XTAL=%lu Hz | APB=%lu Hz (APB is NOT the assumed carrier source)\n",
                (unsigned long)(getXtalFrequencyMhz() * 1000000UL), (unsigned long)getApbFrequency());
#else
  Serial.println("[PWM clock] Installed ledcSetup selects LEDC_AUTO_CLK; selected hardware source reported after setup");
#endif
  actualCarrier = ledcSetup(PWM_CHANNEL, CARRIER_HZ, PWM_BITS);
  Serial.printf("[PWM result] requested=%lu Hz | ledcSetup returned=%lu Hz | resolution=%u bits | initialization=%s\n",
                (unsigned long)CARRIER_HZ, (unsigned long)actualCarrier, unsigned(PWM_BITS), actualCarrier ? "SETUP SUCCEEDED" : "FAILED");
  if (!actualCarrier) {
    Serial.println("[speaker] LEDC initialization FAILED; GPIO15 remains LOW; playback DISABLED, no timer or output attachment");
    help();
    return;
  }
  const uint32_t readbackCarrier = ledc_get_freq(LEDC_LOW_SPEED_MODE, LEDC_TIMER_0);
  // ESP32-S3 mapping verified in this SDK's ledc_ll_get_slow_clk_sel:
  // 1=APB, 2=RTC8M, 3=XTAL. Read only; do not reconfigure the timer clock.
  const uint32_t clock = LEDC.conf.apb_clk_sel;
  const char *clockName = clock == 3 ? "XTAL" : clock == 1 ? "APB" : clock == 2 ? "RTC8M" : "UNKNOWN";
  Serial.printf("[PWM readback] LEDC hardware source=%s | driver carrier=%lu Hz (software readback, not scope measured)\n",
                clockName, (unsigned long)readbackCarrier);
  const uint32_t error = actualCarrier > CARRIER_HZ ? actualCarrier - CARRIER_HZ : CARRIER_HZ - actualCarrier;
  if (readbackCarrier != actualCarrier || error > CARRIER_HZ / 100) {
    ledcWrite(PWM_CHANNEL, 0);
    Serial.println("[speaker] LEDC verification FAILED: readback mismatch or carrier error >1%; playback DISABLED, GPIO15 remains LOW");
    help();
    return;
  }
  ledcWrite(PWM_CHANNEL, 0);
  ledcAttachPin(AUDIO_GPIO, PWM_CHANNEL); // void API; physical waveform is not verified.
  ledcWrite(PWM_CHANNEL, 0);
  esp_timer_create_args_t timerArgs = {};
  timerArgs.callback = sampleTick;
  timerArgs.dispatch_method = ESP_TIMER_TASK;
  timerArgs.name = "speaker_samples";
  timerArgs.skip_unhandled_events = true;
  const esp_err_t result = esp_timer_create(&timerArgs, &sampleTimer);
  ready = result == ESP_OK;
  if (!ready) Serial.printf("[speaker] Sample timer initialization FAILED: %s; duty remains 0\n", esp_err_to_name(result));
  Serial.printf("[PWM] GPIO15 channel0 | requested=%lu Hz actual=%lu Hz | resolution=%u bits | sample interval=125us (8kHz nominal)\n",
                (unsigned long)CARRIER_HZ, (unsigned long)actualCarrier, unsigned(PWM_BITS));
  Serial.printf("[PWM] Half-scale midpoint=%ld (unused); low-bias tone centre=%ld +/-%ld / %ld counts | ideal FILTERED signal=%.1f mV peak-to-peak at 3.3V, not measured\n",
                (long)(PWM_PERIOD_COUNTS / 2), (long)BIAS_DUTY, (long)MODULATION_PEAK, (long)PWM_PERIOD_COUNTS,
                3300.0 * 2 * MODULATION_PEAK / PWM_PERIOD_COUNTS);
  Serial.printf("[speaker] Initialization=%s | PWM duty=0 | playback %s\n", ready ? "READY" : "FAILED", ready ? "available only on command" : "DISABLED");
  Serial.println("[volume] Initial=25% (+/-1 count); maximum=100% (+/-4/256 counts). Volume 0 requests zero duty; no carrier.");
  Serial.println("[PWM] Physical unfiltered pulses still span GPIO rails; small modulation does NOT attenuate carrier. No quietness/sound claim.");
  Serial.println("[PWM] Timer not started; duty=0. SD stays HIGH physically; this is not an amplifier hardware mute.");
  help();
}

void loop() {
  unsigned budget = 32;
  while (budget-- && Serial.available()) {
    const char c = char(Serial.read());
    if (c == '\r' || c == '\n') {
      if (discardCommand) Serial.println("Command too long; ignored. Send h + Enter");
      else if (commandLength) runCommand();
      commandLength = 0; discardCommand = false;
    } else if (!discardCommand) {
      if (commandLength < sizeof(command) - 1)
        command[commandLength++] = char(tolower(static_cast<unsigned char>(c)));
      else discardCommand = true;
    }
  }
  serviceCompletion();
  delay(1);
}
