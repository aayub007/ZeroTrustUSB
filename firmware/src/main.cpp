// ZeroTrustUSB: developed with ChatGPT assistance. Existing credits retained.
#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <LittleFS.h>
#include <SPI.h>
#include <MFRC522.h>
#include <Adafruit_NeoPixel.h>
#include <Adafruit_GFX.h>
#include <Adafruit_HX8357.h>
#include <Preferences.h>
#include <esp_system.h>
#include <esp_timer.h>
#include "speaker_feedback.h"
#include "enclosure_light.h"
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
// Separate role blobs, double-buffered; active is the single NVS commit point.
// Legacy combined registry remains untouched for migration/provenance.
bool saveRegistry(const CardRegistry &value) {
  Preferences p; if(!p.begin("ztusb-rfid",false)) return false;
  const uint8_t active=p.getUChar("active",0xff), slot=active==0xa0?1:0;
  auto &blob=registryIoBuffer;
  memset(blob,0,sizeof(blob));
  bool saved=true;
  for(unsigned role=0;role<2 && saved;++role) {
    unsigned count=0;
    for(unsigned i=0;i<value.count;++i) if(value.cards[i].admin==(role==0)) {
      memcpy(blob+4+count*sizeof(RegisteredCard),&value.cards[i],sizeof(RegisteredCard)); ++count;
    }
    memcpy(blob,&count,4);
    const String key=String(role?"e":"a")+String(slot);
    const size_t length=4+count*sizeof(RegisteredCard);
    saved=p.putBytes(key.c_str(),blob,length)==length;
  }
  saved=saved && p.putUChar("active",0xa0|slot)==1;
  p.end(); return saved;
}
bool readRoleRegistry(Preferences &p,CardRegistry &out) {
  const uint8_t active=p.getUChar("active",0xff);
  if(active!=0xa0 && active!=0xa1) return false;
  resetRegistry(out);
  for(unsigned role=0;role<2;++role) {
    const String key=String(role?"e":"a")+String(active&1);
    const size_t len=p.getBytesLength(key.c_str());
    auto &blob=registryIoBuffer;
    if(len<4 || len>sizeof(blob) || p.getBytes(key.c_str(),blob,len)!=len) return false;
    unsigned count; memcpy(&count,blob,4);
    if(count>MAX_CARDS || len!=4+count*sizeof(RegisteredCard) || out.count+count>MAX_CARDS) return false;
    for(unsigned i=0;i<count;++i) {
      memcpy(&out.cards[out.count],blob+4+i*sizeof(RegisteredCard),sizeof(RegisteredCard));
      out.cards[out.count++].admin=role==0;
    }
  }
  return true;
}

void loadRegistry() {
  Preferences preferences;
  if (!preferences.begin("ztusb-rfid", false)) {
    logEvent("registry", "Registry storage unavailable; no cards recognized."); return;
  }
  const bool roleStored=preferences.isKey("active");
  const size_t length = roleStored?sizeof(registry):preferences.isKey("registry")?preferences.getBytesLength("registry"):0;
  bool valid = roleStored?readRoleRegistry(preferences,registry):
    length == sizeof(registry) && preferences.getBytes("registry", &registry, sizeof(registry)) == sizeof(registry);
  preferences.end();
  if (length == 0) {
    resetRegistry(registry);registryWritable=true;
    logEvent("registry","No saved roles. Explicit dashboard first-admin setup required; scans never enroll cards.");return;
  }
  valid = valid && registry.magic == 0x5A545501 && registry.count <= MAX_CARDS;
  for (size_t i = 0; valid && i < registry.count; ++i) {
    const auto &c = registry.cards[i];
    valid = validUidLength(c.length) && memchr(c.name, '\0', sizeof(c.name)) && validCardName(c.name);
    for (size_t j = 0; valid && j < i; ++j) {
      const auto &other = registry.cards[j];
      if (c.length == other.length && memcmp(c.uid, other.uid, c.length) == 0) valid = false;
    }
  }
  if (!valid) { resetRegistry(registry); logEvent("registry", "Invalid stored registry; recognition and editing disabled."); return; }
  registryWritable = true; // Legacy blob is read-only until an explicit management commit.
  logEvent("registry", "Loaded " + String(registry.count) + " saved cards from NVS.");
}

