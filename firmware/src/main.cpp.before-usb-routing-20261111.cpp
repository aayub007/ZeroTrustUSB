// ZeroTrustUSB: developed with ChatGPT assistance. Existing credits retained.
#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <LittleFS.h>
#include <SPI.h>
//#include <MFRC522.h>
//#include <Adafruit_NeoPixel.h>
//#include <Adafruit_GFX.h>
//#include <Adafruit_HX8357.h>
#include <Preferences.h>
#include <esp_system.h>
#include <esp_timer.h>
#include "speaker_feedback.h"
//#include "enclosure_light.h"
#include "usb_inspector.h"
#include "usb_switch_pins.h"
#include "secrets.h"

uint64_t uptimeMs() { return esp_timer_get_time()/1000ULL; }
String number(uint64_t value) { char out[24];snprintf(out,sizeof(out),"%llu",(unsigned long long)value);return out; }
String quote(const String &s) {
  String out = "\"";
  for (size_t i = 0; i < s.length(); ++i) {
    const uint8_t c = s[i];
    if (c == '"' || c == '\\') { out += '\\'; out += char(c); }
    else if (c < 32) { char b[7]; snprintf(b, sizeof(b), "\\u%04x", c); out += b; }
    else out += char(c);
  }
  return out + "\"";
}
struct Event { uint32_t id = 0; uint64_t ms = 0; String kind, message; };
constexpr size_t EVENT_COUNT = 32;
Event events[EVENT_COUNT];
size_t eventHead = 0, eventSize = 0;
uint32_t eventSequence = 0;
void logEvent(const char *kind, const String &message) {
  auto &event = events[eventHead];
  event.id = ++eventSequence; event.ms = uptimeMs(); event.kind = kind; event.message = message;
  eventHead = (eventHead + 1) % EVENT_COUNT;
  if (eventSize < EVENT_COUNT) ++eventSize;
  Serial.printf("[%llu ms] %s: %s\n", (unsigned long long)uptimeMs(), kind, message.c_str());
}

