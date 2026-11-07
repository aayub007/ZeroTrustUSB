// ZeroTrustUSB: developed with ChatGPT assistance.
// Speaker-only PAM8302A test for Arduino-ESP32 2.0.17. No other peripherals.
#include <Arduino.h>

namespace {
constexpr uint8_t AUDIO_PIN=16, AUDIO_CHANNEL=0, RESOLUTION=8;
constexpr uint32_t FREQUENCY_HZ=800, BEEP_MS=200, INTERVAL_MS=3000;
bool ready=false, playing=false;
uint32_t lastBeep=0, beepStarted=0, attempt=0;

void silence() {
  ledcWrite(AUDIO_CHANNEL,0); // GPIO16 LOW between bursts; no continuous PWM.
  playing=false;
}
}

void setup() {
  pinMode(AUDIO_PIN,OUTPUT);
  digitalWrite(AUDIO_PIN,LOW);
  Serial.begin(115200);
  Serial.println("\nPAM8302A SPEAKER ONLY | GPIO16 | Arduino-ESP32 2.0.17 LEDC");
  const double actual=ledcSetup(AUDIO_CHANNEL,FREQUENCY_HZ,RESOLUTION);
  if(actual<=0) {
    Serial.println("[speaker] INIT FAILED: LEDC timer setup; GPIO16 remains LOW");
    return;
  }
  ledcAttachPin(AUDIO_PIN,AUDIO_CHANNEL);
  silence();
  ready=true;
  lastBeep=millis();
  Serial.printf("[speaker] READY: %.1f Hz, 200 ms every 3000 ms; channel0, GPIO16\n",actual);
  Serial.println("[speaker] Begin with amplifier trimmer low, then raise gently. Audibility needs your confirmation.");
}

void loop() {
  if(!ready) { delay(10);return; }
  const uint32_t now=millis();
  if(playing && uint32_t(now-beepStarted)>=BEEP_MS) {
    silence();
    Serial.println("[speaker] OFF");
  }
  if(!playing && uint32_t(now-lastBeep)>=INTERVAL_MS) {
    lastBeep=now;
    Serial.printf("[speaker] Beep attempt %lu: 800 Hz for 200 ms\n",(unsigned long)++attempt);
    const double actual=ledcWriteTone(AUDIO_CHANNEL,FREQUENCY_HZ);
    if(actual<=0) {
      silence();ready=false;
      Serial.println("[speaker] PLAY FAILED: LEDC tone setup; output silenced");
    } else {
      beepStarted=millis();playing=true;
    }
  }
  delay(1);
}
