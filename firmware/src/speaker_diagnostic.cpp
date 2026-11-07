// ZeroTrustUSB: developed with ChatGPT assistance. Existing source credits and licenses remain applicable.
// Standalone PAM8302 diagnostic: no filesystem, Wi-Fi, RFID or WAV driver.
// GPIO16 -> A+; A- / GND -> common GND; SD physically tied to 3V3.
// Amplifier VIN uses its separate regulated 5V; speaker only across OUT+ / OUT-.
#include <Arduino.h>
#include <driver/ledc.h>
#include <esp_arduino_version.h>
#include <esp_err.h>

namespace {
constexpr uint8_t AUDIO_PIN=16, ARDUINO_CHANNEL=0;
constexpr uint32_t FREQUENCY_HZ=800, BEEP_MS=200, PERIOD_MS=3000;
constexpr uint32_t SECOND_FREQUENCY_HZ=1200, NOTE_GAP_MS=100;
constexpr uint8_t RESOLUTION_BITS=10;
// Standard square-wave tone for the second diagnostic, after the quiet test
// produced no audible sound. Turn the amplifier trimmer down before testing.
constexpr uint32_t BEEP_DUTY=512; // 50% of 10-bit PWM, not a volume percentage
constexpr ledc_mode_t MODE=LEDC_LOW_SPEED_MODE;
constexpr ledc_channel_t CHANNEL=LEDC_CHANNEL_0;
constexpr ledc_timer_t TIMER=LEDC_TIMER_0;
bool ready=false,channelConfigured=false,beeping=false;
uint32_t lastAttempt=0,startedAt=0,attempt=0;
uint8_t noteStage=0;
uint32_t gapStartedAt=0;

void gpioQuiet() {
  ledcDetachPin(AUDIO_PIN);
  pinMode(AUDIO_PIN,OUTPUT);
  digitalWrite(AUDIO_PIN,LOW);
}
void fail(const char *stage,esp_err_t result) {
  if(channelConfigured) ledc_stop(MODE,CHANNEL,0);
  gpioQuiet();ready=false;beeping=false;
  Serial.printf("[speaker-test] FAILURE %s: %s (0x%X); GPIO16 forced LOW\n",stage,esp_err_to_name(result),unsigned(result));
}
bool stopBeep() {
  const esp_err_t result=ledc_stop(MODE,CHANNEL,0);
  if(result!=ESP_OK) { fail("LEDC stop",result);return false; }
  beeping=false;
  return true;
}
void startBeep(uint32_t frequency) {
  Serial.printf("[speaker-test] attempt %lu: %lu Hz for 200 ms on GPIO16\n",(unsigned long)attempt,(unsigned long)frequency);
  if(!ready) { Serial.println("[speaker-test] skipped: initialization failed; output stays LOW");return; }
  const esp_err_t frequencyResult=ledc_set_freq(MODE,TIMER,frequency);
  if(frequencyResult!=ESP_OK) { fail("LEDC note frequency",frequencyResult);return; }
  esp_err_t result=ledc_set_duty(MODE,CHANNEL,BEEP_DUTY);
  if(result==ESP_OK) result=ledc_update_duty(MODE,CHANNEL);
  if(result!=ESP_OK) { fail("LEDC beep start",result);return; }
  startedAt=millis();beeping=true;
  Serial.printf("[speaker-test] PWM active: actual=%lu Hz, duty=%lu/1024; audibility NOT verified\n",
                (unsigned long)ledc_get_freq(MODE,TIMER),(unsigned long)BEEP_DUTY);
}
}

void setup() {
  pinMode(AUDIO_PIN,OUTPUT);digitalWrite(AUDIO_PIN,LOW);
  Serial.begin(115200);
  delay(500); // Allow the serial bridge to settle; never wait for a USB host.
  Serial.printf("\n[speaker-test] STANDALONE; Arduino-ESP32 %d.%d.%d; chip=%s\n",
    ESP_ARDUINO_VERSION_MAJOR,ESP_ARDUINO_VERSION_MINOR,ESP_ARDUINO_VERSION_PATCH,ESP.getChipModel());
  Serial.println("[speaker-test] SD is physically tied HIGH; this test does not control SD.");
  Serial.println("[speaker-test] Normal firmware and WAV/PWM-audio driver are excluded from this build.");
  const uint32_t actual=ledcSetup(ARDUINO_CHANNEL,FREQUENCY_HZ,RESOLUTION_BITS);
  if(!actual) { fail("LEDC timer setup",ESP_FAIL);lastAttempt=millis();return; }
  // Same channel mapping as Arduino 2.x ledcAttachPin(), with a checked return
  // value so pin/channel setup errors are reported instead of being discarded.
  ledc_channel_config_t channel={};
  channel.gpio_num=AUDIO_PIN;channel.speed_mode=MODE;channel.channel=CHANNEL;
  channel.intr_type=LEDC_INTR_DISABLE;channel.timer_sel=TIMER;channel.duty=0;channel.hpoint=0;
  const esp_err_t result=ledc_channel_config(&channel);
  if(result!=ESP_OK) { fail("LEDC pin/channel initialization",result);lastAttempt=millis();return; }
  channelConfigured=true;
  if(!stopBeep()) { lastAttempt=millis();return; }
  ready=true;lastAttempt=millis();
  Serial.printf("[speaker-test] initialized: GPIO16, low-speed channel0/timer0, actual %lu Hz\n",(unsigned long)actual);
  Serial.println("[speaker-test] Two notes every 3000 ms: 800 Hz, 100 ms gap, 1200 Hz; each note 200 ms.");
  Serial.println("[speaker-test] 50% duty is already the strongest fundamental at this GPIO voltage; it is not calibrated volume.");
}

void loop() {
  const uint32_t now=millis();
  if(beeping && uint32_t(now-startedAt)>=BEEP_MS) {
    if(stopBeep()) {
      Serial.printf("[speaker-test] note ended after %lu ms; GPIO16 quiet\n",(unsigned long)(millis()-startedAt));
      if(noteStage==1) { noteStage=2;gapStartedAt=millis(); }
      else noteStage=0;
    }
  }
  if(!ready) noteStage=0;
  if(ready && noteStage==2 && uint32_t(now-gapStartedAt)>=NOTE_GAP_MS) {
    noteStage=3;startBeep(SECOND_FREQUENCY_HZ);
  }
  if(!beeping && noteStage==0 && uint32_t(now-lastAttempt)>=PERIOD_MS) {
    ++attempt;lastAttempt=now;noteStage=1;startBeep(FREQUENCY_HZ);
  }
  delay(1);
}
