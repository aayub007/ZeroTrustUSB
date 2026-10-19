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
#include "enclosure_light.h"
#include "power_monitor.h"
#include "status_display.h"
#include "usb_inspector.h"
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
bool saveRegistry(const CardRegistry &value) {
  Preferences preferences;
  if (!preferences.begin("ztusb-rfid", false)) return false;
  const bool saved = preferences.putBytes("registry", &value, sizeof(value)) == sizeof(value);
  preferences.end();
  return saved;
}
void loadRegistry() {
  Preferences preferences;
  if (!preferences.begin("ztusb-rfid", false)) {
    logEvent("registry", "Registry storage unavailable; no cards recognized."); return;
  }
  const size_t length = preferences.getBytesLength("registry");
  bool valid = length == sizeof(registry) && preferences.getBytes("registry", &registry, sizeof(registry)) == sizeof(registry);
  preferences.end();
  if (length == 0) {
    registry = CardRegistry(); registry.count = 2;
    parseUid("63 DE 5E F6", registry.cards[0]); strcpy(registry.cards[0].name, "admin-Aayush"); registry.cards[0].admin = true;
    parseUid("83 96 62 19", registry.cards[1]); strcpy(registry.cards[1].name, "Shreya");
    registryWritable = saveRegistry(registry);
    logEvent("registry", registryWritable ? "Default cards saved to NVS." : "Could not save default registry; editing unavailable.");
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
  if (!valid) { registry = CardRegistry(); logEvent("registry", "Invalid stored registry; recognition and editing disabled."); return; }
  registryWritable = true;
  logEvent("registry", "Loaded " + String(registry.count) + " saved cards from NVS.");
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
  return usbAuthorization == UsbAuthorization::Awaiting ? "awaiting_approval" :
         usbAuthorization == UsbAuthorization::Denied ? "denied" : "none";
}
String rgbColour;
const char *ringReason = "No card scanned";
void updateRing() {
  const char *wanted = "RED";
  if (tamperLatched) ringReason = "Tamper lock";
  else if (!lightAllowsUsb()) ringReason = "Light sensor unavailable or blocked";
  else if (!readerReady) ringReason = "RFID reader unavailable";
  else if (!UsbInspector::present) ringReason = "No USB connected";
  else {
    const auto colour = usbLedColour(UsbInspector::present, true, UsbInspector::feedback, rfidScanInProgress);
    wanted = colour == UsbLedColour::Blue ? "BLUE" : colour == UsbLedColour::Green ? "GREEN" :
             colour == UsbLedColour::Yellow ? "YELLOW" : "RED";
    ringReason = UsbInspector::feedback == UsbCardFeedback::Denied ? "USB card authorization denied" :
                 rfidScanInProgress ? "Scanning card" :
                 UsbInspector::feedback == UsbCardFeedback::Admin ? "USB approved by admin" :
                 UsbInspector::feedback == UsbCardFeedback::Employee ? "Employee USB access authorized" :
                 UsbInspector::approved ? "Approved USB: employee ID required" : "New USB: admin approval required";
  }
  const String colour = wanted;
  static uint32_t lastRingShow = 0;
  const bool changed = colour != rgbColour;
  // A ring powered slightly later than the controller can miss the boot frame.
  // Refresh the commanded state without flooding the event log.
  if (!changed && millis() - lastRingShow < 1000UL) return;
  rgbColour = colour;
  lastRingShow = millis();
  uint32_t pixel = 0;
  if (colour == "BLUE") pixel = ring.Color(0, 0, 255);
  else if (colour == "GREEN") pixel = ring.Color(0, 255, 0);
  else if (colour == "RED") pixel = ring.Color(255, 0, 0);
  else if (colour == "YELLOW") pixel = ring.Color(255, 255, 0);
  ring.fill(pixel); ring.show();
  if (changed) logEvent("rgb", "Ring " + colour);
}
bool uidMatches(const MFRC522::Uid &uid, const byte *expected, size_t length) {
  return uid.size == length && memcmp(uid.uidByte, expected, length) == 0;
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
    authorizeAttachedUsb(); // Fresh card tap only; no browser session is created.
    updateRing();
  }
  reader.PICC_HaltA(); reader.PCD_StopCrypto1();
}
void authorizeAttachedUsb() {
  if (!UsbInspector::present) return;
  simulatedUsbConnected = false; // Independent demo must never authorize a real device.
  usbAuthorization = UsbAuthorization::None; // Real-device policy has its own card decision.
  UsbInspector::card(recognition == Recognition::Admin, recognition == Recognition::Employee,
                     lightAllowsUsb() && readerReady);
  logEvent("usb", UsbInspector::identity + " | " + UsbInspector::status);
}
void pollUsbPolicy() {
  UsbInspector::poll();
  static uint32_t lastRegistry = registryRevision;
  if (!lightAllowsUsb() || !readerReady || lastRegistry != registryRevision)
    UsbInspector::revoke("Blocked: retap card after restoring light/reader");
  lastRegistry = registryRevision;
  if (UsbInspector::present) simulatedUsbConnected = false;
  static bool lastPresent=false, lastApproved=false, lastAccess=false;
  static UsbCardFeedback lastFeedback=UsbCardFeedback::Waiting;
  if (lastPresent!=UsbInspector::present || lastApproved!=UsbInspector::approved ||
      lastAccess!=UsbInspector::accessGranted || lastFeedback!=UsbInspector::feedback) {
    lastPresent=UsbInspector::present; lastApproved=UsbInspector::approved;
    lastAccess=UsbInspector::accessGranted; lastFeedback=UsbInspector::feedback;
    updateRing();
  }
}
void pollSpeaker() {
  static SpeakerState previous={false,false,0,0};
  static bool baseline=false;
  const bool access=UsbInspector::accessGranted && lightAllowsUsb() && readerReady;
  const bool denied=UsbInspector::feedback==UsbCardFeedback::Denied;
  const uint32_t faults=(tamperLatched?1u:0u) | (!lightAllowsUsb()?2u:0u) |
    (!readerReady?4u:0u) | (denied?8u:0u) | (usbAuthorization==UsbAuthorization::Denied?16u:0u) |
    (!UsbInspector::ready?32u:0u);
  // An authorized admin whose enrollment fails has encountered a system fault,
  // not a wrong card. Employee enrollment of a new USB is an unauthorized tap.
  const bool unauthorized=recognition==Recognition::Unknown ||
    (recognition==Recognition::Employee && denied && UsbInspector::identified &&
     !UsbInspector::approved && lightAllowsUsb() && readerReady);
  const SpeakerState now={access,unauthorized,faults,scanSequence};
  if(!baseline) { previous=now; baseline=SpeakerAudio::snapshot().ready; return; }
  const auto cue=speakerCueFor(previous,now);
  if(previous.access && !now.access) SpeakerAudio::stopStaleApproval();
  previous=now;
  if(cue!=SpeakerCue::None) {
    if(SpeakerAudio::request(SpeakerAudio::commandFor(cue))) logEvent("audio",String("Requested physical speaker: ")+speakerPath(cue));
    else logEvent("audio","Audio worker unavailable; alert not queued.");
  }
}
void setInsertion(bool value) {
  inserted = value;
  if (value) {
    ++requestId;
    usbAuthorization = lightAllowsUsb() ? UsbAuthorization::Awaiting : UsbAuthorization::Denied;
    logEvent("usb", lightAllowsUsb() ?
             "Insertion switch active; approval request " + String(requestId) + ". USB inspection/routing NOT integrated." :
             "Insertion switch active; USB request blocked by enclosure-light policy. Physical USB cutoff not integrated.");
  } else {
    usbAuthorization = UsbAuthorization::None;
    logEvent("usb", "Insertion switch released; approval request cleared.");
  }
  updateRing();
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
  RegisteredCard input;
  if (!parseUid(server.arg("uid"), input)) { jsonResponse(400, "{\"error\":\"UID must contain exactly 4, 7 or 10 complete hex bytes\"}"); return; }
  int index = -1;
  for (size_t i = 0; i < registry.count; ++i) if (input.length == registry.cards[i].length && memcmp(input.uid, registry.cards[i].uid, input.length) == 0) index = i;
  if (operation == "add" && index >= 0) { jsonResponse(409, "{\"error\":\"Card already registered\"}"); return; }
  if (operation != "add" && index < 0) { jsonResponse(404, "{\"error\":\"Card not found\"}"); return; }
  if (operation == "add" && registry.count >= MAX_CARDS) { jsonResponse(409, "{\"error\":\"Card limit reached (32)\"}"); return; }
  CardRegistry next = registry;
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
  if (!saveRegistry(next)) { jsonResponse(500, "{\"error\":\"Could not save registry; no changes applied\"}"); return; }
  registry = next; ++registryRevision;
  logEvent("admin", "Card " + operation + ": " + server.arg("uid") + ". Applied on the next card tap.");
  jsonResponse(200, cardsJson());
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
  body += ",\"serial\":" + quote(UsbInspector::serial) + ",\"status\":" + quote(UsbInspector::status) + "}";
  body += ",\"tamper\":{\"latched\":" + String(tamperLatched ? "true" : "false");
  body += ",\"thresholdLux\":5.00,\"usbPolicyBlocked\":" + String(lightAllowsUsb() ? "false" : "true");
  body += ",\"physicalCutoffIntegrated\":false,\"atMs\":" + (tamperAtMs ? number(tamperAtMs) : String("null"));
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
  body += ",\"switchInserted\":" + String(inserted ? "true" : "false") + ",\"inspectionIntegrated\":false,\"routingIntegrated\":false,\"powerIntegrated\":false}";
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
void setup() {
  Serial.begin(115200);
  pinMode(SWITCH_PIN, INPUT_PULLUP);
  // Set output latches HIGH before enabling CS outputs; no other SPI driver runs.
  for (int pin : {TFT_CS, USB_CS, RFID_SS}) { digitalWrite(pin, HIGH); pinMode(pin, OUTPUT); }
  ring.begin(); ring.setBrightness(RING_BRIGHTNESS); updateRing();
  Serial.printf("NeoPixel output: DIN=GPIO%d | pixels=%u | brightness=%u/255 | GRB 800kHz\n",
                RGB_PIN, (unsigned)RGB_LED_COUNT, (unsigned)RING_BRIGHTNESS);
  bootId = String(esp_random(), HEX);
  logEvent("system", "Boot; RFID/RGB, VEML7700 and INA219 telemetry. USB data/power cutoff is simulated.");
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
  reader.PCD_Init(); readerVersion = reader.PCD_ReadRegister(MFRC522::VersionReg);
  readerReady = readerVersion != 0x00 && readerVersion != 0xFF;
  readerCheckedAtMs = uptimeMs();
  Serial.printf("MFRC522 SPI: SS=%d RST=%d SCK=%d MOSI=%d MISO=%d | version=0x%02X | %s\n",
                RFID_SS, RFID_RST, SPI_SCK, SPI_MOSI, SPI_MISO, readerVersion,
                readerReady ? "Connected" : "Reader unavailable.");
  logEvent("reader", readerReady ? "MFRC522 responding." : "MFRC522 not responding; check wiring/power.");
  filesystemReady = LittleFS.begin(false);
  SpeakerAudio::begin(filesystemReady);
  loadRegistry();
  WiFi.mode(WIFI_AP);
  IPAddress address(192, 168, 4, 1), subnet(255, 255, 255, 0);
  const bool apReady = WiFi.softAPConfig(address, address, subnet) && WiFi.softAP(AP_SSID, AP_PASSWORD);
  accessPointReady = apReady;
  logEvent("network", apReady ? "AP ready: http://192.168.4.1" : "AP startup failed.");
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
  server.on("/api/usb/simulation/request", HTTP_POST, []() {
    if (!requireAdmin()) return;
    if (UsbInspector::present) { jsonResponse(409, "{\"error\":\"Real USB connected: use an RFID card.\"}"); return; }
    if (!lightAllowsUsb()) {
      jsonResponse(409, "{\"error\":\"Clear tamper and restore valid light before requesting a simulated device.\"}"); return;
    }
    simulatedUsbConnected = false;
    ++requestId; usbAuthorization = UsbAuthorization::Awaiting;
    updateRing();
    logEvent("simulation", "New simulated device awaiting browser administrator approval. Physical ring follows actual USB/card state.");
    jsonResponse(200, "{\"ok\":true}");
  });
  server.on("/api/usb/simulation/start", HTTP_POST, []() {
    if (!requireAdmin()) return;
    if (UsbInspector::present) { jsonResponse(409, "{\"error\":\"Real USB connected: use an RFID card.\"}"); return; }
    if (!lightAllowsUsb()) {
      jsonResponse(409, "{\"error\":\"Clear tamper and restore a valid reading of at least 5.00 lux before starting the simulation.\"}"); return;
    }
    if (usbAuthorization != UsbAuthorization::Awaiting || server.arg("requestId") != String(requestId)) {
      jsonResponse(409, "{\"error\":\"Request a simulated device first; refresh if the request changed.\"}"); return;
    }
    simulatedUsbConnected = true;
    usbAuthorization = UsbAuthorization::None;
    updateRing();
    logEvent("simulation", "SIMULATED USB connected: data enabled and power ON. No physical USB hardware controlled.");
    jsonResponse(200, "{\"ok\":true}");
  });
  server.on("/api/usb/simulation/stop", HTTP_POST, []() {
    if (!requireAdmin()) return;
    UsbInspector::revoke("Access stopped by dashboard: retap card");
    simulatedUsbConnected = false;
    usbAuthorization = UsbAuthorization::Denied;
    updateRing();
    logEvent("simulation", "SIMULATED USB stopped: data disconnected and power OFF. No physical USB hardware controlled.");
    jsonResponse(200, "{\"ok\":true}");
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
  server.on("/api/usb/reject", HTTP_POST, []() {
    if (!requireAdmin()) return;
    if (!lightAllowsUsb()) { jsonResponse(409, "{\"error\":\"USB requests blocked by enclosure-light policy.\"}"); return; }
    if (usbAuthorization != UsbAuthorization::Awaiting || server.arg("requestId") != String(requestId)) {
      jsonResponse(409, "{\"error\":\"Request changed; refresh state and try again\"}"); return;
    }
    usbAuthorization = UsbAuthorization::Denied;
    simulatedUsbConnected = false;
    logEvent("admin", "Approval request " + String(requestId) + " rejected; metadata only, no USB control.");
    updateRing(); jsonResponse(200, "{\"ok\":true}");
  });
  // No USB approve, route, power or policy-edit endpoints are implemented.
  server.onNotFound([]() { jsonResponse(404, "{\"error\":\"Endpoint not implemented\"}"); });
  if (apReady) server.begin();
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
  view.headline = tamperLatched ? "TAMPERED" : String(ringReason);
  if (UsbInspector::present && lightAllowsUsb() && readerReady) view.headline = UsbInspector::status;
  view.headline.toUpperCase();
  view.accent = rgbColour == "BLUE" ? HX8357_BLUE : rgbColour == "GREEN" ? HX8357_GREEN :
                rgbColour == "YELLOW" ? HX8357_YELLOW : HX8357_RED;
  view.reader = readerReady ? "MFRC522 CONNECTED | VERSION 0x" + String(readerVersion, HEX) :
                             "MFRC522: READER UNAVAILABLE / LAST SCAN RETAINED";
  view.uid = scannedUid.isEmpty() ? "Tap a registered card" : "UID " + scannedUid;
  view.identity = scannedUid.isEmpty() ? "New USB: admin card. Approved USB: employee or admin card." :
                                       String(cardRole()) + " / " + cardName();
  view.light = lightValid ? String(enclosureLight.lux, 2) : "Sensor unavailable.";
  view.voltage = powerValid ? String(powerMonitor.volts, 3) : "Sensor unavailable.";
  view.current = powerValid ? String(powerMonitor.milliamps, 2) : "Sensor unavailable.";
  view.power = (powerValid ? "POWER " + String(powerMonitor.milliwatts, 2) + " mW" : "INA219: Sensor unavailable.");
  view.power += " | RING " + rgbColour + " | L#" + String(enclosureLight.sampleId) + " P#" + String(powerMonitor.sampleId);
  view.powerAvailable = powerValid;
  view.currentMa = powerMonitor.milliamps;
  view.powerSampleId = powerMonitor.sampleId;
  view.powerSampledAtMs = powerMonitor.sampledAtMs;
  view.footer = accessPointReady ? "AP 192.168.4.1 [" + String(WiFi.softAPgetStationNum()) + "]" : "Wi-Fi AP FAILED";
  view.footer = (UsbInspector::present ? UsbInspector::identity + " | " : String("")) + UsbInspector::status;
  view.reader += UsbInspector::ready ? " | MAX3421E READY" : " | MAX3421E UNAVAILABLE";
  // The reader and USB host must not be selected during display transactions.
  digitalWrite(RFID_SS, HIGH); digitalWrite(USB_CS, HIGH);
  statusDisplay.update(view);
}
void loop() {
  pollUsbPolicy(); pollSwitch(); pollReader(); pollEnclosureLight(); pollPowerMonitor();
  pollSpeaker(); server.handleClient(); // Manual Stop supersedes earlier events this iteration.
  static uint32_t lastRingRefresh = 0;
  if (millis() - lastRingRefresh >= 1000UL) {
    lastRingRefresh = millis();
    updateRing(); // Keep refreshing even when the I2C bus failed to initialize.
  }
  pollStatusDisplay();
}
