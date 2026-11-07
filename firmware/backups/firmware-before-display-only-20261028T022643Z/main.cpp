#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <LittleFS.h>
#include <SPI.h>
#include <MFRC522.h>
#include <Adafruit_NeoPixel.h>
#include <Preferences.h>
#include <esp_system.h>
#include <esp_timer.h>
#include <freertos/task.h>
#include "enclosure_light.h"
#include "power_monitor.h"
#include "status_display.h"
#include "usb_inspector.h"
#include "inspection_hardware.h"
#include "speaker_feedback.h"
#include "secrets.h"

constexpr int RFID_SS = 8, RFID_RST = 7;
constexpr int SPI_MOSI = 11, SPI_MISO = 13, SPI_SCK = 12;
constexpr int RGB_PIN = 42, SWITCH_PIN = 2, TFT_CS = 6, USB_CS = 10;
constexpr int TFT_DC = 5;
constexpr int I2C_SDA = 17, I2C_SCL = 18;
// CONFIGURE THIS: 16 is a placeholder, NOT a measured ring size.
constexpr uint16_t RGB_LED_COUNT = 16;
constexpr uint8_t RING_BRIGHTNESS = 20;
static_assert(RGB_LED_COUNT > 0, "Set your actual NeoPixel count");

WebServer server(80);
MFRC522 reader(RFID_SS, RFID_RST);
Adafruit_NeoPixel ring(RGB_LED_COUNT, RGB_PIN, NEO_GRB + NEO_KHZ800);
StatusDisplay statusDisplay(&SPI, TFT_CS, TFT_DC);
bool accessPointReady = false;
bool filesystemReady = false, readerReady = false;
byte readerVersion = 0;
uint64_t readerCheckedAtMs = 0;
String bootId;
constexpr bool demoBlinkEnabled = false; // Separate LED blink remains disabled.
EnclosureLight enclosureLight;
PowerMonitor powerMonitor;
bool i2cReady = false;
constexpr float TAMPER_LUX_THRESHOLD = 5.0f;
bool tamperLatched = false;
uint64_t tamperAtMs = 0;
float tamperLux = NAN;
bool tamperStorageReady = false;
bool simulatedUsbConnected = false;
void updateRing();
void authorizeAttachedUsb();
uint64_t uptimeMs() { return esp_timer_get_time() / 1000ULL; }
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
String number(uint64_t value) {
  char b[24]; snprintf(b, sizeof(b), "%llu", (unsigned long long)value); return b;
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

bool saveTamper(bool active) {
  Preferences preferences;
  if (!preferences.begin("ztusb-tamper", false)) return false;
  const bool saved = preferences.putBool("latched", active) == sizeof(bool);
  preferences.end();
  return saved;
}
void loadTamper() {
  Preferences preferences;
  tamperStorageReady = preferences.begin("ztusb-tamper", false);
  tamperLatched = !tamperStorageReady || preferences.getBool("latched", false);
  if (tamperStorageReady) preferences.end();
  if (tamperLatched) logEvent("tamper", "TAMPERED: stored lock or unavailable tamper storage. Administrator reset required; physical USB cutoff not integrated.");
}
bool lightAllowsUsb() {
  return !tamperLatched && enclosureLight.available &&
         isfinite(enclosureLight.lux) && enclosureLight.lux >= TAMPER_LUX_THRESHOLD &&
         uptimeMs() - enclosureLight.sampledAtMs <= 1500;
}

void pollEnclosureLight() {
  if (!i2cReady || !enclosureLight.poll(millis(), uptimeMs())) return;
  static bool wasAvailable = false;
  if (enclosureLight.available != wasAvailable) {
    logEvent("light", enclosureLight.available ? "Enclosure light: VEML7700 connected." :
             "Enclosure light: Sensor unavailable.");
    wasAvailable = enclosureLight.available;
  }
  if (enclosureLight.available) {
    if (enclosureLight.lux < TAMPER_LUX_THRESHOLD && !tamperLatched) {
      tamperLatched = true;
      // Cut the outputs before any NVS or logging operation.
      InspectionHardware::block();
      UsbInspector::session.fault("Tamper latch active: enclosure light / stored lock",millis());
      UsbInspector::syncSession();
      tamperAtMs = enclosureLight.sampledAtMs;
      tamperLux = enclosureLight.lux;
      tamperStorageReady = saveTamper(true);
      logEvent("tamper", "TAMPERED: enclosure light " + String(tamperLux, 2) +
               " lux is below 5.00 lux. USB requests blocked by policy; physical USB cutoff not integrated.");
      if (!tamperStorageReady) logEvent("tamper", "Could not persist tamper latch. Lock remains active this boot.");
    }
    Serial.printf("[light sample %lu @ %llu ms] Enclosure light: %.2f lux | VEML7700 connected\n",
                  (unsigned long)enclosureLight.sampleId,
                  (unsigned long long)enclosureLight.sampledAtMs, enclosureLight.lux);
  } else {
    if(millis()>1500) {
      InspectionHardware::block(); UsbInspector::session.fault("Enclosure light unavailable, stale or below existing 5 lux policy",millis()); UsbInspector::syncSession();
    }
    Serial.println("Enclosure light: Sensor unavailable.");
  }
  if (!lightAllowsUsb() && simulatedUsbConnected) {
    simulatedUsbConnected = false;
    logEvent("simulation", "SIMULATED USB cutoff: data disconnected and power OFF. No physical USB hardware controlled.");
  }
  updateRing();
}

void pollPowerMonitor() {
  if (!i2cReady || !powerMonitor.poll(millis(), uptimeMs())) return;
  static bool wasAvailable = false;
  if (powerMonitor.available != wasAvailable) {
    logEvent("power", powerMonitor.available ? "INA219 connected; real power telemetry available." :
             "INA219: Sensor unavailable.");
    wasAvailable = powerMonitor.available;
  }
  if (powerMonitor.available) {
    Serial.printf("[power sample %lu @ %llu ms] INA219: %.3f V | %.2f mA | %.2f mW\n",
                  (unsigned long)powerMonitor.sampleId, (unsigned long long)powerMonitor.sampledAtMs,
                  powerMonitor.volts, powerMonitor.milliamps, powerMonitor.milliwatts);
  } else Serial.println("INA219: Sensor unavailable.");
}

enum class Recognition { None, Admin, Employee, Unknown };
enum class UsbAuthorization { None, Awaiting, Denied };
bool rfidScanInProgress = false;
uint32_t scanIndicationStarted = 0;
Recognition recognition = Recognition::None;
UsbAuthorization usbAuthorization = UsbAuthorization::None;
String scannedUid;
uint64_t scannedAt = 0;
uint32_t scanSequence = 0, requestId = 0;
bool inserted = false;
constexpr size_t MAX_CARDS = 32;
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
    resetRegistry(registry); registry.count = 2;
    parseUid("63 DE 5E F6", registry.cards[0]); strcpy(registry.cards[0].name, "admin-Aayush"); registry.cards[0].admin = true;
    parseUid("83 96 62 19", registry.cards[1]); strcpy(registry.cards[1].name, "Shreya");
    registryWritable = saveRegistry(registry);
    logEvent("registry", registryWritable ? "Explicit preconfigured provisioning saved to separate admin/employee stores." : "Could not save default registry; editing unavailable.");
    return;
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
  registryWritable = roleStored || saveRegistry(registry);
  logEvent("registry", "Loaded " + String(registry.count) + " saved cards from NVS.");
}
struct CardManagement {
  bool pending=false; uint32_t expires=0,revision=0;
  CardRegistry next; String operation,uid,result="No management action pending";
} cardManagement;
void verifyCardManagement(bool admin,const String &actor) {
  if(!cardManagement.pending) return;
  cardManagement.pending=false;
  if(!admin || int32_t(millis()-cardManagement.expires)>=0 || cardManagement.revision!=registryRevision) {
    cardManagement.result="Management rejected: fresh existing admin card and unchanged registry required";
  } else if(!saveRegistry(cardManagement.next)) {
    cardManagement.result="Management failed: registry storage error; no changes applied";
  } else {
    registry=cardManagement.next; ++registryRevision;
    cardManagement.result="Card "+cardManagement.operation+" committed for "+cardManagement.uid+"; verified by "+actor;
    UsbInspector::revoke("Card registry changed; unplug and verify again");
  }
  logEvent("card-management",cardManagement.result);
}