constexpr uint32_t INTERVAL_MS=3000;
WebServer server(80);
bool muted=false, autoBeep=false; // Voice diagnosis starts quiet; no repeating tones.
uint8_t volume=25;
uint32_t lastBeep=0;
EnclosureLight enclosureLight;
bool i2cReady=false, tamperLatched=false, lightAudioPending=false;
bool ina219Connected=false;
uint16_t ina219Config=0;
// Communication only: VIN+/VIN- are disconnected. Never report USB measurements.
void serviceIna219(bool force=false) {
  static uint32_t checkedAt=0;
  const uint32_t now=millis();
  if(!force && uint32_t(now-checkedAt)<2000) return;
  checkedAt=now;
  ina219Connected=false;
  if(!i2cReady) { Serial.println("[INA219] SENSOR ERROR: shared I2C unavailable");return; }
  Wire.beginTransmission(0x40);
  Wire.write(uint8_t(0x00)); // Configuration-register pointer; no configuration writes.
  const uint8_t error=Wire.endTransmission(false);
  if(error!=0) { Serial.printf("[INA219] SENSOR ERROR: configuration pointer I2C error=%u\n",error);return; }
  const size_t received=Wire.requestFrom(uint8_t(0x40),uint8_t(2));
  if(received!=2) { while(Wire.available()) Wire.read();Serial.printf("[INA219] SENSOR ERROR: configuration read returned %u/2 bytes\n",unsigned(received));return; }
  const uint8_t high=Wire.read(),low=Wire.read();
  ina219Config=(uint16_t(high)<<8)|low;
  ina219Connected=true;
  Serial.printf("[INA219] CONNECTED at 0x40 | config=0x%04X | voltage/current: not connected (VIN+/VIN- disconnected)\n",ina219Config);
}
constexpr float TAMPER_LUX=3.0f;
// Sensor errors preserve the latch: error -> dark must not replay the same event.
constexpr bool nextTamperLatch(bool latched,bool valid,float lux) {
  return valid?lux<TAMPER_LUX:latched;
}
constexpr bool newTamperEvent(bool latched,bool valid,float lux) {
  return valid && lux<TAMPER_LUX && !latched;
}
static_assert(newTamperEvent(false,true,2.99f) && !newTamperEvent(false,true,3.0f),"3 lux boundary");
static_assert(!newTamperEvent(nextTamperLatch(false,true,1.0f),true,1.0f),"No repeated dark alert");
static_assert(!newTamperEvent(nextTamperLatch(true,false,0),true,1.0f),"Sensor error must not re-arm");
static_assert(newTamperEvent(nextTamperLatch(true,true,3.0f),true,1.0f),"Normal re-arms next dark event");
static_assert(!newTamperEvent(false,false,0),"Missing reading is not zero lux");
const char *tamperState() {
  return !enclosureLight.available?"SENSOR ERROR":tamperLatched?"TAMPER DETECTED":"NORMAL";
}
void applyLightSafety();
void serviceLight() {
  if(i2cReady && enclosureLight.poll(millis(),uint64_t(millis()))) {
    const bool valid=enclosureLight.available && isfinite(enclosureLight.lux) && enclosureLight.lux>=0;
    enclosureLight.available=valid;
    const bool event=newTamperEvent(tamperLatched,valid,enclosureLight.lux);
    const bool recovered=valid && tamperLatched && enclosureLight.lux>=TAMPER_LUX;
    tamperLatched=nextTamperLatch(tamperLatched,valid,enclosureLight.lux);
    applyLightSafety(); // Cancel software authorization before polling cards/HTTP.
    if(event) {
      autoBeep=false;lightAudioPending=true;
      Serial.println("[tamper event] TAMPER DETECTED: below3 lux; requesting Fah ONCE");
    }
    if(recovered) {
      lightAudioPending=false;
      Serial.println("[tamper event] NORMAL: >=3 lux; next tamper alert re-armed; no automatic normal sound");
    }
    if(valid) Serial.printf("[light] Enclosure light: %.2f lux | %s | sample=%lu\n",enclosureLight.lux,tamperState(),(unsigned long)enclosureLight.sampleId);
    else Serial.println("[light] SENSOR ERROR: no valid lux reading; alert latch preserved");
  }
  // Defer only until the worker is initialized, never enqueue on every sample.
  if(lightAudioPending && tamperLatched && SpeakerAudio::snapshot().ready && SpeakerAudio::request(SpeakerAudio::Command::Fah)) {
    lightAudioPending=false;
    Serial.println("[light audio] Fah queued once at current volume/mute setting");
  }
}
void armCardDeny();
void serviceBeep() {
  if(!autoBeep || uint32_t(millis()-lastBeep)<INTERVAL_MS) return;
  const auto audio=SpeakerAudio::snapshot();
  if(audio.ready && !audio.busy && !muted && volume) {
    lastBeep=millis();SpeakerAudio::request(SpeakerAudio::Command::Tone);
  }
}
bool voiceTest() {
  if(tamperLatched) return false; // Never interrupt the tamper entry alert.
  autoBeep=false;volume=25;muted=false;lastBeep=millis();
  SpeakerAudio::setLevel(volume,muted);
  Serial.println("[voice test] /audio/approved.wav ONCE at25% PCM gain; other clips/repeating beeps interrupted; static must be assessed by listening");
  return SpeakerAudio::request(SpeakerAudio::Command::Approved);
}
void serviceSerial() {
  static char line[32]={};static size_t length=0;static bool discard=false;
  unsigned budget=32;
  while(budget-- && Serial.available()) {
    const char c=char(Serial.read());
    if(c=='\r' || c=='\n') {
      line[length]='\0';
      if(discard) Serial.println("[Serial] Overlong command discarded");
      else if(length) {
        if(!strcmp(line,"VOICE_TEST")) { if(!voiceTest()) Serial.println("[voice test] Audio worker not ready"); }
        else if(!strcmp(line,"AUDIO_STATUS")) SpeakerAudio::reportSettings();
        else if(!strcmp(line,"STOP")) { autoBeep=false;SpeakerAudio::request(SpeakerAudio::Command::Stop); }
        else if(!strcmp(line,"USB_DENY_NEXT_ADMIN")) armCardDeny();
        else Serial.println("[Serial] Commands: VOICE_TEST / AUDIO_STATUS / STOP / USB_DENY_NEXT_ADMIN");
      }
      length=0;discard=false;
    } else if(!discard) {
      if(length<sizeof(line)-1) line[length++]=c;else discard=true;
    }
  }
}
constexpr size_t MAX_CARDS=32;
struct RegisteredCard {
  byte length = 0, uid[10] = {};
  char name[61] = {};
  bool admin = false, enabled = true;
};
struct CardRegistry {
  uint32_t magic = 0x5A545501;
  uint32_t count = 0;
  RegisteredCard cards[MAX_CARDS];
};
static_assert(sizeof(RegisteredCard)==74 && sizeof(CardRegistry)==2376,"Preserve saved RFID NVS layout");
CardRegistry registry;
// Registry I/O runs only on the main loop. Reuse one bounded buffer instead of
// placing full registries/blobs in nested frames on Arduino's 8 KB loop stack.
static uint8_t registryIoBuffer[sizeof(uint32_t)+sizeof(RegisteredCard)*MAX_CARDS];
void resetRegistry(CardRegistry &value) {
  value.magic=0x5A545501; value.count=0;
  for(auto &card:value.cards) card=RegisteredCard();
}
bool registryWritable = false;
uint32_t registryRevision = 1;
String recognizedName;
bool validUidLength(size_t length) { return length == 4 || length == 7 || length == 10; }
bool parseUid(const String &text, RegisteredCard &card) {
  if (text.length() > 64) return false;
  String digits;
  for (size_t i = 0; i < text.length(); ++i) {
    const char c = text[i];
    if (isxdigit((unsigned char)c)) digits += c;
    else if (c != ' ' && c != ':' && c != '-' && c != '\t') return false;
  }
  if (digits.length() % 2 || !validUidLength(digits.length() / 2)) return false;
  card.length = digits.length() / 2;
  for (byte i = 0; i < card.length; ++i) card.uid[i] = strtoul(digits.substring(i * 2, i * 2 + 2).c_str(), nullptr, 16);
  return true;
}
bool validCardName(const String &name) {
  if (name.isEmpty() || name.length() > 60) return false;
  for (size_t i = 0; i < name.length(); ++i) if ((uint8_t)name[i] < 32 || (uint8_t)name[i] == 127) return false;
  return true;
}