struct CardManagement {
  bool pending=false,first=false;uint32_t expires=0,revision=0,scan=0;
  CardRegistry next;RegisteredCard target;String operation,uid,result="No management action pending";
} cardManagement;
MFRC522 rfid(8,7);
bool readerReady=false,readerUidVerified=false,cardHeld=false;
byte readerVersion=0;uint8_t absentPolls=0;
uint32_t scanSequence=0,scannedAt=0;
String scannedUid,scannedName,scannedRole="None",scannedResult="no_scan",scannedStatus="No card scanned";
String heldCardUid; // Independent of the clear-last-scan dashboard action.
String bootId;bool filesystemReady=false;
bool cardDenyArmed=false;uint32_t cardDenyInsertion=0,cardDenyExpires=0;
void blockUsbOutputs() { digitalWrite(UsbSwitchPins::OE,HIGH);digitalWrite(48,LOW); }
bool usbConditionsAllow() {
  return !tamperLatched && enclosureLight.available && enclosureLight.lux>=3.0f &&
    uint32_t(millis()-uint32_t(enclosureLight.sampledAtMs))<=1500;
}
// Verified ring: 16 GRB pixels, GPIO42, brightness 20/255. Never use EN48.
Adafruit_NeoPixel statusRing(16,42,NEO_GRB+NEO_KHZ800);
const char *ringColour="RED",*ringReason="Startup: no authorized USB session";
bool ringReady=false;
void serviceRing() {
  static uint32_t lastSentAt=0;
  const auto &session=UsbInspector::session;
  const bool realDevice=UsbInspector::present && UsbInspector::identified && session.present;
  const char *colour="RED",*reason="USB unavailable / no authorized session";
  if(tamperLatched) reason="TAMPER DETECTED: enclosure light below 3 lux";
  else if(!usbConditionsAllow()) reason="SENSOR ERROR: valid enclosure light required";
  else if(session.faultActive) reason=session.reason;
  else if(session.state==AccessState::Denied) reason=session.reason;
  else if(realDevice && session.state==AccessState::AdminAck && session.granted()) {
    colour="BLUE";reason="Real USB admin approval acknowledged; computer passthrough unavailable";
  } else if(realDevice && session.state==AccessState::Granted && session.granted()) {
    colour="GREEN";reason="Real USB authorization granted; computer passthrough unavailable";
  } else if(realDevice && session.pending()) {
    colour="YELLOW";reason=session.reason;
  }
  const bool changed=strcmp(ringColour,colour)!=0;
  ringColour=colour;ringReason=reason;
  // Re-send once a second as well: the external ring supply may start after
  // ESP32 boot. A missed boot frame must not leave an unchanged RED ring dark.
  // RMT output never reconfigures audio LEDC/timers or changes authorization.
  if(ringReady && (changed || uint32_t(millis()-lastSentAt)>=1000)) {
    const uint32_t pixel=!strcmp(colour,"BLUE")?statusRing.Color(0,0,255):
      !strcmp(colour,"GREEN")?statusRing.Color(0,255,0):
      !strcmp(colour,"YELLOW")?statusRing.Color(255,180,0):statusRing.Color(255,0,0);
    statusRing.fill(pixel);statusRing.show();
    lastSentAt=millis();
    if(changed) Serial.printf("[RGB] %s | %s\n",ringColour,ringReason);
  }
}
void applyLightSafety() {
  if(usbConditionsAllow()) return;
  cardDenyArmed=false;
  if(UsbInspector::session.present && !UsbInspector::session.faultActive) {
    UsbInspector::session.fault(tamperLatched?"TAMPER DETECTED: enclosure light below 3 lux":"SENSOR ERROR: enclosure light unavailable/stale",millis());
    UsbInspector::syncSession();
    SpeakerAudio::stopStaleApproval();
  }
  serviceRing(); // Immediate indication on the next sampled sensor result.
}
// Shared SPI display: one short 480x2-pixel transaction per loop, no full-screen
// repaint in the live loop. All SPI devices are owned by this same loop.
Adafruit_HX8357 demoTft(&SPI,6,5,-1,HX8357D);
GFXcanvas1 tftCanvas(480,32);
struct TftRow {
  String text,painted;
  uint16_t fg=HX8357_WHITE,bg=HX8357_BLACK,paintedFg=0,paintedBg=0;
  uint8_t size=2,paintedSize=0;
  bool complete=false;
};
TftRow tftRows[10];
uint16_t tftStripe[480*2]; // Global, not a large loopTask stack allocation.
bool tftReady=false,tftFirstFrame=false;
uint32_t tftMaxStripeUs=0;
void setTftRow(uint8_t row,const String &text,uint16_t fg,uint16_t bg,uint8_t size=2) {
  auto &r=tftRows[row];r.text=text.substring(0,472/(6*size));r.fg=fg;r.bg=bg;r.size=size;
}
void beginTft() {
  digitalWrite(8,HIGH);digitalWrite(10,HIGH);digitalWrite(6,HIGH);
  if(!tftCanvas.getBuffer()) { Serial.println("[TFT] ERROR: canvas allocation failed");return; }
  // SPI.begin(12,13,11,8) already initialized this bus. The installed ESP32
  // SPI.begin() called internally by GFX returns immediately when initialized.
  // HX8357D is selected in the constructor; begin() takes Hz, not panel type.
  demoTft.begin(4000000);demoTft.setRotation(1);demoTft.setTextWrap(false);
  digitalWrite(6,HIGH);tftReady=true;
  Serial.println("[TFT] HX8357D driver initialized | 480x320 | CS6 DC5 RST=-1 | shared SPI12/11/13 4MHz | panel response/visibility unverified");
}
void serviceTft() {
  if(!tftReady) return;
  const auto &p=UsbInspector::session;
  const bool device=UsbInspector::present && UsbInspector::identified && p.present;
  String first="USB unavailable",second="No device identified";
  uint16_t fg=HX8357_WHITE,bg=HX8357_RED;
  // SENSOR ERROR is distinct from a valid dark sample; both block approval.
  if(tamperLatched) { first="TAMPER DETECTED";second="Approval cancelled"; }
  else if(!enclosureLight.available) { first="SENSOR ERROR";second="Check light sensor"; }
  else if(p.faultActive) { first="AUTHORIZATION";second="BLOCKED"; }
  else if(p.state==AccessState::Denied) { first="DENIED";second="Reconnect USB"; }
  else if(device && p.state==AccessState::PendingAdmin) { first="Admin approval";second="required";fg=HX8357_BLACK;bg=HX8357_YELLOW; }
  else if(device && p.state==AccessState::PendingEmployee) { first="Employee ID required";second="Tap employee card";fg=HX8357_BLACK;bg=HX8357_YELLOW; }
  else if(device && p.granted()) {
    first=p.state==AccessState::AdminAck?"ADMIN ACKNOWLEDGED":"APPROVED";
    second="Software decision only";
    bg=p.state==AccessState::AdminAck?HX8357_BLUE:HX8357_GREEN;
    fg=p.state==AccessState::AdminAck?HX8357_WHITE:HX8357_BLACK;
  } else if(UsbInspector::present) { first="USB detected";second="Reading identifiers";fg=HX8357_BLACK;bg=HX8357_YELLOW; }
  setTftRow(0,"ZeroTrustUSB",HX8357_CYAN,HX8357_BLACK,3);
  setTftRow(1,first,fg,bg,3);setTftRow(2,second,fg,bg,3);
  char ids[42];
  if(device) snprintf(ids,sizeof(ids),"USB VID:%04X PID:%04X",UsbInspector::vendorId,UsbInspector::productId);
  else snprintf(ids,sizeof(ids),"USB: %s",UsbInspector::controllerConnected?"no descriptors":"host unavailable");
  setTftRow(3,ids,HX8357_CYAN,HX8357_BLACK);
  const String detail=device?(UsbInspector::product.length()?UsbInspector::product:UsbInspector::serial):String(UsbInspector::status);
  setTftRow(4,detail,HX8357_WHITE,HX8357_BLACK);
  setTftRow(5,enclosureLight.available?"Light: "+String(enclosureLight.lux,2)+" lux":"Light: SENSOR ERROR",enclosureLight.available?HX8357_WHITE:HX8357_RED,HX8357_BLACK,3);
  setTftRow(6,ina219Connected?"INA219 CONNECTED":"INA219 SENSOR ERROR",ina219Connected?HX8357_CYAN:HX8357_RED,HX8357_BLACK);
  // Existing INA219 integration is communication-only, with VIN+/VIN- open.
  // Mirror dashboard null measurements instead of inventing USB V/I readings.
  setTftRow(7,"Voltage/current: not connected",HX8357_WHITE,HX8357_BLACK);
  setTftRow(8,readerReady?"RFID "+scannedRole+": "+(scannedName.length()?scannedName:"tap card"):"RFID SENSOR ERROR",readerReady?HX8357_WHITE:HX8357_RED,HX8357_BLACK);
  setTftRow(9,"PC/power cutoff unavailable",HX8357_YELLOW,HX8357_BLACK);
  static int row=-1;
  static uint8_t stripeY=0,size=2;
  static String activeText;
  static uint16_t activeFg=0,activeBg=0;
  const auto dirty=[](const TftRow &r){return !r.complete || r.text!=r.painted || r.fg!=r.paintedFg || r.bg!=r.paintedBg || r.size!=r.paintedSize;};
  // A changed/tamper headline preempts lower-priority in-progress painting.
  if(row>=0 && (tftRows[row].text!=activeText || tftRows[row].fg!=activeFg || tftRows[row].bg!=activeBg ||
     (row!=1 && row!=2 && (dirty(tftRows[1]) || dirty(tftRows[2]))))) row=-1;
  if(row<0) {
    const uint8_t order[]={1,2,0,3,4,5,6,7,8,9};
    for(uint8_t candidate:order) if(dirty(tftRows[candidate])) { row=candidate;break; }
    if(row<0) return;
    auto &r=tftRows[row];activeText=r.text;activeFg=r.fg;activeBg=r.bg;size=r.size;stripeY=0;r.complete=false;
    tftCanvas.fillScreen(0);tftCanvas.setTextWrap(false);tftCanvas.setTextSize(size);
    tftCanvas.setTextColor(1);tftCanvas.setCursor(4,(32-8*size)/2);tftCanvas.print(activeText);
  }
  const uint32_t started=micros();
  const uint8_t *bits=tftCanvas.getBuffer();
  for(unsigned y=0;y<2;++y) for(unsigned x=0;x<480;++x) {
    const unsigned bit=(stripeY+y)*480+x;
    tftStripe[y*480+x]=(bits[bit/8]&(0x80>>(bit%8)))?activeFg:activeBg;
  }
  digitalWrite(8,HIGH);digitalWrite(10,HIGH);
  demoTft.startWrite();demoTft.setAddrWindow(0,row*32+stripeY,480,2);
  demoTft.writePixels(tftStripe,480*2);demoTft.endWrite();digitalWrite(6,HIGH);
  const uint32_t elapsed=micros()-started;if(elapsed>tftMaxStripeUs) tftMaxStripeUs=elapsed;
  stripeY+=2;
  if(stripeY==32) {
    auto &r=tftRows[row];r.painted=activeText;r.paintedFg=activeFg;r.paintedBg=activeBg;r.paintedSize=size;r.complete=true;row=-1;
    if(!tftFirstFrame) {
      bool complete=true;for(const auto &entry:tftRows) complete=complete&&entry.complete;
      if(complete) { tftFirstFrame=true;Serial.printf("[TFT] first frame commands completed | max stripe=%lu us | actual text visibility needs confirmation\n",(unsigned long)tftMaxStripeUs); }
    }
  }
}
String uidText(const byte *uid,byte length) {
  String text;for(byte i=0;i<length;++i) { if(i) text+=' ';char b[3];snprintf(b,3,"%02X",uid[i]);text+=b; }return text;
}
bool matches(const RegisteredCard &c,const byte *uid,byte length) { return c.length==length && !memcmp(c.uid,uid,length); }
int findCard(const byte *uid,byte length) { for(unsigned i=0;i<registry.count;++i) if(matches(registry.cards[i],uid,length)) return i;return -1; }
unsigned adminCount() { unsigned n=0;for(unsigned i=0;i<registry.count;++i) if(registry.cards[i].enabled && registry.cards[i].admin) ++n;return n; }
void consumeAuthorizationAudio() {
  static uint32_t sequence=0;static bool wasGranted=false;
  auto &p=UsbInspector::session;
  if(sequence==p.sequence) return;
  sequence=p.sequence;
  const bool granted=p.granted();
  if(wasGranted && !granted) SpeakerAudio::stopStaleApproval();
  if(!tamperLatched && granted && !wasGranted) { autoBeep=false;SpeakerAudio::request(SpeakerAudio::Command::Approved); }
  else if(!tamperLatched && ((p.state==AccessState::Denied && strncmp(p.reason,"Fault cleared",13)!=0) || (p.pending() && p.rejectedAttempt))) {
    autoBeep=false;SpeakerAudio::request(SpeakerAudio::Command::Nope);
  }
  wasGranted=granted;
}
void armCardDeny() {
  if(!UsbInspector::session.pending() || !UsbInspector::present) { logEvent("authorization","Cannot arm card denial: no real pending USB insertion");return; }
  cardDenyArmed=true;cardDenyInsertion=UsbInspector::session.insertion;cardDenyExpires=millis()+60000;
  logEvent("authorization","Next fresh existing admin RFID tap will DENY this pending insertion; no decision until tap");
}
bool commitCardManagement(bool admin,const byte *uid,byte length) {
  bool committed=false;
  cardManagement.pending=false;
  const bool verified=cardManagement.first?adminCount()==0 && matches(cardManagement.target,uid,length):admin;
  if(!verified || int32_t(millis()-cardManagement.expires)>=0 || cardManagement.revision!=registryRevision)
    cardManagement.result="Management rejected: required fresh admin/provisioning card did not verify";
  else if(!saveRegistry(cardManagement.next)) cardManagement.result="Management save failed; no role change applied";
  else {
    registry=cardManagement.next;++registryRevision;committed=true;
    cardManagement.result="Card "+cardManagement.operation+" committed: "+cardManagement.uid;
    if(UsbInspector::session.present) { UsbInspector::session.deny("Card registry changed; reconnect USB for fresh verification",millis());UsbInspector::syncSession(); }
  }
  logEvent("card-management",cardManagement.result);
  return committed;
}
void onCard(const byte *uid,byte length) {
  scannedUid=uidText(uid,length);scannedAt=millis();++scanSequence;readerUidVerified=true;
  const int index=findCard(uid,length);
  const bool enabled=index>=0 && registry.cards[index].enabled;
  const bool admin=enabled && registry.cards[index].admin,employee=enabled && !registry.cards[index].admin;
  scannedName=index>=0?String(registry.cards[index].name):String("Unregistered");
  scannedRole=index>=0?(registry.cards[index].admin?"Admin":"Employee"):"None";
  scannedResult=admin?"admin_recognized":employee?"employee_recognized":"access_denied";
  scannedStatus=index<0?"Unknown card; blocked":!enabled?"Disabled card; blocked":admin?"Active admin card":"Active employee card";
  logEvent("rfid",scannedUid+" | "+scannedName+" | "+scannedRole+" | "+scannedResult);
  if(cardManagement.pending) {
    const bool committed=commitCardManagement(admin,uid,length);
    if(!committed && !tamperLatched) SpeakerAudio::request(SpeakerAudio::Command::Nope);
    const int updated=findCard(uid,length);
    scannedName=updated>=0?String(registry.cards[updated].name):String("Unregistered");
    scannedRole=updated>=0?(registry.cards[updated].admin?"Admin":"Employee"):"None";
    scannedResult=committed?"management_confirmed":"management_denied";
    scannedStatus=cardManagement.result;
    return; // Management scans never also approve a USB.
  }
  if(!tamperLatched && !admin && !employee && (!UsbInspector::present || (!UsbInspector::session.pending() && !UsbInspector::session.granted()))) {
    SpeakerAudio::request(SpeakerAudio::Command::Nope);
  }
  if(admin && cardDenyArmed && cardDenyInsertion==UsbInspector::session.insertion && int32_t(millis()-cardDenyExpires)<0) {
    cardDenyArmed=false;UsbInspector::rejectCurrent(cardDenyInsertion,"Denied by existing administrator RFID card");
  } else UsbInspector::card(admin,employee,usbConditionsAllow(),scannedUid+" / "+scannedName);
  if(UsbInspector::session.pending() && UsbInspector::session.rejectedAttempt) {
    scannedResult="wrong_role_waiting";scannedStatus=UsbInspector::session.reason;
  }
  consumeAuthorizationAudio();
}
void initializeRfid() {
  digitalWrite(6,HIGH);digitalWrite(10,HIGH);rfid.PCD_Init();rfid.PCD_AntennaOn();
}
void pollRfid() {
  static uint32_t checked=0,polled=0;
  const uint32_t now=millis();digitalWrite(6,HIGH);digitalWrite(10,HIGH);
  if(cardManagement.pending && int32_t(now-cardManagement.expires)>=0) {
    cardManagement.pending=false;cardManagement.result="Card management timed out; no changes saved";logEvent("card-management",cardManagement.result);
  }
  if(now-checked>=1000) {
    checked=now;byte version=rfid.PCD_ReadRegister(MFRC522::VersionReg);
    bool responds=version!=0 && version!=0xff;
    if(responds && !readerReady) { initializeRfid();version=rfid.PCD_ReadRegister(MFRC522::VersionReg);responds=version!=0 && version!=0xff; }
    readerVersion=version;
    if(responds!=readerReady) { readerReady=responds;cardHeld=false;absentPolls=0;logEvent("reader",responds?"RC522 SPI responding; tap to verify UID reading":"RC522 unavailable; check 3V3/SPI wiring"); }
  }
  if(!readerReady || now-polled<120) return;polled=now;
  byte atqa[2],length=2;
  // Preserve the working clone-reader REQA/WUPA setup from the component test.
  rfid.PCD_WriteRegister(MFRC522::TxModeReg,0);rfid.PCD_WriteRegister(MFRC522::RxModeReg,0);rfid.PCD_WriteRegister(MFRC522::ModWidthReg,0x26);
  const auto result=cardHeld?rfid.PICC_WakeupA(atqa,&length):rfid.PICC_RequestA(atqa,&length);
  if(result==MFRC522::STATUS_TIMEOUT) { if(absentPolls<4) ++absentPolls;if(absentPolls>=4) cardHeld=false;return; }
  absentPolls=0;
  if(result!=MFRC522::STATUS_OK && result!=MFRC522::STATUS_COLLISION) return;
  if(rfid.PICC_Select(&rfid.uid)!=MFRC522::STATUS_OK) return;
  const String text=uidText(rfid.uid.uidByte,rfid.uid.size);
  const bool fresh=!cardHeld || text!=heldCardUid;cardHeld=true;heldCardUid=text;
  if(fresh) onCard(rfid.uid.uidByte,rfid.uid.size);
  rfid.PICC_HaltA();rfid.PCD_StopCrypto1();
}
constexpr uint32_t SESSION_LIFETIME_MS = 8UL * 60UL * 60UL * 1000UL;
struct LoginSession { String token; uint32_t started = 0; bool admin = false; };
LoginSession sessions[4];
unsigned int loginFailures = 0;
uint32_t lastLoginFailure = 0;
void securityHeaders() {
  server.sendHeader("X-Content-Type-Options", "nosniff");
  server.sendHeader("X-Frame-Options", "DENY");
  server.sendHeader("Referrer-Policy", "no-referrer");
  server.sendHeader("Permissions-Policy", "camera=(), microphone=(), geolocation=()");
}
void jsonResponse(int status, const String &body) {
  securityHeaders();
  server.sendHeader("Cache-Control", "no-store"); server.send(status, "application/json", body);
}
bool sameOriginRequest() {
  const String origin = server.header("Origin");
  return server.header("Sec-Fetch-Site") != "cross-site" &&
         (origin.isEmpty() || origin == "http://192.168.4.1") &&
         (server.method() != HTTP_POST || server.header("X-ZeroTrustUSB-Request") == "dashboard");
}
LoginSession *currentSession() {
  const String cookies = server.header("Cookie");
  int start = 0;
  while (start < (int)cookies.length()) {
    int end = cookies.indexOf(';', start); if (end < 0) end = cookies.length();
    String cookie = cookies.substring(start, end); cookie.trim();
    if (cookie.startsWith("ztusb_session=")) {
      const String token = cookie.substring(14);
      for (auto &s : sessions) {
        if (!s.token.isEmpty() && s.token == token) {
          if (millis() - s.started < SESSION_LIFETIME_MS) return &s;
          s.token = ""; s.admin = false;
        }
      }
    }
    start = end + 1;
  }
  return nullptr;
}
bool requireAdmin() {
  if (!sameOriginRequest()) { jsonResponse(403, "{\"error\":\"Origin rejected\"}"); return false; }
  auto *s = currentSession();
  if (!s) { jsonResponse(401, "{\"error\":\"Sign in first\"}"); return false; }
  if (!s->admin) { jsonResponse(403, "{\"error\":\"Admin role required\"}"); return false; }
  return true;
}
String sessionJson() { return "{\"username\":"+quote(DASHBOARD_USERNAME)+",\"role\":\"admin\"}"; }
String cardsJson() {
  String out="{\"editable\":"+String(registryWritable?"true":"false")+",\"revision\":"+String(registryRevision)+",\"needsProvisioning\":"+String(adminCount()==0?"true":"false")+",\"cards\":[";
  for(unsigned i=0;i<registry.count;++i) { const auto &c=registry.cards[i];if(i) out+=',';
    out+="{\"uid\":"+quote(uidText(c.uid,c.length))+",\"name\":"+quote(c.name)+",\"role\":"+quote(c.admin?"Admin":"Employee")+",\"enabled\":"+String(c.enabled?"true":"false")+"}";
  }return out+"]}";
}
void manageCard(const String &operation) {
  if (!requireAdmin()) return;
  if (!registryWritable) { jsonResponse(503, "{\"error\":\"Registry storage unavailable\"}"); return; }
  if(adminCount()==0) { jsonResponse(409,"{\"error\":\"Use explicit first-admin setup before ordinary card management\"}"); return; }
  // Reject before touching the shared draft: a pending admin confirmation owns it.
  if(cardManagement.pending) { jsonResponse(409,"{\"error\":\"Another card management action awaits admin RFID verification\"}"); return; }
  if(server.arg("revision")!=String(registryRevision)) { jsonResponse(409,"{\"error\":\"Card registry changed; refresh\"}");return; }
  RegisteredCard input;
  if (!parseUid(server.arg("uid"), input)) { jsonResponse(400, "{\"error\":\"UID must contain exactly 4, 7 or 10 complete hex bytes\"}"); return; }
  int index = -1;
  for (size_t i = 0; i < registry.count; ++i) if (input.length == registry.cards[i].length && memcmp(input.uid, registry.cards[i].uid, input.length) == 0) index = i;
  if (operation == "add" && index >= 0) { jsonResponse(409, "{\"error\":\"Card already registered\"}"); return; }
  if (operation != "add" && index < 0) { jsonResponse(404, "{\"error\":\"Card not found\"}"); return; }
  if (operation == "add" && registry.count >= MAX_CARDS) { jsonResponse(409, "{\"error\":\"Card limit reached (32)\"}"); return; }
  CardRegistry &next=cardManagement.next;
  next=registry;
  if (operation == "remove") {
    for (size_t i = index; i + 1 < next.count; ++i) next.cards[i] = next.cards[i + 1];
    --next.count; next.cards[next.count] = RegisteredCard();
  } else {
    if (operation == "add") { index = next.count++; next.cards[index] = input; }
    auto &card = next.cards[index];
    if (operation == "add" || server.hasArg("name")) {
      String name = server.arg("name"); name.trim();
      if (!validCardName(name)) { jsonResponse(400, "{\"error\":\"Name must be 1-60 bytes without control characters\"}"); return; }
      memset(card.name, 0, sizeof(card.name)); name.toCharArray(card.name, sizeof(card.name));
    }
    if (operation == "add" || server.hasArg("role")) {
      String role = server.arg("role"); role.toLowerCase();
      if (role != "admin" && role != "employee" && role != "user") { jsonResponse(400, "{\"error\":\"Role must be Admin or Employee\"}"); return; }
      card.admin = role == "admin";
    }
    if (server.hasArg("enabled")) {
      const String enabled = server.arg("enabled");
      if (enabled != "true" && enabled != "false") { jsonResponse(400, "{\"error\":\"Invalid enabled value\"}"); return; }
      card.enabled = enabled == "true";
    }
  }
  bool hasAdmin=false;
  for(unsigned i=0;i<next.count;++i) if(next.cards[i].enabled && next.cards[i].admin) hasAdmin=true;
  if(!hasAdmin) { jsonResponse(409,"{\"error\":\"Keep at least one active admin card; empty-admin recovery requires explicit provisioning\"}"); return; }
  // A deliberate authenticated action stages changes. A later existing admin tap commits them.
  cardManagement.operation=operation; cardManagement.uid=server.arg("uid");
  cardManagement.first=false;cardManagement.scan=scanSequence;cardManagement.pending=true; cardManagement.revision=registryRevision; cardManagement.expires=millis()+60000;
  cardManagement.result="Tap an existing registered admin RFID card within 60 seconds to confirm "+operation+" "+cardManagement.uid;
  logEvent("card-management",cardManagement.result);
  jsonResponse(202,cardsJson());
}
void loginDashboard() {
  if (!sameOriginRequest()) { jsonResponse(403, "{\"error\":\"Origin rejected\"}"); return; }
  if (loginFailures >= 5 && millis() - lastLoginFailure < 30000UL) {
    jsonResponse(429, "{\"error\":\"Try again in 30 seconds\"}"); return;
  }
  if (millis() - lastLoginFailure >= 30000UL) loginFailures = 0;
  if (server.arg("username") != DASHBOARD_USERNAME || server.arg("password") != DASHBOARD_PASSWORD) {
    ++loginFailures; lastLoginFailure = millis();
    jsonResponse(401, "{\"error\":\"Incorrect username or password\"}"); return;
  }
  loginFailures = 0;
  LoginSession *slot = currentSession();
  if (!slot) {
    slot = &sessions[0];
    for (auto &s : sessions) {
      if (s.token.isEmpty() || millis() - s.started >= SESSION_LIFETIME_MS) { slot = &s; break; }
      if (millis() - s.started > millis() - slot->started) slot = &s;
    }
  }
  byte bytes[32]; esp_fill_random(bytes, sizeof(bytes));
  String token; token.reserve(64);
  for (byte b : bytes) { char hex[3]; snprintf(hex, sizeof(hex), "%02x", b); token += hex; }
  slot->token = token; slot->started = millis(); slot->admin = true;
  server.sendHeader("Set-Cookie", "ztusb_session=" + token + "; Path=/; HttpOnly; SameSite=Strict; Max-Age=28800");
  logEvent("admin", "Browser administrator signed in."); jsonResponse(200, sessionJson());
}
void sendSpeakerState() {
  const auto audio=SpeakerAudio::snapshot();
  server.sendHeader("Cache-Control","no-store");
  auto quote=[](const char *text) {
    String out="\"";
    for(const char *p=text;*p;++p) { if(*p=='"' || *p=='\\') out+='\\';if(uint8_t(*p)>=32) out+=*p; }
    return out+"\"";
  };
  String json=String("{\"ready\":")+(audio.ready?"true":"false")+
    ",\"playing\":"+(audio.playing?"true":"false")+",\"muted\":"+(muted?"true":"false")+
    ",\"volume\":"+String(volume)+",\"autoBeep\":"+(autoBeep?"true":"false")+
    ",\"state\":"+quote(audio.state)+",\"selected\":"+quote(audio.selected)+",\"error\":"+quote(audio.error)+",\"available\":[";
  for(unsigned i=0;i<3;++i) { if(i) json+=',';json+=audio.available[i]?"true":"false"; }
  json+="],\"fileErrors\":[";
  for(unsigned i=0;i<3;++i) { if(i) json+=',';json+=quote(audio.fileErrors[i]); }
  json+="],\"tamper\":"+quote(tamperState())+",\"lux\":"+(enclosureLight.available?String(enclosureLight.lux,3):String("null"))+
    ",\"lightSampleId\":"+String(enclosureLight.sampleId);
  server.send(200,"application/json",json+"}");
}
void updateSpeaker() {
  if(!requireAdmin()) return;
  // Custom header prevents cross-origin HTML forms from changing speaker state.
  if(server.header("X-Speaker-Control")!="1") { jsonResponse(403,"{\"error\":\"Missing speaker-control header\"}");return; }
  if(server.hasArg("volume")) {
    const String value=server.arg("volume");
    if(value.length()==0 || value.length()>3) { jsonResponse(400,"{\"error\":\"Volume must be 0..100\"}");return; }
    for(unsigned i=0;i<value.length();++i) if(value[i]<'0' || value[i]>'9') { jsonResponse(400,"{\"error\":\"Volume must be 0..100\"}");return; }
    const int requested=value.toInt();
    if(requested>100) { jsonResponse(400,"{\"error\":\"Volume must be 0..100\"}");return; }
    volume=uint8_t(requested);SpeakerAudio::setLevel(volume,muted);Serial.printf("[speaker] Volume=%u%%\n",volume);
  } else if(server.arg("action")=="toggle_mute") {
    muted=!muted;SpeakerAudio::setLevel(volume,muted);Serial.printf("[speaker] %s\n",muted?"MUTED":"UNMUTED");
  } else {
    using Command=SpeakerAudio::Command;
    const String action=server.arg("action");
    if(tamperLatched && action!="stop") { jsonResponse(409,"{\"error\":\"TAMPER DETECTED: manual playback cannot interrupt the tamper alert\"}");return; }
    if(action=="voice") { if(!voiceTest()) { jsonResponse(503,"{\"error\":\"Audio worker unavailable\"}");return; } sendSpeakerState();return; }
    if(action=="repeat") { autoBeep=!autoBeep;lastBeep=millis();sendSpeakerState();return; }
    Command command;
    if(action=="beep") command=Command::Tone;
    else if(action=="fah") command=Command::Fah;
    else if(action=="nope") command=Command::Nope;
    else if(action=="approved") command=Command::Approved;
    else if(action=="stop") command=Command::Stop;
    else { jsonResponse(400,"{\"error\":\"Unknown speaker command\"}");return; }
    autoBeep=false;lastBeep=millis(); // File playback must never be interrupted by repeating beeps.
    if(!SpeakerAudio::request(command)) { jsonResponse(503,"{\"error\":\"Audio worker unavailable\"}");return; }
  }
  sendSpeakerState();
}
void provisionFirstAdmin() {
  if(!requireAdmin()) return;
  if(!registryWritable || adminCount()!=0 || cardManagement.pending) { jsonResponse(409,"{\"error\":\"Provisioning only when valid storage has no active admin and no pending action\"}");return; }
  RegisteredCard input;String name=server.arg("name");name.trim();
  if(!parseUid(server.arg("uid"),input) || !validCardName(name)) { jsonResponse(400,"{\"error\":\"Enter the scanned UID and a 1-60 byte name\"}");return; }
  if(server.arg("confirm")!="FIRST_ADMIN") { jsonResponse(400,"{\"error\":\"Explicit FIRST_ADMIN confirmation required\"}");return; }
  auto &next=cardManagement.next;next=registry;
  int index=findCard(input.uid,input.length);
  if(index<0) { if(next.count>=MAX_CARDS) { jsonResponse(409,"{\"error\":\"Registry full\"}");return; }index=next.count++; }
  input.admin=true;input.enabled=true;name.toCharArray(input.name,sizeof(input.name));next.cards[index]=input;
  cardManagement.target=input;cardManagement.first=true;cardManagement.pending=true;cardManagement.revision=registryRevision;
  cardManagement.expires=millis()+60000;cardManagement.scan=scanSequence;cardManagement.operation="first-admin provisioning";cardManagement.uid=uidText(input.uid,input.length);
  cardManagement.result="FIRST ADMIN SETUP ARMED: remove and retap exactly "+cardManagement.uid+" within60seconds. No role is saved until that tap.";
  logEvent("card-management",cardManagement.result);jsonResponse(202,cardsJson());
}
String audioJson() {
  const auto a=SpeakerAudio::snapshot();
  String out="{\"pwmReady\":"+String(a.ready?"true":"false")+",\"busy\":"+String(a.busy?"true":"false")+",\"playing\":"+String(a.playing?"true":"false")+
    ",\"state\":"+quote(a.state)+",\"selected\":"+quote(a.selected)+",\"error\":"+quote(a.error)+",\"carrierHz\":"+String(a.carrierHz)+
    ",\"volume\":"+String(volume)+",\"muted\":"+String(muted?"true":"false")+",\"autoBeep\":"+String(autoBeep?"true":"false")+",\"files\":[";
  const char *paths[]={"/audio/fah.wav","/audio/nope.wav","/audio/approved.wav"};
  for(unsigned i=0;i<3;++i) { if(i) out+=',';out+="{\"path\":"+quote(paths[i])+",\"available\":"+String(a.available[i]?"true":"false")+",\"error\":"+quote(a.fileErrors[i])+"}"; }
  return out+"]}";
}
String authorizationJson() {
  const auto &p=UsbInspector::session;
  const bool observed=UsbInspector::ready && UsbInspector::present;
  String out="{\"state\":"+quote(observed?p.name():"unavailable")+",\"reason\":"+quote(observed?p.reason:"No real USB device enumerated. Direct MAX3421E test; physical power switching and computer passthrough unavailable/unverified.")+
    ",\"insertion\":"+quote(bootId+":"+String(p.insertion))+",\"classification\":"+quote(!observed?"unavailable":!UsbInspector::identified?"identifying":p.known?"approved":"new")+
    ",\"requiredAction\":"+quote(!observed?"USB unavailable; no approval can grant hardware access":p.state==AccessState::PendingAdmin?"ADMIN APPROVAL REQUIRED":p.state==AccessState::PendingEmployee?"EMPLOYEE ID REQUIRED":p.reason)+
    ",\"granted\":"+String(observed && p.granted()?"true":"false")+",\"fault\":"+String(p.faultActive?"true":"false")+
    ",\"colour\":"+quote(p.colour())+",\"authorizingRole\":"+quote(p.roleName())+",\"authorizingId\":"+quote(p.actor)+
    ",\"computerPassthroughAvailable\":false,\"powerSwitchingAvailable\":false,\"computerDataConnected\":null,\"loadPowerEnabled\":null,\"inspectionDataEnabled\":null,\"powerSource\":\"Direct MAX3421E power unverified; TPS2116 not controlled\"}";
  return out;
}
void serveState() {
  if(!requireAdmin()) return;
  String out;out.reserve(11000);
  out="{\"bootId\":"+quote(bootId)+",\"uptimeMs\":"+number(uptimeMs())+",\"registryRevision\":"+String(registryRevision)+
    ",\"ring\":{\"ready\":"+String(ringReady?"true":"false")+",\"colour\":"+quote(ringColour)+",\"reason\":"+quote(ringReason)+",\"pin\":42,\"pixels\":16,\"brightness\":20}"+
    ",\"speaker\":"+audioJson()+",\"authorization\":"+authorizationJson()+",\"approvedDevices\":"+UsbInspector::recordsJson()+
    ",\"usbRegistryReady\":"+String(UsbInspector::registryReady()?"true":"false")+
    ",\"cardManagement\":{\"pending\":"+String(cardManagement.pending?"true":"false")+",\"message\":"+quote(cardManagement.result)+"}"+
    ",\"reader\":{\"ready\":"+String(readerReady?"true":"false")+",\"version\":"+String(readerVersion)+",\"cardReadVerified\":"+String(readerUidVerified?"true":"false")+"}"+
    ",\"card\":{\"sequence\":"+String(scanSequence)+",\"uid\":"+quote(scannedUid)+",\"name\":"+quote(scannedName)+",\"role\":"+quote(scannedRole)+",\"result\":"+quote(scannedResult)+",\"status\":"+quote(scannedStatus)+",\"scannedAtMs\":"+String(scannedAt)+"}"+
    ",\"usbHost\":{\"ready\":"+String(UsbInspector::ready?"true":"false")+",\"controllerConnected\":"+String(UsbInspector::controllerConnected?"true":"false")+",\"revision\":"+String(UsbInspector::controllerRevision)+
    ",\"present\":"+String(UsbInspector::present?"true":"false")+",\"identified\":"+String(UsbInspector::identified?"true":"false")+",\"persistentIdentity\":"+String(UsbInspector::persistentIdentity?"true":"false")+
    ",\"vid\":"+String(UsbInspector::vendorId)+",\"pid\":"+String(UsbInspector::productId)+",\"serial\":"+quote(UsbInspector::serial)+",\"manufacturer\":"+quote(UsbInspector::manufacturer)+",\"product\":"+quote(UsbInspector::product)+
    ",\"fingerprint\":"+quote(UsbInspector::fingerprint())+",\"status\":"+quote(UsbInspector::status)+",\"vbusVerified\":null,\"physicalRouting\":false}"+
    ",\"tamper\":{\"status\":"+quote(tamperState())+",\"latched\":"+String(tamperLatched?"true":"false")+",\"thresholdLux\":3.0}"+
    ",\"sensors\":{\"lightConnected\":"+String(enclosureLight.available?"true":"false")+",\"lux\":"+(enclosureLight.available?String(enclosureLight.lux,3):String("null"))+",\"lightSampleId\":"+String(enclosureLight.sampleId)+",\"powerConnected\":"+String(ina219Connected?"true":"false")+",\"ina219Status\":"+quote(ina219Connected?"INA219 CONNECTED":"SENSOR ERROR")+",\"ina219Configuration\":"+(ina219Connected?String(ina219Config):String("null"))+",\"measurementStatus\":\"not connected\",\"voltage\":null,\"current\":null,\"power\":null},\"log\":[";
  for(unsigned i=0;i<eventSize;++i) { const auto &e=events[(eventHead+EVENT_COUNT-eventSize+i)%EVENT_COUNT];if(i) out+=',';out+="{\"id\":"+String(e.id)+",\"atMs\":"+number(e.ms)+",\"kind\":"+quote(e.kind)+",\"message\":"+quote(e.message)+"}"; }
  jsonResponse(200,out+"]}");
}
bool requireInsertion() {
  if(!UsbInspector::ready || !UsbInspector::present || !UsbInspector::identified) { jsonResponse(409,"{\"error\":\"USB unavailable: no real identified insertion; no simulated approvals\"}");return false; }
  if(server.arg("insertion")!=bootId+":"+String(UsbInspector::session.insertion)) { jsonResponse(409,"{\"error\":\"USB insertion changed; refresh\"}");return false; }
  return true;
}
void usbAction(bool approve) {
  if(!requireAdmin() || !requireInsertion()) return;
  bool result=approve?UsbInspector::approveCurrent(AccessRole::DashboardAdmin,String(DASHBOARD_USERNAME),UsbInspector::session.insertion):
    UsbInspector::rejectCurrent(UsbInspector::session.insertion,"Denied by authenticated dashboard administrator");
  consumeAuthorizationAudio();jsonResponse(result?200:409,result?"{\"ok\":true,\"computerAccess\":false}":"{\"error\":\"Decision refused: check pending state, identity, light and registry\"}");
}
void manageUsb(const String &operation) {
  if(!requireAdmin()) return;
  String hash=server.arg("fingerprint");hash.toLowerCase();
  if(hash.length()!=64) { jsonResponse(400,"{\"error\":\"Full 64-character descriptor fingerprint required\"}");return; }
  for(unsigned i=0;i<64;++i) if(!isxdigit((unsigned char)hash[i])) { jsonResponse(400,"{\"error\":\"Fingerprint must be hexadecimal\"}");return; }
  uint16_t vid=0,pid=0;
  if(operation=="add") {
    for(const char *key:{"vid","pid"}) { const String text=server.arg(key);if(text.length()!=4) { jsonResponse(400,"{\"error\":\"VID/PID must be four hex digits\"}");return; }for(unsigned i=0;i<4;++i) if(!isxdigit((unsigned char)text[i])) { jsonResponse(400,"{\"error\":\"VID/PID must be hexadecimal\"}");return; } }
    vid=strtoul(server.arg("vid").c_str(),nullptr,16);pid=strtoul(server.arg("pid").c_str(),nullptr,16);
  }
  if(operation=="update" && server.arg("enabled")!="true" && server.arg("enabled")!="false") { jsonResponse(400,"{\"error\":\"Expected enabled=true or false\"}");return; }
  const bool result=UsbInspector::manageApproval(operation,hash,vid,pid,server.arg("serial"),server.arg("manufacturer"),server.arg("product"),server.arg("enabled")!="false");
  consumeAuthorizationAudio();jsonResponse(result?200:409,result?"{\"ok\":true}":"{\"error\":\"USB record operation failed: check existence, capacity and storage\"}");
}
void serveDashboard() {
  securityHeaders();
  if(!filesystemReady) { server.send(503,"text/plain","LittleFS unavailable; upload filesystem. No formatting was performed.");return; }
  File policy=LittleFS.open("/dashboard.csp","r");if(!policy) { server.send(503,"text/plain","Upload filesystem including dashboard.csp");return; }
  String csp=policy.readString();policy.close();csp.trim();server.sendHeader("Content-Security-Policy",csp);
  const bool gzip=server.header("Accept-Encoding").indexOf("gzip")>=0 && LittleFS.exists("/index.html.gz");
  File page=LittleFS.open(gzip?"/index.html.gz":"/index.html","r");if(!page) { server.send(404,"text/plain","Dashboard missing; upload filesystem");return; }
  server.sendHeader("Cache-Control","no-store");server.sendHeader("Vary","Accept-Encoding");server.streamFile(page,"text/html; charset=utf-8");page.close();
}
void setup() {
  // Permanent safe defaults; authorization never commands computer passthrough.
  digitalWrite(UsbSwitchPins::OE,HIGH);pinMode(UsbSwitchPins::OE,OUTPUT);
  digitalWrite(48,LOW);pinMode(48,OUTPUT);digitalWrite(UsbSwitchPins::S,LOW);pinMode(UsbSwitchPins::S,OUTPUT);
  for(uint8_t cs:{uint8_t(6),uint8_t(8),uint8_t(10)}) { digitalWrite(cs,HIGH);pinMode(cs,OUTPUT); }
  Serial.begin(115200);bootId=String(esp_random(),HEX)+String(esp_random(),HEX);
  statusRing.begin();statusRing.setBrightness(20);
  ringReady=statusRing.getPixels()!=nullptr;
  if(ringReady) { statusRing.fill(statusRing.Color(255,0,0));statusRing.show(); }
  Serial.printf("[RGB] %s | GPIO42 | 16 GRB pixels | brightness=20/255 | startup RED\n",ringReady?"initialized":"allocation failed");
  logEvent("system","RFID roles + restored dashboard. OE14 HIGH/EN48 LOW; computer passthrough and TPS2116 UNVERIFIED; GPIO21/47 untouched.");
  i2cReady=Wire.begin(17,18,100000);if(i2cReady) Wire.setTimeOut(25);
  serviceIna219(true);
  filesystemReady=LittleFS.begin(false);
  logEvent("filesystem",filesystemReady?"LittleFS mounted without formatting":"LittleFS unavailable; no formatting performed");
  SpeakerAudio::setLevel(volume,muted);SpeakerAudio::begin(filesystemReady);
  // Bring the AP up before RFID/NVS initialization. No Serial connection wait.
  WiFi.mode(WIFI_AP);WiFi.softAPConfig(IPAddress(192,168,4,1),IPAddress(192,168,4,1),IPAddress(255,255,255,0));
  const bool ap=WiFi.softAP(AP_SSID,AP_PASSWORD,1,false,4);
  logEvent("network",ap?"AP ready: "+String(AP_SSID)+" http://192.168.4.1":"AP startup failed");
  const char *headers[]={"Cookie","Origin","Sec-Fetch-Site","X-ZeroTrustUSB-Request","X-Speaker-Control","Accept-Encoding"};server.collectHeaders(headers,6);
  server.on("/",HTTP_GET,serveDashboard);
  server.on("/api/login",HTTP_POST,loginDashboard);
  server.on("/api/session",HTTP_GET,[]{if(requireAdmin()) jsonResponse(200,sessionJson());});
  server.on("/api/logout",HTTP_POST,[]{if(!requireAdmin()) return;auto *s=currentSession();s->token="";s->admin=false;server.sendHeader("Set-Cookie","ztusb_session=; Path=/; HttpOnly; SameSite=Strict; Max-Age=0");jsonResponse(200,"{\"ok\":true}");});
  server.on("/api/state",HTTP_GET,serveState);
  server.on("/api/cards",HTTP_GET,[]{if(requireAdmin()) jsonResponse(200,cardsJson());});
  server.on("/api/cards/add",HTTP_POST,[]{manageCard("add");});server.on("/api/cards/update",HTTP_POST,[]{manageCard("update");});server.on("/api/cards/remove",HTTP_POST,[]{manageCard("remove");});
  server.on("/api/cards/provision",HTTP_POST,provisionFirstAdmin);
  server.on("/api/usb/approve",HTTP_POST,[]{usbAction(true);});server.on("/api/usb/reject",HTTP_POST,[]{usbAction(false);});
  server.on("/api/usb/card-deny",HTTP_POST,[]{if(!requireAdmin() || !requireInsertion()) return;armCardDeny();jsonResponse(200,"{\"ok\":true}");});
  server.on("/api/usb/approvals/add",HTTP_POST,[]{manageUsb("add");});server.on("/api/usb/approvals/update",HTTP_POST,[]{manageUsb("update");});server.on("/api/usb/approvals/remove",HTTP_POST,[]{manageUsb("remove");});
  server.on("/api/usb/approvals/revoke",HTTP_POST,[]{manageUsb("remove");});
  server.on("/api/usb/session/revoke",HTTP_POST,[]{if(!requireAdmin() || !requireInsertion()) return;UsbInspector::session.deny("Session revoked by dashboard admin",millis());UsbInspector::syncSession();consumeAuthorizationAudio();jsonResponse(200,"{\"ok\":true}");});
  server.on("/api/speaker",HTTP_GET,[]{if(requireAdmin()) sendSpeakerState();});server.on("/api/speaker",HTTP_POST,updateSpeaker);
  server.on("/api/rfid/clear",HTTP_POST,[]{if(!requireAdmin()) return;scannedUid=scannedName="";scannedRole="None";scannedStatus="Last scan cleared";scannedResult="no_scan";jsonResponse(200,"{\"ok\":true}");});
  server.onNotFound([]{jsonResponse(404,"{\"error\":\"Unknown endpoint; no simulation or hardware control available\"}");});server.begin();
  loadRegistry();logEvent("registry",String(registry.count)+" saved cards loaded; active admins="+String(adminCount()));
  SPI.begin(12,13,11,8);beginTft();initializeRfid();readerVersion=rfid.PCD_ReadRegister(MFRC522::VersionReg);readerReady=readerVersion!=0 && readerVersion!=0xff;
  Serial.printf("[RFID] version=0x%02X | SS8 RST7 SCK12 MOSI11 MISO13 | %s\n",readerVersion,readerReady?"SPI responds; tap card to verify UID":"unavailable");
  UsbInspector::begin();
  logEvent("usb","Only real MAX3421E callbacks create USB sessions. Front data/load remain disabled; no PORT2 or TPS controls.");
}
void loop() {
  serviceSerial();serviceLight();serviceIna219();pollRfid();
  digitalWrite(6,HIGH);digitalWrite(8,HIGH);UsbInspector::poll();
  applyLightSafety();
  if(UsbInspector::session.faultActive && usbConditionsAllow() &&
     (strstr(UsbInspector::session.reason,"TAMPER") || strstr(UsbInspector::session.reason,"SENSOR ERROR") || strstr(UsbInspector::session.reason,"Light unavailable"))) {
    UsbInspector::session.clearFault(millis());UsbInspector::syncSession();
  }
  UsbInspector::session.tick(millis());consumeAuthorizationAudio();serviceRing();
  serviceBeep();server.handleClient();serviceLight();serviceTft();delay(1);
}