const char *recognitionName() {
  switch (recognition) {
    case Recognition::Admin: return "admin_recognized";
    case Recognition::Employee: return "employee_recognized";
    case Recognition::Unknown: return "access_denied";
    default: return "no_scan";
  }
}
const char *cardName() {
  return recognition == Recognition::Admin || recognition == Recognition::Employee ? recognizedName.c_str() :
         recognition == Recognition::Unknown ? "Unrecognized" : "";
}
const char *cardRole() {
  return recognition == Recognition::Admin ? "Admin" :
         recognition == Recognition::Employee ? "Employee" : "None";
}
const char *cardColour() {
  return recognition == Recognition::Admin ? "BLUE" :
         recognition == Recognition::Employee ? "GREEN" :
         "RED";
}
const char *usbState() {
  if (tamperLatched) return "blocked_tamper";
  if (!lightAllowsUsb()) return "blocked_sensor";
  return UsbInspector::session.pending()?"awaiting_approval":UsbInspector::session.state==AccessState::Denied?"denied":"none";
}
String rgbColour;
const char *ringReason = "No card scanned";
void updateRing() {
  const auto &policy=UsbInspector::session;
  const String wanted=policy.colour();
  ringReason=policy.reason;
  if(wanted==rgbColour) return;
  rgbColour=wanted;
  const uint32_t colour=wanted=="GREEN"?ring.Color(0,255,0):wanted=="BLUE"?ring.Color(0,0,255):wanted=="YELLOW"?ring.Color(255,180,0):ring.Color(255,0,0);
  ring.fill(colour); ring.show();
}

bool uidMatches(const MFRC522::Uid &uid,const byte *value,byte length) {
  return uid.size==length && memcmp(uid.uidByte,value,length)==0;
}
String uidText(const MFRC522::Uid &uid) {
  String out;
  for (byte i = 0; i < uid.size; ++i) {
    if (i) out += ' ';
    char b[3]; snprintf(b, sizeof(b), "%02X", uid.uidByte[i]); out += b;
  }
  return out;
}
MFRC522::Uid heldUid = {};
bool cardHeld = false;
uint8_t absentPolls = 0;
void pollReaderConnection() {
  static uint32_t lastCheck = 0;
  const uint32_t now = millis();
  if (now - lastCheck < 1000UL) return;
  lastCheck = now;
  digitalWrite(TFT_CS, HIGH); digitalWrite(USB_CS, HIGH);
  byte version = reader.PCD_ReadRegister(MFRC522::VersionReg);
  bool responding = version != 0x00 && version != 0xFF;
  if (responding && !readerReady) {
    // Reconfigure a reader that was absent at boot or lost power. The library
    // has a short reset wait; this only runs on a connection transition.
    reader.PCD_Init();
    version = reader.PCD_ReadRegister(MFRC522::VersionReg);
    responding = version != 0x00 && version != 0xFF;
  }
  readerVersion = version;
  readerCheckedAtMs = uptimeMs();
  if (responding != readerReady) {
    readerReady = responding;
    if(!responding) {
      InspectionHardware::block(); UsbInspector::session.fault("RFID reader unavailable",millis()); UsbInspector::syncSession();
    }
    cardHeld = false; absentPolls = 0;
    logEvent("reader", responding ? "MFRC522 connected; card scanning active." :
             "MFRC522 unavailable. Check 3V3 and SPI wiring; last scan retained.");
  }
}
void pollReader() {
  pollReaderConnection();
  if (rfidScanInProgress && millis() - scanIndicationStarted >= 300UL) {
    rfidScanInProgress = false;
    updateRing();
  }
  static uint32_t lastPoll = 0;
  if(cardManagement.pending && int32_t(millis()-cardManagement.expires)>=0) {
    cardManagement.pending=false; cardManagement.result="Card management timed out; no changes applied";
    logEvent("card-management",cardManagement.result);
  }
  if (!readerReady || millis() - lastPoll < 120UL) return;
  lastPoll = millis();
  digitalWrite(TFT_CS, HIGH); digitalWrite(USB_CS, HIGH);
  byte atqa[2], length = sizeof(atqa);
  // WUPA also detects a card we halted on the previous poll.
  const auto status = reader.PICC_WakeupA(atqa, &length);
  if (status == MFRC522::STATUS_TIMEOUT) {
    if (absentPolls < 4) ++absentPolls;
    if (absentPolls >= 4) cardHeld = false;
    return; // Keep the last scan visible.
  }
  absentPolls = 0;
  if (status != MFRC522::STATUS_OK && status != MFRC522::STATUS_COLLISION) return;
  if (!reader.PICC_ReadCardSerial()) return;
  if (!cardHeld || !uidMatches(reader.uid, heldUid.uidByte, heldUid.size)) {
    rfidScanInProgress = true; scanIndicationStarted = millis();
    heldUid = reader.uid; cardHeld = true;
    scannedUid = uidText(reader.uid); scannedAt = uptimeMs(); ++scanSequence;
    recognition = Recognition::Unknown; recognizedName = "";
    for (size_t i = 0; i < registry.count; ++i) {
      const auto &card = registry.cards[i];
      if (card.enabled && uidMatches(reader.uid, card.uid, card.length)) {
        recognizedName = card.name;
        recognition = card.admin ? Recognition::Admin : Recognition::Employee;
        break;
      }
    }
    if (recognition == Recognition::Unknown) {
      simulatedUsbConnected = false;
      if (usbAuthorization == UsbAuthorization::Awaiting) usbAuthorization = UsbAuthorization::Denied;
    } else if (usbAuthorization == UsbAuthorization::Denied) {
      usbAuthorization = UsbAuthorization::None; // Clear old denial indication, not grant access.
    }
    logEvent("rfid", scannedUid + " | " + cardName() + " | " + cardRole() + " | " + recognitionName());
    if(cardManagement.pending) verifyCardManagement(recognition==Recognition::Admin,scannedUid);
    else authorizeAttachedUsb(); // Management verification never authorizes USB.
    updateRing();
  }
  reader.PICC_HaltA(); reader.PCD_StopCrypto1();
}
void authorizeAttachedUsb() {
  if (!UsbInspector::present) return;
  simulatedUsbConnected = false; // Independent demo must never authorize a real device.
  usbAuthorization = UsbAuthorization::None; // Real-device policy has its own card decision.
  UsbInspector::card(recognition == Recognition::Admin, recognition == Recognition::Employee,
                     lightAllowsUsb() && readerReady,scannedUid+" / "+cardName());
  logEvent("usb", UsbInspector::identity + " | " + UsbInspector::status);
}
void pollUsbPolicy() {
  auto &policy=UsbInspector::session;
  // Fault checks precede host work and HTTP authorization. ST is never a fault input.
  const char *fault=nullptr;
  if(!InspectionHardware::protectionReady) fault="Protection GPIO interrupt initialization failed";
  else if(InspectionHardware::fault()) fault="Current Limit FLT: current limit / thermal shutdown";
  else if(tamperLatched) fault="Tamper latch active: enclosure light / stored lock";
  else if(millis()>1500 && !lightAllowsUsb()) fault="Enclosure light unavailable, stale or below existing 5 lux policy";
  else if(!readerReady) fault="RFID reader unavailable";
  if(fault) { InspectionHardware::block(); policy.fault(fault,millis()); }
  static uint32_t lastRegistry=registryRevision;
  if(lastRegistry!=registryRevision) UsbInspector::revoke("Card registry changed; unplug and verify again");
  lastRegistry=registryRevision;
  policy.tick(millis());
  // Approval changes authorization only. Inspection always uses PORT1 / VIN2.
  InspectionHardware::apply(!policy.faultActive && lightAllowsUsb() && readerReady);
  UsbInspector::poll(); UsbInspector::syncSession(); updateRing();
}

void pollSpeaker() {
  const auto &p=UsbInspector::session;
  static uint32_t last=0,lastScan=0; static bool wasGranted=false,baseline=false;
  if(!baseline) { last=p.sequence; lastScan=scanSequence; wasGranted=p.granted(); baseline=SpeakerAudio::snapshot().ready; return; }
  if(wasGranted && !p.granted()) SpeakerAudio::stopStaleApproval();
  const bool wrong=lastScan!=scanSequence &&
    (recognition==Recognition::Unknown || (recognition==Recognition::Employee && !p.known) || (recognition==Recognition::Admin && p.known));
  const auto cue=authorizationSpeakerCue(last!=p.sequence,wasGranted,p,wrong);
  if(cue!=SpeakerCue::None) SpeakerAudio::request(SpeakerAudio::commandFor(cue));
  wasGranted=p.granted(); last=p.sequence; lastScan=scanSequence;
}

void setInsertion(bool value) {
  inserted=value; ++requestId;
  logEvent("switch",value?"Insertion switch active; authorization still requires MAX3421E enumeration":"Insertion switch released; MAX3421E removal clears the USB session");
}

void pollSwitch() {
  static int candidate = HIGH;
  static uint32_t candidateSince = 0;
  const int raw = digitalRead(SWITCH_PIN);
  if (raw != candidate) { candidate = raw; candidateSince = millis(); }
  if (millis() - candidateSince >= 40UL && (candidate == LOW) != inserted) setInsertion(candidate == LOW);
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
String sessionJson() { return "{\"username\":" + quote(DASHBOARD_USERNAME) + ",\"role\":\"admin\"}"; }
String cardsJson() {
  String body = "{\"editable\":" + String(registryWritable ? "true" : "false") + ",\"revision\":" + String(registryRevision) + ",\"cards\":[";
  for (size_t i = 0; i < registry.count; ++i) {
    const auto &card = registry.cards[i];
    MFRC522::Uid uid = {}; uid.size = card.length; memcpy(uid.uidByte, card.uid, card.length);
    if (i) body += ',';
    body += "{\"uid\":" + quote(uidText(uid)) + ",\"name\":" + quote(card.name) + ",\"role\":" + quote(card.admin ? "Admin" : "Employee") + ",\"enabled\":" + String(card.enabled ? "true" : "false") + "}";
  }
  return body + "]}";
}
void manageCard(const String &operation) {
  if (!requireAdmin()) return;
  if (!registryWritable) { jsonResponse(503, "{\"error\":\"Registry storage unavailable\"}"); return; }
  // Reject before touching the shared draft: a pending admin confirmation owns it.
  if(cardManagement.pending) { jsonResponse(409,"{\"error\":\"Another card management action awaits admin RFID verification\"}"); return; }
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
  cardManagement.pending=true; cardManagement.revision=registryRevision; cardManagement.expires=millis()+60000;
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
String authorizationJson() {
  const auto &p=UsbInspector::session;
  String out="{\"state\":"+quote(p.name())+",\"reason\":"+quote(p.reason)+",\"colour\":"+quote(p.colour());
  out+=",\"insertion\":"+quote(bootId+":"+String(p.insertion))+",\"sequence\":"+String(p.sequence);
  out+=",\"changedAtMs\":"+String(p.changed)+",\"deadlineMs\":"+String(p.pending()?p.deadline:0);
  out+=",\"classification\":"+quote(!p.present?"none":!UsbInspector::identified?"identifying":p.known?"approved":"new");
  out+=",\"requiredAction\":"+quote(p.state==AccessState::PendingAdmin?"Admin approval required.":p.state==AccessState::PendingEmployee?"Employee verification required.":p.reason);
  out+=",\"granted\":"+String(p.granted()?"true":"false")+",\"fault\":"+String(p.faultActive?"true":"false");
  out+=",\"authorizingRole\":"+quote(p.roleName())+",\"authorizingId\":"+quote(p.actor);
  out+=",\"inspectionOnly\":true,\"computerPassthroughAvailable\":false,\"computerDataConnected\":false";
  out+=",\"inspectionDataEnabled\":"+String(InspectionHardware::dataEnabled && !InspectionHardware::fault()?"true":"false");
  out+=",\"loadPowerEnabled\":"+String(InspectionHardware::loadEnabled && !InspectionHardware::fault()?"true":"false");
  out+=",\"currentLimitFault\":"+String(InspectionHardware::currentLimitFault()?"true":"false")+",\"powerSource\":"+quote(InspectionHardware::source());
  out+=",\"protectionInterruptReady\":"+String(InspectionHardware::protectionReady?"true":"false");
  out+=",\"numericElectricalCutoffsConfigured\":false,\"fingerprint\":"+quote(UsbInspector::fingerprint());
  return out+"}";
}
bool requireInsertion() {
  if(server.arg("insertion")!=bootId+":"+String(UsbInspector::session.insertion)) {
    jsonResponse(409,"{\"error\":\"USB insertion changed; refresh and retry\"}"); return false;
  }
  return true;
}
String audioJson() {
  const auto audio=SpeakerAudio::snapshot();
  String body="{\"pin\":16,\"pwmReady\":"+String(audio.ready?"true":"false");
  body+=",\"busy\":"+String(audio.busy?"true":"false")+",\"playing\":"+String(audio.playing?"true":"false");
  body+=",\"state\":"+quote(audio.state)+",\"selected\":"+quote(audio.selected)+",\"error\":"+quote(audio.error);
  body+=",\"carrierHz\":"+String(audio.carrierHz)+",\"volumeGain\":0.0625,\"playbackVerified\":false,\"files\":[";
  const char *paths[]={"/audio/fah.wav","/audio/nope.wav","/audio/approved.wav"};
  for(unsigned i=0;i<3;++i) {
    if(i) body+=',';
    body+="{\"path\":"+quote(paths[i])+",\"available\":"+String(audio.available[i]?"true":"false")+",\"error\":"+quote(audio.fileErrors[i])+"}";
  }
  return body+"]}";
}
void serveState() {
  if (!requireAdmin()) return; // Card identities and event logs are authenticated telemetry.
  String body; body.reserve(10000);
  body = "{\"bootId\":" + quote(bootId) + ",\"uptimeMs\":" + number(uptimeMs());
  body += ",\"demo\":{\"blinkEnabled\":" + String(demoBlinkEnabled ? "true" : "false") + "}";
  body += ",\"registryRevision\":" + String(registryRevision);
  body += ",\"speaker\":" + audioJson();
  body += ",\"authorization\":"+authorizationJson()+",\"approvedDevices\":"+UsbInspector::recordsJson();
  body += ",\"cardManagement\":{\"pending\":"+String(cardManagement.pending?"true":"false")+",\"message\":"+quote(cardManagement.result)+"}";
  body += ",\"usbHost\":{\"ready\":" + String(UsbInspector::ready ? "true" : "false");
  body += ",\"controllerConnected\":" + String(UsbInspector::controllerConnected ? "true" : "false");
  body += ",\"revision\":" + String(UsbInspector::controllerRevision) + ",\"vbusVerified\":null";
  body += ",\"enumerated\":" + String(UsbInspector::present ? "true" : "false");
  body += ",\"vid\":" + String(UsbInspector::vendorId) + ",\"pid\":" + String(UsbInspector::productId);
  body += ",\"present\":" + String(UsbInspector::present ? "true" : "false");
  body += ",\"identified\":" + String(UsbInspector::identified ? "true" : "false");
  body += ",\"approved\":" + String(UsbInspector::approved ? "true" : "false");
  body += ",\"accessGranted\":" + String(UsbInspector::accessGranted && lightAllowsUsb() && readerReady ? "true" : "false");
  body += ",\"physicalRouting\":false,\"identity\":" + quote(UsbInspector::identity);
  body += ",\"feedback\":" + quote(UsbInspector::feedback==UsbCardFeedback::Admin ? "admin" :
    UsbInspector::feedback==UsbCardFeedback::Employee ? "employee" :
    UsbInspector::feedback==UsbCardFeedback::Denied ? "denied" : "waiting");
  body += ",\"manufacturer\":"+quote(UsbInspector::manufacturer)+",\"product\":"+quote(UsbInspector::product);
  body += ",\"persistentIdentity\":"+String(UsbInspector::persistentIdentity?"true":"false");
  body += ",\"serial\":" + quote(UsbInspector::serial) + ",\"status\":" + quote(UsbInspector::status) + "}";
  body += ",\"tamper\":{\"latched\":" + String(tamperLatched ? "true" : "false");
  body += ",\"thresholdLux\":5.00,\"usbPolicyBlocked\":" + String(lightAllowsUsb() ? "false" : "true");
  body += ",\"physicalCutoffIntegrated\":false,\"inspectionCutoffCommanded\":true,\"atMs\":" + (tamperAtMs ? number(tamperAtMs) : String("null"));
  body += ",\"triggerLux\":" + (isfinite(tamperLux) ? String(tamperLux, 2) : String("null")) + "}";
  const bool simulatedOn = simulatedUsbConnected && lightAllowsUsb();
  body += ",\"usbSimulation\":{\"hardwareControlled\":false,\"dataConnected\":" + String(simulatedOn ? "true" : "false");
  body += ",\"powerOn\":" + String(simulatedOn ? "true" : "false") + "}";
  body += ",\"display\":{\"driverInitialized\":" + String(statusDisplay.driverInitialized() ? "true" : "false");
  body += ",\"controller\":\"HX8357D\",\"width\":480,\"height\":320,\"cs\":6,\"dc\":5";
  body += ",\"spiHz\":" + String(StatusDisplay::SPI_CLOCK_HZ) + ",\"panelVerified\":false}";
  body += ",\"reader\":{\"ready\":" + String(readerReady ? "true" : "false") + ",\"version\":" + String(readerVersion);
  body += ",\"checkedAtMs\":" + number(readerCheckedAtMs) + "}";
  body += ",\"card\":{\"sequence\":" + String(scanSequence) + ",\"uid\":" + quote(scannedUid);
  body += ",\"name\":" + quote(cardName()) + ",\"role\":" + quote(cardRole()) + ",\"result\":" + quote(recognitionName());
  body += ",\"scannedAtMs\":" + (recognition == Recognition::None ? String("null") : number(scannedAt));
  body += ",\"colour\":" + quote(cardColour()) + "}";
  body += ",\"rgb\":{\"colour\":" + quote(rgbColour) + ",\"ledCount\":" + String(RGB_LED_COUNT);
  body += ",\"pin\":" + String(RGB_PIN) + ",\"reason\":" + quote(ringReason) + ",\"scanning\":" + String(rfidScanInProgress ? "true" : "false") + "}";
  body += ",\"usb\":{\"state\":" + quote(usbState()) + ",\"requestId\":" + String(requestId);
  body += ",\"switchInserted\":" + String(inserted ? "true" : "false") + ",\"inspectionIntegrated\":true,\"routingIntegrated\":false,\"powerIntegrated\":true}";
  body += ",\"sensors\":{\"integrated\":true,\"lightIntegrated\":true,\"powerIntegrated\":true";
  body += ",\"powerConnected\":" + String(powerMonitor.available ? "true" : "false");
  body += ",\"powerStatus\":" + quote(powerMonitor.available ? "Connected" : "Sensor unavailable.");
  body += ",\"voltage\":" + (powerMonitor.available ? String(powerMonitor.volts, 3) : String("null"));
  body += ",\"current\":" + (powerMonitor.available ? String(powerMonitor.milliamps, 2) : String("null"));
  body += ",\"power\":" + (powerMonitor.available ? String(powerMonitor.milliwatts, 2) : String("null"));
  body += ",\"powerSampleId\":" + String(powerMonitor.sampleId);
  body += ",\"powerSampledAtMs\":" + (powerMonitor.available ? number(powerMonitor.sampledAtMs) : String("null"));
  body += ",\"lightConnected\":" + String(enclosureLight.available ? "true" : "false");
  body += ",\"lightStatus\":" + quote(enclosureLight.available ? "Connected" : "Sensor unavailable.");
  body += ",\"lux\":" + (enclosureLight.available ? String(enclosureLight.lux, 2) : String("null"));
  body += ",\"lightSampleId\":" + String(enclosureLight.sampleId);
  body += ",\"lightSampledAtMs\":" + (enclosureLight.available ? number(enclosureLight.sampledAtMs) : String("null"));
  body += "},\"log\":[";
  for (size_t i = 0; i < eventSize; ++i) {
    const auto &e = events[(eventHead + EVENT_COUNT - eventSize + i) % EVENT_COUNT];
    if (i) body += ',';
    body += "{\"id\":" + String(e.id) + ",\"atMs\":" + number(e.ms) + ",\"kind\":" + quote(e.kind) + ",\"message\":" + quote(e.message) + "}";
  }
  body += "]}"; jsonResponse(200, body);
}
void serveDashboard() {
  securityHeaders();
  if (!filesystemReady) { server.send(503, "text/plain", "Upload the LittleFS filesystem image first."); return; }
  File policy = LittleFS.open("/dashboard.csp", "r");
  if (!policy) { server.send(503, "text/plain", "Upload the updated filesystem image including dashboard.csp."); return; }
  String csp = policy.readString(); policy.close(); csp.trim();
  server.sendHeader("Content-Security-Policy", csp);
  const bool gzip = server.header("Accept-Encoding").indexOf("gzip") >= 0 && LittleFS.exists("/index.html.gz");
  File file = LittleFS.open(gzip ? "/index.html.gz" : "/index.html", "r");
  if (!file) { server.send(404, "text/plain", "Missing data/index.html; upload filesystem."); return; }
  server.sendHeader("Cache-Control", "no-store"); server.sendHeader("Vary", "Accept-Encoding");
  // WebServer::streamFile sets Content-Encoding for a .gz file.
  server.streamFile(file, "text/html; charset=utf-8"); file.close();
}
bool startAccessPoint() {
  Serial.println("[boot] starting Wi-Fi AP before peripheral initialization");
  const bool modeReady=WiFi.mode(WIFI_AP);
  IPAddress address(192,168,4,1),subnet(255,255,255,0);
  const bool configured=modeReady && WiFi.softAPConfig(address,address,subnet);
  // Explicitly visible, 2.4 GHz channel 1. Preserve the configured credentials.
  const bool started=configured && WiFi.softAP(AP_SSID,AP_PASSWORD,1,false,4);
  accessPointReady=started;
  Serial.printf("[wifi] mode=%s config=%s start=%s | SSID=%s | channel=1 | hidden=no\n",
                modeReady?"OK":"FAIL",configured?"OK":"FAIL",started?"OK":"FAIL",String(AP_SSID).c_str());
  if(started) Serial.printf("[wifi] AP address: %s\n",WiFi.softAPIP().toString().c_str());
  logEvent("network",started?"AP ready: http://192.168.4.1":"AP startup failed; see [wifi] diagnostics. Retrying after setup.");
  return started;
}
void pollAccessPoint() {
  static uint32_t lastAttempt=0;
  if(accessPointReady || uint32_t(millis()-lastAttempt)<5000) return;
  lastAttempt=millis();
  if(startAccessPoint()) server.begin();
}
void setup() {
  InspectionHardware::begin(); // Disconnect data and load before other initialization.
  Serial.begin(115200);
  Serial.printf("[boot] chip=%s | resetReason=%u | freeHeap=%u\n",ESP.getChipModel(),unsigned(esp_reset_reason()),unsigned(ESP.getFreeHeap()));
  bootId=String(esp_random(),HEX);
  startAccessPoint();
  pinMode(SWITCH_PIN, INPUT_PULLUP);
  // Set output latches HIGH before enabling CS outputs; no other SPI driver runs.
  for (int pin : {TFT_CS, USB_CS, RFID_SS}) { digitalWrite(pin, HIGH); pinMode(pin, OUTPUT); }
  ring.begin(); ring.setBrightness(RING_BRIGHTNESS); updateRing();
  Serial.printf("NeoPixel output: DIN=GPIO%d | pixels=%u | brightness=%u/255 | GRB 800kHz\n",
                RGB_PIN, (unsigned)RGB_LED_COUNT, (unsigned)RING_BRIGHTNESS);
  logEvent("system", "Boot: INSPECTION ONLY. Computer PORT2/VIN1 disconnected; TS3USB30 and load start disabled.");
  Serial.println("[boot] initializing shared I2C bus");
  i2cReady = Wire.begin(I2C_SDA, I2C_SCL, 100000);
  Wire.setTimeOut(20); // Bound failed transfers without restarting the shared bus.
  logEvent("power", i2cReady ? "Waiting for INA219 at 0x40 on shared SDA17/SCL18." : "INA219: Sensor unavailable. I2C initialization failed.");
  logEvent("light", i2cReady ? "Enclosure light: waiting for VEML7700 on SDA17/SCL18." :
           "Enclosure light: Sensor unavailable. I2C initialization failed.");
  loadTamper();
  // Match Display.cpp's SPI routing/default SS. MFRC522 still uses its explicit
  // GPIO8 chip-select through its own SPI transactions.
  SPI.begin(SPI_SCK, SPI_MISO, SPI_MOSI, TFT_CS);
  UsbInspector::begin();
  Serial.println("[boot] initializing RFID reader");
  reader.PCD_Init(); readerVersion = reader.PCD_ReadRegister(MFRC522::VersionReg);
  readerReady = readerVersion != 0x00 && readerVersion != 0xFF;
  readerCheckedAtMs = uptimeMs();
  Serial.printf("MFRC522 SPI: SS=%d RST=%d SCK=%d MOSI=%d MISO=%d | version=0x%02X | %s\n",
                RFID_SS, RFID_RST, SPI_SCK, SPI_MOSI, SPI_MISO, readerVersion,
                readerReady ? "Connected" : "Reader unavailable.");
  logEvent("reader", readerReady ? "MFRC522 responding." : "MFRC522 not responding; check wiring/power.");
  Serial.println("[boot] mounting LittleFS (no formatting)");
  filesystemReady = LittleFS.begin(false);
  Serial.println(filesystemReady?"[boot] LittleFS mounted":"[boot] LittleFS unavailable; upload filesystem for dashboard");
  Serial.println("[boot] starting audio worker");
  SpeakerAudio::begin(filesystemReady);
  Serial.println("[boot] loading card registry");
  loadRegistry();
  Serial.printf("[boot] registry ready | loop minimum free stack=%u bytes\n",unsigned(uxTaskGetStackHighWaterMark(nullptr)));
  Serial.println("[boot] registry initialization returned; registering web routes");
  const char *headers[] = {"Cookie", "Origin", "Sec-Fetch-Site", "Accept-Encoding", "X-ZeroTrustUSB-Request"};
  server.collectHeaders(headers, 5);
  server.on("/", HTTP_GET, serveDashboard);
  server.on("/index.html", HTTP_GET, serveDashboard);
  server.on("/api/state", HTTP_GET, serveState); // Authenticated, read-only telemetry.
  server.on("/api/audio/control", HTTP_POST, []() {
    if(!requireAdmin()) return;
    const String action=server.arg("action");
    SpeakerAudio::Command command;
    if(action=="tone") command=SpeakerAudio::Command::Tone;
    else if(action=="fah") command=SpeakerAudio::Command::Fah;
    else if(action=="nope") command=SpeakerAudio::Command::Nope;
    else if(action=="approved") command=SpeakerAudio::Command::Approved;
    else if(action=="stop") command=SpeakerAudio::Command::Stop;
    else { jsonResponse(400,"{\"error\":\"Unknown audio action\"}"); return; }
    if(!SpeakerAudio::request(command)) { jsonResponse(503,"{\"error\":\"Audio worker unavailable\"}"); return; }
    logEvent("audio","Administrator requested speaker action: "+action+". USB permissions unchanged.");
    jsonResponse(202,"{\"ok\":true,\"speaker\":"+audioJson()+"}");
  });
  server.on("/health", HTTP_GET, []() {
    const bool dashboardReady = filesystemReady && LittleFS.exists("/index.html") && LittleFS.exists("/dashboard.csp");
    jsonResponse(dashboardReady ? 200 : 503,
                 "{\"filesystemReady\":" + String(filesystemReady ? "true" : "false") + ",\"dashboardReady\":" + String(dashboardReady ? "true" : "false") + "}");
  });
  server.on("/api/login", HTTP_POST, loginDashboard);
  server.on("/api/session", HTTP_GET, []() {
    if (!sameOriginRequest()) { jsonResponse(403, "{\"error\":\"Origin rejected\"}"); return; }
    auto *s = currentSession();
    if (!s || !s->admin) { jsonResponse(401, "{\"error\":\"Sign in first\"}"); return; }
    jsonResponse(200, sessionJson());
  });
  server.on("/api/cards", HTTP_GET, []() {
    if (!requireAdmin()) return;
    jsonResponse(200, cardsJson());
  });
  server.on("/api/cards/add", HTTP_POST, []() { manageCard("add"); });
  server.on("/api/cards/update", HTTP_POST, []() { manageCard("update"); });
  server.on("/api/cards/remove", HTTP_POST, []() { manageCard("remove"); });
  server.on("/api/logout", HTTP_POST, []() {
    if (!requireAdmin()) return;
    auto *s = currentSession(); s->token = ""; s->admin = false;
    server.sendHeader("Set-Cookie", "ztusb_session=; Path=/; HttpOnly; SameSite=Strict; Max-Age=0");
    logEvent("admin", "Browser administrator signed out."); jsonResponse(200, "{\"ok\":true}");
  });
  server.on("/api/card/reset", HTTP_POST, []() {
    if (!requireAdmin()) return;
    rfidScanInProgress = false;
    recognition = Recognition::None; scannedUid = ""; scannedAt = 0;
    UsbInspector::revoke("Access revoked: tap card again");
    // Keep held-card latch: reset must not immediately re-log that card.
    logEvent("admin", "Last RFID result explicitly reset."); updateRing(); jsonResponse(200, "{\"ok\":true}");
  });
  server.on("/api/demo/stop", HTTP_POST, []() {
    if (!requireAdmin()) return;
    // Compatibility endpoint: does not alter the NeoPixel data output.
    jsonResponse(200, "{\"ok\":true}");
  });
  for(const char *route:{"/api/usb/simulation/request","/api/usb/simulation/start","/api/usb/simulation/stop"})
    server.on(route,HTTP_POST,[]() {
      if(!requireAdmin()) return;
      jsonResponse(410,"{\"error\":\"Legacy USB simulation retired; use the inspection-only authorization workflow\"}");
    });
  server.on("/api/tamper/reset", HTTP_POST, []() {
    if (!requireAdmin()) return;
    if (!enclosureLight.available || !isfinite(enclosureLight.lux) ||
        enclosureLight.lux < TAMPER_LUX_THRESHOLD ||
        uptimeMs() - enclosureLight.sampledAtMs > 1500) {
      jsonResponse(409, "{\"error\":\"Restore a valid enclosure light reading of at least 5.00 lux before clearing tamper.\"}"); return;
    }
    if (!saveTamper(false)) {
      jsonResponse(503, "{\"error\":\"Could not save tamper reset; lock unchanged.\"}"); return;
    }
    tamperLatched = false; tamperAtMs = 0; tamperLux = NAN; tamperStorageReady = true;
    simulatedUsbConnected = false;
    // Clearing the alarm never approves an inserted USB device.
    usbAuthorization = inserted ? UsbAuthorization::Denied : UsbAuthorization::None;
    logEvent("admin", "Administrator cleared tamper latch. No USB access granted.");
    updateRing(); jsonResponse(200, "{\"ok\":true}");
  });
  server.on("/api/usb/approve",HTTP_POST,[]() {
    if(!requireAdmin()) return;
    pollUsbPolicy();
    if(!requireInsertion()) return;
    if(!UsbInspector::approveCurrent(AccessRole::DashboardAdmin,DASHBOARD_USERNAME,UsbInspector::session.insertion)) {
      jsonResponse(409,"{\"error\":"+quote(UsbInspector::session.reason)+"}"); return;
    }
    updateRing(); jsonResponse(200,"{\"ok\":true}");
  });
  server.on("/api/usb/reject",HTTP_POST,[]() {
    if(!requireAdmin()) return;
    pollUsbPolicy();
    if(!requireInsertion()) return;
    if(!UsbInspector::rejectCurrent(UsbInspector::session.insertion,(String("Rejected by dashboard administrator ")+DASHBOARD_USERNAME).c_str())) {
      jsonResponse(409,"{\"error\":\"No pending authorization for this insertion\"}"); return;
    }
    updateRing(); jsonResponse(200,"{\"ok\":true}");
  });
  server.on("/api/usb/approvals/revoke",HTTP_POST,[]() {
    if(!requireAdmin()) return;
    if(!UsbInspector::removeApproval(server.arg("fingerprint"))) { jsonResponse(409,"{\"error\":\"Approval not found or storage failed\"}"); return; }
    logEvent("usb-management",String("Revocation requested by dashboard administrator ")+DASHBOARD_USERNAME);
    updateRing(); jsonResponse(200,"{\"ok\":true}");
  });
  server.on("/api/usb/session/revoke",HTTP_POST,[]() {
    if(!requireAdmin() || !requireInsertion()) return;
    UsbInspector::session.deny("Session revoked by dashboard administrator",millis()); UsbInspector::syncSession();
    updateRing(); jsonResponse(200,"{\"ok\":true}");
  });
  server.on("/api/protection/reset",HTTP_POST,[]() {
    if(!requireAdmin()) return;
    if(!lightAllowsUsb() || !readerReady || !UsbInspector::ready || !InspectionHardware::clear()) {
      jsonResponse(409,"{\"error\":\"Restore light/reader/host and clear hardware FLT before reset\"}"); return;
    }
    UsbInspector::session.clearFault(millis()); UsbInspector::syncSession();
    logEvent("admin","Protection reset; no session resumed. Fresh USB verification required.");
    pollUsbPolicy(); jsonResponse(200,"{\"ok\":true}");
  });
  server.onNotFound([]() { jsonResponse(404, "{\"error\":\"Endpoint not implemented\"}"); });
  if (accessPointReady) server.begin();
  Serial.println("[boot] setup complete; main loop starting");
  logEvent("display", "TFT startup scheduled after power settling; Wi-Fi remains active.");
}

void pollStatusDisplay() {
  static uint32_t lastRender = 0;
  const uint32_t now = millis();
  if (!statusDisplay.driverInitialized()) {
    // Display.cpp waits 1500 ms before talking to the screen. Preserve that
    // settling interval without blocking AP/server startup with delay(1500).
    if (now < 1500UL) return;
    digitalWrite(TFT_CS, HIGH); digitalWrite(RFID_SS, HIGH); digitalWrite(USB_CS, HIGH);
    logEvent("display", "Starting HX8357D: CS6/DC5, SPI12/11/13 at 4 MHz, reset=-1.");
    statusDisplay.begin();
    logEvent("display", "HX8357D initialization returned; verify title/background on physical screen.");
  }
  if (now - lastRender < 200UL) return;
  lastRender = now;
  const uint64_t uptime = uptimeMs();
  const bool lightValid = enclosureLight.available && isfinite(enclosureLight.lux) &&
                          uptime - enclosureLight.sampledAtMs <= 1500;
  const bool powerValid = powerMonitor.available && uptime - powerMonitor.sampledAtMs <= 1500;
  DisplaySnapshot view;
  view.headline = UsbInspector::session.reason;
  if (UsbInspector::present && lightAllowsUsb() && readerReady) view.headline = UsbInspector::status;

  view.accent = rgbColour == "BLUE" ? HX8357_BLUE : rgbColour == "GREEN" ? HX8357_GREEN :
                rgbColour == "YELLOW" ? HX8357_YELLOW : HX8357_RED;
  view.reader = readerReady ? "MFRC522 CONNECTED | VERSION 0x" + String(readerVersion, HEX) :
                             "MFRC522: READER UNAVAILABLE / LAST SCAN RETAINED";
  view.uid = UsbInspector::present?UsbInspector::identity+" | "+(UsbInspector::session.known?"APPROVED":"NEW"):"No enumerated USB device";
  view.identity = String(UsbInspector::session.roleName())+" / "+UsbInspector::session.actor;
  view.light = lightValid ? String(enclosureLight.lux, 2) : "Sensor unavailable.";
  view.voltage = powerValid ? String(powerMonitor.volts, 3) : "Sensor unavailable.";
  view.current = powerValid ? String(powerMonitor.milliamps, 2) : "Sensor unavailable.";
  view.power = (powerValid ? "POWER " + String(powerMonitor.milliwatts, 2) + " mW" : "INA219: Sensor unavailable.");
  view.power += String(" | ")+InspectionHardware::source()+" | FLT "+(InspectionHardware::currentLimitFault()?"LATCHED":"clear");
  view.powerAvailable = powerValid;
  view.currentMa = powerMonitor.milliamps;
  view.powerSampleId = powerMonitor.sampleId;
  view.powerSampledAtMs = powerMonitor.sampledAtMs;
  view.footer = accessPointReady ? "AP 192.168.4.1 [" + String(WiFi.softAPgetStationNum()) + "]" : "Wi-Fi AP FAILED";
  view.footer = String(UsbInspector::session.changed)+"ms | "+UsbInspector::identity+" "+UsbInspector::manufacturer+" "+UsbInspector::product;
  view.reader = UsbInspector::session.reason;
  // The reader and USB host must not be selected during display transactions.
  digitalWrite(RFID_SS, HIGH); digitalWrite(USB_CS, HIGH);
  statusDisplay.update(view);
}
void loop() {
  pollAccessPoint();
  static bool stackReported=false;
  if(!stackReported && millis()>=10000) {
    stackReported=true;
    Serial.printf("[boot] main loop alive after 10s | minimum free stack=%u bytes\n",unsigned(uxTaskGetStackHighWaterMark(nullptr)));
  }
  pollEnclosureLight(); pollPowerMonitor(); pollUsbPolicy(); pollSwitch(); pollReader();
  pollUsbPolicy(); // Apply fresh RFID decisions/faults before serving commands.
  pollSpeaker(); server.handleClient(); // Manual Stop supersedes earlier events this iteration.
  static uint32_t lastRingRefresh = 0;
  if (millis() - lastRingRefresh >= 1000UL) {
    lastRingRefresh = millis();
    updateRing(); // Keep refreshing even when the I2C bus failed to initialize.
  }
  pollStatusDisplay();
}
