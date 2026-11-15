// Temporary gated PORT1/MAX power-path test. USB data remains disconnected
// until the explicit m command passes all preflight checks.
#include "arduino/ports/esp32/tusb_config_esp32.h"
#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <Wire.h>
#include <SPI.h>
#include <Adafruit_INA219.h>
#include <LittleFS.h>
#include <Adafruit_TinyUSB.h>
#include <MFRC522.h>
#include <Adafruit_GFX.h>
#include <Adafruit_HX8357.h>
#include <Adafruit_VEML7700.h>
#include <Adafruit_NeoPixel.h>
#include "host/hcd.h"
#include "class/msc/msc_host.h"
#include <math.h>
#include <string.h>
#include <stdarg.h>
#include <freertos/semphr.h>
#include <soc/gpio_struct.h>
#include "secrets.h"
#include <Preferences.h>
#include "manual_speaker.h"
#include "insertion_policy.h"

namespace {
constexpr uint8_t SDA_PIN = 4, SCL_PIN = 5;
constexpr uint8_t LIMITER_EN_PIN = 6, LIMITER_FLT_PIN = 7;
constexpr uint8_t TPS_PR1_PIN = 21, TPS_ST_PIN = 47;
constexpr uint8_t TS3_SELECT_PIN = 40, TS3_OE_PIN = 41;
constexpr uint8_t MCP4561_ADDRESS = 0x2F;
constexpr uint8_t MAX_MOSI_PIN = 16, MAX_MISO_PIN = 18, MAX_SCK_PIN = 17;
constexpr uint8_t MAX_CS_PIN = 12, MAX_IRQ_PIN = 13, MAX_RESET_PIN = 14;
constexpr uint8_t RFID_CS_PIN = 8, RFID_RST_PIN = 9;
constexpr uint8_t TFT_CS_PIN = 10, TFT_DC_PIN = 11;
constexpr uint8_t RGB_PIN = 42;
constexpr uint8_t INSERTION_PIN = 2;
constexpr uint32_t INSERTION_DEBOUNCE_MS = 30;
constexpr uint16_t RGB_PIXEL_COUNT = 12;
constexpr uint32_t MAX_SPI_HZ = 4000000;
constexpr uint32_t RFID_POLL_MS = 50;
constexpr uint32_t TFT_SPI_HZ = 4000000, TFT_REFRESH_MS = 200;
constexpr uint32_t VEML_SAMPLE_MS = 1000, INA_HISTORY_MS = 1000;
constexpr uint8_t MAX_PORT = 1;
constexpr uint32_t REPORT_MS = 2000, EN_WINDOW_MS = 30000;
constexpr float INA_MIN_VOLTS = 4.25f, INA_MAX_VOLTS = 5.25f;
constexpr uint16_t PROVISIONAL_400MA_WIPER_CODE = 234; // 0xEA; ~503.5 ohm typ.
constexpr uint32_t RFID_IDENT_MS = 60000, APPROVAL_TIMEOUT_MS = 120000, ADMIN_SESSION_MS = 600000;
String adminToken;
uint32_t loginRetryAt = 0, insertionId = 0, pendingInsertion = 0;
bool workflowActive = false, transferringToPc = false;

bool i2cReady = false;
Adafruit_INA219 ina219(0x40);
bool inaReady = false;
Adafruit_VEML7700 veml7700;
bool vemlReady = false, vemlSampleValid = false;
float latestLux = NAN;
uint16_t latestAls = 0, latestWhite = 0;
uint32_t lastVemlSampleAt = 0, vemlConfiguredAt = 0;
Adafruit_NeoPixel statusRing(RGB_PIXEL_COUNT, RGB_PIN, NEO_GRB + NEO_KHZ800);
bool ringReady = false;
uint32_t lastReportAt = 0;
bool limiterRequestedOn = false;
uint32_t limiterEnabledAt = 0;
bool limiterAutoTimeout = false;
volatile bool limiterFaultSeen = false;
bool maxHostReady = false, maxHostAttempted = false, maxIrqEnabled = false;
bool maxSpiTransferLocked = false;
bool maxRouteActive = false;
bool pcRouteActive = false;
uint8_t maxRevision = 0;
bool spiInitialized = false;
SemaphoreHandle_t sharedSpiMutex = nullptr;
MFRC522 rfid(RFID_CS_PIN, RFID_RST_PIN);
bool rfidReady = false;
uint8_t rfidVersion = 0;
uint32_t lastRfidPollAt = 0, lastRfidReadAt = 0;
char lastRfidUid[32] = "None scanned";
char lastRfidType[48] = "Unavailable";
Adafruit_HX8357 tft(&SPI, TFT_CS_PIN, TFT_DC_PIN, -1, HX8357D);
bool tftReady = false, tftFirstDraw = true;
bool tftRecoveryRequested = false;
uint8_t tftNextRow = 0;
uint32_t lastTftRefreshAt = 0;
char tftPreviousLines[7][64] = {};
char tftDesiredLines[7][64] = {};
uint32_t tftLastStripUs=0,tftMaxStripUs=0;
GFXcanvas1 tftRowCanvas(480,42);
uint16_t tftPixels[480*2];
uint32_t lastMaxIrqPollAt = 0;
bool debugEnabled = false;
uint32_t lastSafetySampleAt = 0, lastHeartbeatAt = 0;
bool enumFirstDescriptorSeen = false, enumRetryPending = false, enumRetryUsed = false;
bool retryDetachExpected=false;
bool maxDisconnectPending=false;
uint32_t maxDisconnectedAt=0;
uint32_t usbLastServiceUs=0,usbMaxServiceGapUs=0,usbServiceCalls=0;
String usbLastFailure="None recorded";
uint32_t enumRetryAt = 0;
bool attachDiagnosticPending = false;
uint32_t attachEventAt = 0;
bool enumFailureDiagnosticPending = false;
uint32_t enumFailureAt = 0, enumFailureResult = 0;
char enumFailureEvent[72] = {};
enum class ApprovalState : uint8_t { Off, Inserted, Removed, ScanRequested, Inspecting, PendingAdmin, PendingEmployee, ApprovedPc, Denied, Fault, TimedOut };
ApprovalState approvalState = ApprovalState::Off;
uint32_t approvalDeadlineAt = 0, adminSessionUntil = 0;
char employeeUid[32] = "None";
uint32_t employeeIdentifiedAt = 0;
uint32_t employeeSession=0;
String approvalReason = "Start OFF; scan employee RFID, then request inspection.";
String lastPowerReason="Output OFF";
constexpr char EMPLOYEE_CARD[] = "83:96:62:19", ADMIN_CARD[] = "63:DE:5E:F6";
Preferences accessStore;
bool accessStoreReady = false, tamperLatched = false;
bool employeeStartQueued = false, cardApproveQueued = false;
bool insertionScanQueued=false;
uint32_t adminBlueUntil = 0, inspectedAt = 0;
String approvedKeys[32];
uint8_t approvedKeyCount = 0;
bool inserted=false, insertionStable=false;
InsertionPolicy::Contact insertionContact={false,false,false,0};
uint32_t physicalSession=0, inspectedSession=0, approvedSession=0;
volatile bool removalEdge=false;
bool approvedForInsertion=false, inspectedForInsertion=false;
float tamperThreshold=150.0f;
bool rgbOverride=false;
uint32_t rgbOverrideColor=0;
String ringState="OFF";
uint8_t tftContent=0; // 0 all status, 1 security, 2 sensors
struct CardRecord { String uid; uint8_t role=0; }; // 1 employee, 2 admin, 0 disabled
CardRecord cards[24];
uint8_t cardCount=0;
String lastCardDecision="No card scanned";
uint32_t webEventTimes[48]={};
uint32_t lightTimes[60]={}; float lightLux[60]={};
uint8_t lightNext=0, lightUsed=0;
struct UsbState {
  bool attached = false, descriptorSeen = false, configured = false, mscReady = false;
  uint8_t address = 0, deviceClass = 0xFF, interfaceClass = 0xFF;
  uint8_t productIndex = 0, stringStage = 0;
  uint16_t language = 0, vid = 0, pid = 0;
  tusb_desc_device_t descriptor = {};
  uint16_t stringBuffer[64] = {};
  char product[64] = "Unavailable";
  char manufacturer[64] = "Unavailable";
  uint8_t manufacturerIndex = 0;
  uint64_t capacityBytes = 0;
};
UsbState usb;

WebServer webServer(80);
constexpr uint8_t WEB_EVENT_COUNT = 48;
constexpr size_t WEB_EVENT_LENGTH = 128;
char webEvents[WEB_EVENT_COUNT][WEB_EVENT_LENGTH] = {};
uint8_t webEventNext = 0, webEventUsed = 0;
uint32_t webEventOverwrites=0;

bool readMcpRegister(uint8_t selector, const char *name, uint16_t &value);
void disableLimiter(const char *reason);
void printStatus();
void dispatchCommand(const char *text, const char *origin);
const char *approvalStateName();
void setApprovalState(ApprovalState state, const char *reason);
void handleRoleCard();
void serviceUsbHost();
bool requireAdmin();
void serviceInsertion();
bool insertionPresent();
char command[12] = {};
size_t commandLength = 0;
bool discardCommand = false;

void addWebEvent(const char *format, ...) {
  va_list args;
  va_start(args, format);
  vsnprintf(webEvents[webEventNext], WEB_EVENT_LENGTH, format, args);
  va_end(args);
  webEventTimes[webEventNext]=millis();
  webEventNext = (webEventNext + 1) % WEB_EVENT_COUNT;
  if (webEventUsed < WEB_EVENT_COUNT) ++webEventUsed;
  else ++webEventOverwrites;
}

const char *approvalStateName() {
  switch (approvalState) {
    case ApprovalState::Inserted: return "INSERTED: MAX SCAN QUEUED";
    case ApprovalState::Removed: return "REMOVED: OUTPUT OFF";
    case ApprovalState::ScanRequested: return "EMPLOYEE REQUESTED SCAN";
    case ApprovalState::Inspecting: return "INSPECTING ON MAX PORT1";
    case ApprovalState::PendingAdmin: return "ADMIN APPROVAL REQUIRED";
    case ApprovalState::PendingEmployee: return "EMPLOYEE ID REQUIRED";
    case ApprovalState::ApprovedPc: return "APPROVED: PC PORT2 ACTIVE";
    case ApprovalState::Denied: return "DENIED";
    case ApprovalState::Fault: return "FAULT";
    case ApprovalState::TimedOut: return "APPROVAL TIMED OUT";
    default: return "OFF";
  }
}

void setApprovalState(ApprovalState state, const char *reason) {
  if(state!=approvalState && state==ApprovalState::Denied) ManualSpeaker::queue(ManualSpeaker::Cue::Denied);
  approvalState = state;
  approvalReason = reason ? reason : "";
  if (state != ApprovalState::PendingAdmin && state != ApprovalState::PendingEmployee) approvalDeadlineAt = 0;
  Serial.printf("[Approval] %s | %s\n", approvalStateName(), approvalReason.c_str());
  addWebEvent("Approval: %s | %s", approvalStateName(), approvalReason.c_str());
}

bool employeeRecentlyIdentified() {
  return employeeIdentifiedAt && employeeSession==physicalSession && uint32_t(millis() - employeeIdentifiedAt) <= RFID_IDENT_MS;
}

bool adminSessionValid() {
  return adminSessionUntil && int32_t(adminSessionUntil - millis()) > 0;
}

bool insertionPresent() {
  return insertionStable && inserted && digitalRead(INSERTION_PIN)==LOW && !removalEdge;
}

InsertionPolicy::Snapshot insertionSnapshot() {
  return {insertionPresent(),insertionStable,tamperLatched,limiterFaultSeen,
          employeeRecentlyIdentified(),inspectedForInsertion,approvedForInsertion,
          physicalSession,inspectedSession,approvedSession};
}

void IRAM_ATTR insertionRemovalISR() {
  // A contact opening is fail-safe immediately, even during SPI/HTTP work.
  GPIO.out1_w1ts.val=uint32_t(1)<<(TS3_OE_PIN-32);
  GPIO.out_w1tc=uint32_t(1)<<LIMITER_EN_PIN;
  removalEdge=true;
}

void serviceInsertion() {
  const bool raw=digitalRead(INSERTION_PIN)==LOW;
  if(removalEdge) {
    const bool wasPc=pcRouteActive;
    removalEdge=false;
    insertionContact=InsertionPolicy::opened(raw,millis());
    inserted=false;insertionStable=false;
    ++physicalSession; // Invalidate old request IDs even if the contact bounces back.
    disableLimiter(wasPc?"Unexpected physical removal/contact opening during PC access":"Insertion contact opened; routes latched OFF");
    approvedForInsertion=inspectedForInsertion=false;
    approvedSession=inspectedSession=0; pendingInsertion=0;
    employeeStartQueued=cardApproveQueued=insertionScanQueued=false; employeeIdentifiedAt=0;
    usb=UsbState{}; enumRetryPending=retryDetachExpected=attachDiagnosticPending=false;
    setApprovalState(ApprovalState::Off,"Removed/contact opened; fresh insertion, employee and inspection required");
    if(wasPc) ManualSpeaker::queue(ManualSpeaker::Cue::WrongTamper);
  }
  const auto previousContact=insertionContact;
  insertionContact=InsertionPolicy::sampleContact(previousContact,raw,millis(),INSERTION_DEBOUNCE_MS);
  inserted=insertionContact.inserted;insertionStable=insertionContact.stable;
  if(InsertionPolicy::contactChanged(previousContact,insertionContact)) {
    if(inserted) {
      ++physicalSession; approvedForInsertion=inspectedForInsertion=false;
      approvedSession=inspectedSession=0;
      addWebEvent("Inserted: GPIO2 LOW, physical session %lu",(unsigned long)physicalSession);
      if(!tamperLatched) {
        insertionScanQueued=true;
        setApprovalState(ApprovalState::Inserted,maxDisconnectPending?"New insertion confirmed; waiting for previous USB detach cleanup":"Switch confirmed insertion; automatic MAX inspection queued");
      }
    } else {
      addWebEvent("Removed: GPIO2 HIGH; output stays OFF");
      if(!tamperLatched)setApprovalState(ApprovalState::Removed,"No USB inserted; power/data OFF");
    }
  }
}

uint8_t roleOf(const char *uid) {
  for(uint8_t i=0;i<cardCount;++i) if(cards[i].uid==uid) return cards[i].role;
  return 0;
}

bool lockSharedSpi() {
  return sharedSpiMutex && xSemaphoreTake(sharedSpiMutex, pdMS_TO_TICKS(10)) == pdTRUE;
}

void unlockSharedSpi() {
  if (sharedSpiMutex) xSemaphoreGive(sharedSpiMutex);
}

void beginSharedSpi() {
  if (spiInitialized) return;
  SPI.begin(MAX_SCK_PIN, MAX_MISO_PIN, MAX_MOSI_PIN, MAX_CS_PIN);
  spiInitialized = true;
}

const char *i2cError(uint8_t code) {
  switch (code) {
    case 0: return "OK";
    case 1: return "buffer/length error";
    case 2: return "address NACK";
    case 3: return "data NACK";
    case 5: return "timeout";
    default: return "bus error";
  }
}

struct InaSample {
  bool valid = false;
  float busVolts = NAN, currentMilliamps = NAN;
};

InaSample latestInaSample;
uint32_t latestInaSampleAt = 0;
constexpr uint8_t INA_HISTORY_SIZE = 60;
struct InaHistoryPoint { uint32_t at = 0; float volts = NAN, milliamps = NAN; };
InaHistoryPoint inaHistory[INA_HISTORY_SIZE] = {};
uint8_t inaHistoryNext = 0, inaHistoryUsed = 0;
uint32_t lastInaHistoryAt = 0;

InaSample readIna219() {
  InaSample sample;
  if (inaReady) {
    sample.busVolts = ina219.getBusVoltage_V();
    const bool busOk=ina219.success();
    sample.currentMilliamps = ina219.getCurrent_mA();
    sample.valid = busOk && ina219.success() && isfinite(sample.busVolts) && isfinite(sample.currentMilliamps);
  }
  latestInaSample = sample;
  latestInaSampleAt = millis();
  return sample;
}

void recordInaHistory() {
  if (uint32_t(millis() - lastInaHistoryAt) < INA_HISTORY_MS) return;
  lastInaHistoryAt = millis();
  const InaSample sample = readIna219();
  // Only successful transactions become graph points. An I2C failure is never
  // converted into a plausible zero-value measurement.
  if (!sample.valid) return;
  inaHistory[inaHistoryNext].at = millis();
  inaHistory[inaHistoryNext].volts = sample.busVolts;
  inaHistory[inaHistoryNext].milliamps = sample.currentMilliamps;
  inaHistoryNext = (inaHistoryNext + 1) % INA_HISTORY_SIZE;
  if (inaHistoryUsed < INA_HISTORY_SIZE) ++inaHistoryUsed;
}

bool readVemlRegister(uint8_t reg, uint16_t &value) {
  Wire.beginTransmission(VEML7700_I2CADDR_DEFAULT);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0) return false;
  const size_t received = Wire.requestFrom(uint16_t(VEML7700_I2CADDR_DEFAULT), size_t(2), true);
  if (received != 2) {
    while (Wire.available()) Wire.read();
    return false;
  }
  value = uint8_t(Wire.read());
  value |= uint16_t(Wire.read()) << 8;
  return true;
}

void initializeVeml7700() {
  vemlReady = false;
  if (!i2cReady) return;
  Wire.beginTransmission(VEML7700_I2CADDR_DEFAULT);
  const uint8_t ack = Wire.endTransmission();
  if (ack != 0 || !veml7700.begin(&Wire)) {
    Serial.printf("[VEML7700] unavailable at 0x10 | I2C=%u; lux remains unavailable.\n", ack);
    addWebEvent("VEML7700 unavailable at 0x10 (I2C=%u)", ack);
    return;
  }
  veml7700.setGain(VEML7700_GAIN_1);
  veml7700.setIntegrationTime(VEML7700_IT_100MS, false);
  veml7700.interruptEnable(false);
  veml7700.powerSaveEnable(false);
  veml7700.enable(true);
  Wire.setClock(100000);
  vemlConfiguredAt = millis();
  vemlReady = true;
  Serial.println("[VEML7700] ready at 0x10 | gain=1x | integration=100 ms");
  addWebEvent("VEML7700 ready: gain 1x, integration 100 ms");
}

void serviceVeml7700() {
  if (!vemlReady || uint32_t(millis() - vemlConfiguredAt) < 100 ||
      uint32_t(millis() - lastVemlSampleAt) < VEML_SAMPLE_MS) return;
  lastVemlSampleAt = millis();
  uint16_t als = 0, white = 0;
  if (!readVemlRegister(VEML7700_ALS_DATA, als) || !readVemlRegister(VEML7700_WHITE_DATA, white)) {
    vemlSampleValid = false;
    Serial.println("[VEML7700] read error; lux marked unavailable (not zero).");
    addWebEvent("VEML7700 read error; lux unavailable");
    return;
  }
  latestAls = als;
  latestWhite = white;
  // Same verified individual-test conversion for gain 1x / 100 ms.
  latestLux = float(als) * 0.0576f;
  vemlSampleValid = isfinite(latestLux);
  if(vemlSampleValid) {
    lightTimes[lightNext]=millis(); lightLux[lightNext]=latestLux;
    lightNext=(lightNext+1)%60; if(lightUsed<60) ++lightUsed;
  }
  if (vemlSampleValid && latestLux > tamperThreshold && !tamperLatched) {
    tamperLatched = true;
    ManualSpeaker::queue(ManualSpeaker::Cue::WrongTamper);
    if (accessStoreReady) accessStore.putBool("tamper", true);
    employeeStartQueued = cardApproveQueued = insertionScanQueued = false;
    employeeIdentifiedAt = 0;
    disableLimiter("TAMPER: measured lux exceeds configured threshold");
    setApprovalState(ApprovalState::Fault,"TAMPER LOCKED: safe light and admin unlock required");
  }
}

void setRing(uint32_t color, const char *label) {
  if (!ringReady) return;
  static const char *previous = nullptr;
  static uint32_t previousColor=0xffffffff;
  if (previous == label && previousColor==color) return;
  previous = label;
  previousColor=color;
  ringState=label;
  statusRing.fill(color);
  statusRing.show();
  Serial.printf("[RGB] %s | GPIO42 | 12 GRB LEDs\n", label);
  addWebEvent("RGB %s", label);
}

void serviceRing() {
  // Indicator only: it never requests a route, source, or limiter state.
  if (!ringReady) return;
  if (tamperLatched || approvalState == ApprovalState::Fault || approvalState == ApprovalState::Denied || limiterFaultSeen || (limiterRequestedOn && digitalRead(LIMITER_FLT_PIN) == LOW)) {
    setRing(statusRing.Color(255, 0, 0), "FAULT / RED");
  } else if (int32_t(adminBlueUntil - millis()) > 0) {
    setRing(statusRing.Color(0, 0, 255), "ADMIN APPROVED / BLUE");
  } else if (approvalState == ApprovalState::Inserted || approvalState == ApprovalState::PendingAdmin || approvalState == ApprovalState::PendingEmployee || approvalState == ApprovalState::Inspecting) {
    setRing(statusRing.Color(255, 150, 0), "WAITING FOR ADMIN / YELLOW");
  } else if (pcRouteActive) {
    setRing(statusRing.Color(0, 255, 0), "PC ROUTE REQUESTED / GREEN");
  } else if (maxRouteActive) {
    setRing(statusRing.Color(0, 0, 255), "MAX SCAN / BLUE");
  } else {
    if(rgbOverride) setRing(rgbOverrideColor,"ADMIN COLOR OVERRIDE");
    else setRing(0, "OFF");
  }
}

uint8_t maxReadRegister(uint8_t reg) {
  if (!lockSharedSpi()) return 0xFF;
  digitalWrite(RFID_CS_PIN, HIGH);
  digitalWrite(TFT_CS_PIN, HIGH);
  SPI.beginTransaction(SPISettings(MAX_SPI_HZ, MSBFIRST, SPI_MODE0));
  digitalWrite(MAX_CS_PIN, LOW);
  SPI.transfer(uint8_t(0x80 | reg));
  const uint8_t value = SPI.transfer(0);
  digitalWrite(MAX_CS_PIN, HIGH);
  SPI.endTransaction();
  unlockSharedSpi();
  return value;
}

void maxWriteRegister(uint8_t reg, uint8_t value) {
  if (!lockSharedSpi()) return;
  digitalWrite(RFID_CS_PIN, HIGH);
  digitalWrite(TFT_CS_PIN, HIGH);
  SPI.beginTransaction(SPISettings(MAX_SPI_HZ, MSBFIRST, SPI_MODE0));
  digitalWrite(MAX_CS_PIN, LOW);
  SPI.transfer(uint8_t(0x80 | reg | 0x02));
  SPI.transfer(value);
  digitalWrite(MAX_CS_PIN, HIGH);
  SPI.endTransaction();
  unlockSharedSpi();
}

void testMaxRevisionOnly() {
  pinMode(MAX_CS_PIN, OUTPUT);
  digitalWrite(MAX_CS_PIN, HIGH);
  pinMode(MAX_IRQ_PIN, INPUT_PULLUP);
  pinMode(MAX_RESET_PIN, OUTPUT);
  digitalWrite(MAX_RESET_PIN, LOW);
  beginSharedSpi();
  delay(10);
  digitalWrite(MAX_RESET_PIN, HIGH);
  delay(20);

  // PINCTL=0x18 enables full-duplex SPI/MISO and level-active-low IRQ. This
  // volatile controller setup is necessary for the revision read only; it
  // does not initialize a USB host, supply VBUS, or route USB data.
  maxWriteRegister(0x0A, 0x18);
  maxRevision = maxReadRegister(0x10);
}

void initializeRfid() {
  if (!lockSharedSpi()) {
    Serial.println("[RFID] Initialization skipped: shared SPI mutex unavailable.");
    addWebEvent("RFID initialization skipped: SPI mutex unavailable");
    return;
  }
  digitalWrite(MAX_CS_PIN, HIGH);
  digitalWrite(TFT_CS_PIN, HIGH);
  // SPI pins were initialized once by beginSharedSpi(). PCD_Init() only
  // configures the RC522; it does not change USB routing or power state.
  rfid.PCD_Init();
  delay(4);
  rfidVersion = rfid.PCD_ReadRegister(MFRC522::VersionReg);
  unlockSharedSpi();
  rfidReady = rfidVersion != 0x00 && rfidVersion != 0xFF;
  Serial.printf("[RFID] CS8 RST9 | VersionReg=0x%02X | %s\n", rfidVersion,
                rfidReady ? "polling enabled; UID reads are informational only" : "communication/power error; polling disabled");
  addWebEvent("RFID VersionReg=0x%02X: %s", rfidVersion,
              rfidReady ? "reader ready" : "communication error");
}

void pollRfid() {
  // RC522 card transactions can wait tens of milliseconds. Give MAX priority
  // through the attach/configuration phase; card roles are needed afterwards.
  if(maxRouteActive && !usb.configured) return;
  if (!rfidReady || uint32_t(millis() - lastRfidPollAt) < RFID_POLL_MS) return;
  lastRfidPollAt = millis();
  if (!lockSharedSpi()) return; // MAX activity has priority; retry next poll.
  digitalWrite(MAX_CS_PIN, HIGH);
  digitalWrite(TFT_CS_PIN, HIGH);
  if (!rfid.PICC_IsNewCardPresent()) {
    unlockSharedSpi();
    return;
  }
  if (!rfid.PICC_ReadCardSerial()) {
    rfid.PCD_StopCrypto1();
    unlockSharedSpi();
    Serial.println("[RFID] Card detected but UID read failed; remove and retry.");
    addWebEvent("RFID UID read failed; no access action taken");
    return;
  }

  char uid[sizeof(lastRfidUid)] = {};
  size_t used = 0;
  for (uint8_t i = 0; i < rfid.uid.size && used < sizeof(uid) - 1; ++i) {
    used += snprintf(uid + used, sizeof(uid) - used, i ? ":%02X" : "%02X", rfid.uid.uidByte[i]);
  }
  const MFRC522::PICC_Type type = rfid.PICC_GetType(rfid.uid.sak);
  const String typeName(rfid.PICC_GetTypeName(type));
  snprintf(lastRfidUid, sizeof(lastRfidUid), "%s", uid);
  snprintf(lastRfidType, sizeof(lastRfidType), "%s", typeName.length() ? typeName.c_str() : "Unknown");
  lastRfidReadAt = millis();
  // UID is intentionally only an employee identifier. It grants no route or
  // approval by itself and expires before a dashboard scan request.
  const MFRC522::StatusCode halted = rfid.PICC_HaltA();
  rfid.PCD_StopCrypto1();
  unlockSharedSpi();

  handleRoleCard();

  Serial.printf("[RFID] UID=%s | type=%s | read @%lu ms | employee identification only; no route/access action.\n",
                lastRfidUid, lastRfidType, (unsigned long)lastRfidReadAt);
  addWebEvent("RFID UID=%s type=%s @%lu ms", lastRfidUid, lastRfidType, (unsigned long)lastRfidReadAt);
  if (halted != MFRC522::STATUS_OK) {
    Serial.printf("[RFID] Halt warning: %s\n", rfid.GetStatusCodeName(halted));
  }
}

const char *usbClassName(uint8_t code) {
  switch (code) {
    case 0x00: return "class at interface";
    case 0x03: return "HID";
    case 0x08: return "Mass Storage";
    case 0x09: return "Hub";
    case 0xFF: return "Unavailable";
    default: return "Other";
  }
}

void initializeTft() {
  pinMode(TFT_CS_PIN, OUTPUT);
  digitalWrite(TFT_CS_PIN, HIGH);
  if (!lockSharedSpi()) {
    Serial.println("[TFT] Initialization skipped: shared SPI mutex unavailable.");
    addWebEvent("TFT initialization skipped: SPI mutex unavailable");
    return;
  }
  // #2050 is used without an ESP32 reset wire. The physically installed panel
  // faces opposite the prior integration, so use the other landscape view.
  tft.begin(TFT_SPI_HZ);
  tft.setRotation(1);
  tft.setTextWrap(false);
  tft.fillScreen(HX8357_BLACK);
  unlockSharedSpi();
  tftReady = true;
  tftFirstDraw = true;
  Serial.println("[TFT] HX8357D init commands sent | CS10 DC11 RST=-1 rotation=1 SPI=4MHz; inspect panel for physical confirmation.");
  addWebEvent("TFT initialization commands sent; physical display not yet verified");
}

void requestTftRecovery() {
  tftRecoveryRequested = true;
  addWebEvent("TFT redraw requested; USB routes unchanged");
}

void buildTftLines(char lines[7][64]) {
  InaSample sample = latestInaSample;
  if(uint32_t(millis()-latestInaSampleAt)>2000)sample.valid=false;
  const char *route = maxRouteActive ? "PORT1 / MAX" : pcRouteActive ? "PORT2 / PC" : "OFF";
  const char *vin = digitalRead(TPS_PR1_PIN) == HIGH ? "VIN1 EXT" : "VIN2 PC";
  snprintf(lines[0], 64, "ZeroTrustUSB");
  snprintf(lines[1], 64, "%.60s", tamperLatched ? "TAMPER LOCKED" : workflowActive ? approvalStateName() : approvalState==ApprovalState::Denied ? "REJECTED" : route);
  if (sample.valid) snprintf(lines[2], 64, "INA: %.3fV  %.2fmA", sample.busVolts, sample.currentMilliamps);
  else snprintf(lines[2], 64, "INA: INVALID / UNAVAILABLE");
  snprintf(lines[3], 64, "%.60s", approvalReason.c_str());
  if (vemlSampleValid) snprintf(lines[4], 64, "Lux: %.1f (ALS %u)", latestLux, latestAls);
  else snprintf(lines[4], 64, "Lux: SENSOR ERROR");
  snprintf(lines[5], 64, "RFID: %.52s", lastRfidUid);
  if (usb.configured) snprintf(lines[6], 64, "USB: %04X:%04X %.38s", usb.vid, usb.pid, usb.product);
  else if (usb.attached) snprintf(lines[6], 64, "USB: ATTACHED / ENUMERATING");
  else snprintf(lines[6], 64, "USB: NO DEVICE");
  if(tftContent==1) {
    snprintf(lines[2],64,"GPIO2 %s | session %lu",insertionPresent()?"INSERTED":"REMOVED",(unsigned long)physicalSession);
    snprintf(lines[4],64,"Approval %s | FLT %s",approvedForInsertion?"YES":"NO",digitalRead(LIMITER_FLT_PIN)?"HIGH":"LOW");
  } else if(tftContent==2) {
    snprintf(lines[5],64,"EN6 %s | OE41 %s",digitalRead(LIMITER_EN_PIN)?"HIGH":"LOW",digitalRead(TS3_OE_PIN)?"HIGH":"LOW");
  }
}

void serviceTft() {
  if(!tftReady || !tftRowCanvas.getBuffer()) return;
  if(maxRouteActive && usb.attached && !usb.configured) return;
  static int row=-1;
  static uint8_t stripe=0;
  static char activeLine[64]={};
  static uint16_t foreground=HX8357_WHITE;
  if(tftRecoveryRequested && !limiterRequestedOn) {
    initializeTft();
    memset(tftPreviousLines,0,sizeof(tftPreviousLines));
    tftRecoveryRequested=false; row=-1;tftNextRow=0;
    addWebEvent("TFT recovery init sent while output OFF; inspect screen");
    return;
  }
  // Sample a frame periodically, but do not insert a delay between its rows.
  if(!lastTftRefreshAt || uint32_t(millis()-lastTftRefreshAt)>=TFT_REFRESH_MS) {
    lastTftRefreshAt=millis();
    buildTftLines(tftDesiredLines);
  }
  if(row<0) {
    for(uint8_t n=0;n<7;++n) {
      uint8_t candidate=(tftNextRow+n)%7;
      if(tftFirstDraw || strcmp(tftDesiredLines[candidate],tftPreviousLines[candidate])) {
        row=candidate;tftNextRow=(candidate+1)%7;
        snprintf(activeLine,sizeof(activeLine),"%s",tftDesiredLines[row]);break;
      }
    }
    if(row<0)return;
    stripe=0;
    foreground=row==0?HX8357_CYAN:tamperLatched?HX8357_RED:HX8357_WHITE;
    tftRowCanvas.fillScreen(0);tftRowCanvas.setTextWrap(false);
    // Reasons/product strings must fit rather than clipping at the right edge.
    tftRowCanvas.setTextSize(row==0?3:strlen(activeLine)>38?1:2);tftRowCanvas.setTextColor(1);
    tftRowCanvas.setCursor(10,10);tftRowCanvas.print(activeLine);
  }
  const uint8_t *bits=tftRowCanvas.getBuffer();
  for(uint16_t y=0;y<2;++y)for(uint16_t x=0;x<480;++x) {
    size_t bit=(size_t(stripe+y)*480)+x;
    tftPixels[y*480+x]=(bits[bit/8]&(0x80>>(bit%8)))?foreground:HX8357_BLACK;
  }
  if(!lockSharedSpi())return;
  const uint32_t stripStarted=micros();
  digitalWrite(MAX_CS_PIN,HIGH);digitalWrite(RFID_CS_PIN,HIGH);
  tft.startWrite();
  tft.setAddrWindow(0,4+row*45+stripe,480,2);
  tft.writePixels(tftPixels,480*2);
  tft.endWrite();digitalWrite(TFT_CS_PIN,HIGH);
  unlockSharedSpi();
  tftLastStripUs=uint32_t(micros()-stripStarted);
  if(tftLastStripUs>tftMaxStripUs)tftMaxStripUs=tftLastStripUs;
  stripe+=2;
  if(stripe>=42) {
    snprintf(tftPreviousLines[row],64,"%s",activeLine);
    row=-1;
    if(tftNextRow==0)tftFirstDraw=false;
  }
}

void clearUsbState(const char *reason) {
  usb = UsbState{};
  Serial.printf("[USB] %s\n", reason);
  addWebEvent("USB: %s", reason);
}

void handleUsbDetach(const char *reason) {
  if(transferringToPc || pcRouteActive) {
    addWebEvent("MAX detached after ownership handoff; GPIO2 monitors physical removal"); return;
  }
  const bool expectedRetry=enumRetryPending || retryDetachExpected;
  if (workflowActive && !expectedRetry && !transferringToPc && approvalState != ApprovalState::ApprovedPc)
    disableLimiter("Drive detached; insertion approval cancelled");
  if(!expectedRetry) {
    employeeStartQueued=cardApproveQueued=false;
    approvedForInsertion=inspectedForInsertion=false;
    approvedSession=inspectedSession=0;
  }
  clearUsbState(reason);
  attachDiagnosticPending = false;
  if (expectedRetry) {
    // This removal was deliberately caused by the one clean data retry. Keep
    // its scheduled re-enable and its one-retry limit intact. HCD removal and
    // class unmount can both arrive; clear this expectation only on re-attach
    // or a physical removal / stop, not on the first duplicate notification.
    Serial.printf("[USB detach @%lu ms] expected during scheduled retry; retry remains pending.\n",
                  (unsigned long)millis());
    addWebEvent("USB detach expected during scheduled retry");
    return;
  }
  // A genuine removal starts the next drive with a fresh descriptor/retry
  // state. The MAX host itself remains running; no reset or power-cycle occurs.
  enumFirstDescriptorSeen = false;
  enumRetryUsed = false;
  Serial.printf("[USB detach @%lu ms] state cleared; next drive may use one clean retry.\n",
                (unsigned long)millis());
  addWebEvent("USB detach cleanup complete");
}

void serviceAttachDiagnostic() {
  if (!attachDiagnosticPending) return;
  attachDiagnosticPending = false;
  const InaSample sample = readIna219();
  const bool fltHigh = digitalRead(LIMITER_FLT_PIN) == HIGH;
  const uint32_t age = uint32_t(millis() - latestInaSampleAt);
  const uint32_t elapsed = uint32_t(millis() - limiterEnabledAt);
  const uint32_t deadlineRemaining = limiterAutoTimeout && elapsed < EN_WINDOW_MS ? EN_WINDOW_MS - elapsed : 0;
  if (!sample.valid) {
    Serial.printf("[USB attach REJECTED event@%lu ms sample@%lu ms] INA invalid (age=%lu ms), FLT7=%s, m-deadline=%lu ms. OE41 HIGH before EN6 LOW.\n",
                  (unsigned long)attachEventAt, (unsigned long)millis(), (unsigned long)age, fltHigh ? "HIGH" : "LOW", (unsigned long)deadlineRemaining);
    addWebEvent("USB attach rejected: INA sample invalid, FLT7=%s", fltHigh ? "HIGH" : "LOW");
    disableLimiter("USB attach rejected: INA sample invalid");
  } else if (!fltHigh) {
    Serial.printf("[USB attach REJECTED event@%lu ms sample@%lu ms] INA=%.3f V age=%lu ms, FLT7 LOW, m-deadline=%lu ms. OE41 HIGH before EN6 LOW.\n",
                  (unsigned long)attachEventAt, (unsigned long)millis(), sample.busVolts, (unsigned long)age, (unsigned long)deadlineRemaining);
    addWebEvent("USB attach rejected: FLT7 LOW at %.3f V", sample.busVolts);
    disableLimiter("USB attach rejected: FLT7 LOW");
  } else if (sample.busVolts < INA_MIN_VOLTS || sample.busVolts > INA_MAX_VOLTS) {
    Serial.printf("[USB attach REJECTED event@%lu ms sample@%lu ms] INA=%.3f V age=%lu ms outside 4.25-5.25 V, FLT7 HIGH, m-deadline=%lu ms. OE41 HIGH before EN6 LOW.\n",
                  (unsigned long)attachEventAt, (unsigned long)millis(), sample.busVolts, (unsigned long)age, (unsigned long)deadlineRemaining);
    addWebEvent("USB attach rejected: INA %.3f V outside guard", sample.busVolts);
    disableLimiter("USB attach rejected: INA voltage outside allowed range");
  } else {
    Serial.printf("[USB attach event@%lu ms sample@%lu ms] INA=%.3f V age=%lu ms, FLT7 HIGH, m-deadline=%lu ms; enumeration continues.\n",
                  (unsigned long)attachEventAt, (unsigned long)millis(), sample.busVolts, (unsigned long)age, (unsigned long)deadlineRemaining);
    addWebEvent("USB attach accepted: INA %.3f V FLT7 HIGH", sample.busVolts);
  }
}

void serviceEnumFailureDiagnostic() {
  if (!enumFailureDiagnosticPending) return;
  enumFailureDiagnosticPending = false;
  const InaSample sample = readIna219();
  const String voltage = sample.valid ? String(sample.busVolts, 3) : String("invalid");
  Serial.printf("[USB enum diagnostic event@%lu ms sample@%lu ms] %s result=0x%lX | INA=%s V FLT7=%s.\n",
                (unsigned long)enumFailureAt, (unsigned long)latestInaSampleAt, enumFailureEvent,
                (unsigned long)enumFailureResult, voltage.c_str(),
                digitalRead(LIMITER_FLT_PIN) == HIGH ? "HIGH" : "LOW");
  addWebEvent("USB enum diagnostic: %s result=0x%lX INA=%s V", enumFailureEvent,
              (unsigned long)enumFailureResult, voltage.c_str());
}

bool initializeMaxHost() {
  if (maxHostReady) return true;
  if (maxHostAttempted) {
    Serial.println("[MAX] Host initialization previously failed; reset the ESP32 before retrying. Keeping power/data off.");
    return false;
  }
  maxHostAttempted = true;
  Serial.println("[MAX] Initializing host only after m command preflight.");
  pinMode(MAX_CS_PIN, OUTPUT);
  digitalWrite(MAX_CS_PIN, HIGH);
  pinMode(MAX_IRQ_PIN, INPUT_PULLUP);
  pinMode(MAX_RESET_PIN, OUTPUT);
  digitalWrite(MAX_RESET_PIN, LOW);
  beginSharedSpi();
  delay(10);
  digitalWrite(MAX_RESET_PIN, HIGH);
  delay(20);
  maxWriteRegister(0x0A, 0x18); // full-duplex MISO + active-low level IRQ
  maxRevision = maxReadRegister(0x10);
  Serial.printf("[MAX] Host preflight REVISION=0x%02X\n", maxRevision);
  if (maxRevision == 0x00 || maxRevision == 0xFF) {
    Serial.println("[MAX] Host initialization FAILED: revision indicates SPI/power/reset fault.");
    return false;
  }

  tuh_configure_param_t config = {};
  config.max3421.max_nak = 1;
  config.max3421.pinctl = 0x08;
  if (!tuh_configure(MAX_PORT, TUH_CFGID_MAX3421, &config)) {
    Serial.println("[MAX] Host initialization FAILED: tuh_configure rejected MAX3421E.");
    return false;
  }
  const tusb_rhport_init_t init = {.role = TUSB_ROLE_HOST, .speed = TUSB_SPEED_FULL};
  maxHostReady = tusb_init(MAX_PORT, &init);
  Serial.printf("[MAX] Host initialization %s; USB enumeration is a separate hardware result.\n",
                maxHostReady ? "SUCCESS" : "FAILED");
  return maxHostReady;
}

void reportIna219() {
  const InaSample sample = readIna219();
  if (!sample.valid) {
    Serial.println("[INA219] unavailable; voltage/current are not reported as valid.");
    return;
  }
  Serial.printf("[INA219] bus=%.3f V | current=%.3f mA\n", sample.busVolts, sample.currentMilliamps);
}

void selectMaxPort1() {
  digitalWrite(TS3_OE_PIN, HIGH); // break before make
  digitalWrite(TS3_SELECT_PIN, LOW);
  delay(100);
  if(!insertionPresent() || tamperLatched || limiterFaultSeen || digitalRead(LIMITER_FLT_PIN)==LOW) {
    disableLimiter("MAX route aborted: removal, tamper or FLT during handoff"); return;
  }
  digitalWrite(TS3_OE_PIN, LOW);
  maxRouteActive = true;
  pcRouteActive = false;
  Serial.printf("[TS3] PORT1/MAX requested | OE41=%s S40=%s; GPIO readback is not USB traffic proof.\n",
                digitalRead(TS3_OE_PIN) == LOW ? "LOW" : "HIGH",
                digitalRead(TS3_SELECT_PIN) == LOW ? "LOW" : "HIGH");
}

void selectPcPort2() {
  // Keep data disconnected while changing the TS3 selection.
  digitalWrite(TS3_OE_PIN, HIGH);
  digitalWrite(TS3_SELECT_PIN, HIGH);
  delay(100);
  if(!InsertionPolicy::canRoutePc(insertionSnapshot()) || digitalRead(LIMITER_FLT_PIN)==LOW) {
    disableLimiter("PC route aborted: insertion approval/removal/FLT interlock"); return;
  }
  digitalWrite(TS3_OE_PIN, LOW);
  maxRouteActive = false;
  pcRouteActive = true;
  Serial.printf("[TS3] PORT2/PC requested | OE41=%s S40=%s; Windows enumeration, not GPIO readback, is the proof.\n",
                digitalRead(TS3_OE_PIN) == LOW ? "LOW" : "HIGH",
                digitalRead(TS3_SELECT_PIN) == HIGH ? "HIGH" : "LOW");
}

bool routePreflight(const char *context) {
  if (!limiterRequestedOn || digitalRead(LIMITER_FLT_PIN) == LOW) {
    Serial.printf("[%s] route rejected: limiter inactive or FLT7 LOW.\n", context);
    return false;
  }
  uint16_t volatileWiper = 0;
  if (!readMcpRegister(0x0C, "volatile WIPER0 route preflight", volatileWiper) ||
      volatileWiper != PROVISIONAL_400MA_WIPER_CODE) {
    Serial.printf("[%s] route rejected: WIPER0=0x%04X, require 0x00EA.\n", context, volatileWiper);
    return false;
  }
  const InaSample sample = readIna219();
  if (!sample.valid || sample.busVolts < INA_MIN_VOLTS || sample.busVolts > INA_MAX_VOLTS) {
    Serial.printf("[%s] route rejected: INA bus %s%.3f V; require a valid 4.25-5.25 V sample.\n",
                  context, sample.valid ? "" : "invalid/", sample.busVolts);
    return false;
  }
  return true;
}

void scheduleOneEnumRetry(const char *reason) {
  if (!maxRouteActive || enumRetryUsed || enumRetryPending) return;
  // Data-only retry: VBUS/EN remain on. The host sees a clean detach/re-attach
  // but the flash drive is not power-cycled or reset.
  digitalWrite(TS3_OE_PIN, HIGH);
  maxRouteActive = false;
  enumRetryPending = true;
  retryDetachExpected = true;
  enumRetryUsed = true;
  enumRetryAt = millis() + 250;
  Serial.printf("[USB retry] one clean data retry scheduled after %s; OE41 HIGH, EN6 remains HIGH.\n", reason);
}

void serviceEnumRetry() {
  if (!enumRetryPending || int32_t(millis() - enumRetryAt) < 0) return;
  enumRetryPending = false;
  if (!routePreflight("USB retry")) {
    disableLimiter("USB retry preflight failed");
    return;
  }
  selectMaxPort1();
  Serial.println("[USB retry] PORT1/MAX data re-enabled once; awaiting fresh attach/enumeration events.");
}

void IRAM_ATTR limiterFaultISR() {
  // Disconnect data before removing limiter power, without waiting for I2C,
  // Serial, or the next loop iteration. GPIO41 is in output bank 1.
  GPIO.out1_w1ts.val = uint32_t(1) << (TS3_OE_PIN - 32);
  GPIO.out_w1tc = uint32_t(1) << LIMITER_EN_PIN;
  limiterFaultSeen = true;
}

// MCP4561 READ selectors: register address in bits 7:4, CC=11 in bits 3:2.
// These transactions contain no data byte and cannot alter a wiper, TCON, or
// EEPROM location. Each MCP register is nine bits, returned as two bytes.
bool readMcpRegister(uint8_t selector, const char *name, uint16_t &value) {
  Wire.beginTransmission(MCP4561_ADDRESS);
  Wire.write(selector);
  const uint8_t writeResult = Wire.endTransmission(false); // repeated START
  if (writeResult != 0) {
    Serial.printf("[MCP4561] %s selector 0x%02X READ command failed: %u (%s)\n",
                  name, selector, writeResult, i2cError(writeResult));
    return false;
  }

  const size_t received = Wire.requestFrom(uint16_t(MCP4561_ADDRESS), size_t(2), true);
  if (received != 2) {
    while (Wire.available()) (void)Wire.read();
    Serial.printf("[MCP4561] %s selector 0x%02X read failed: expected 2 bytes, got %u\n",
                  name, selector, unsigned(received));
    return false;
  }

  value = uint16_t(uint8_t(Wire.read())) << 8;
  value |= uint8_t(Wire.read());
  return true;
}

struct LimitTableRow {
  float resistanceOhms;
  float nominalAmps;
  float minimumAmps;
  float maximumAmps;
};

// MIC2099 Table 2. The closest row is reported only as an estimate; this is
// not a calibrated current limit or permission to enable the power path.
constexpr LimitTableRow MIC2099_LIMIT_TABLE[] = {
  {1920.0f, 0.1f, 0.063f, 0.137f}, {1000.0f, 0.2f, 0.138f, 0.263f},
  { 672.0f, 0.3f, 0.211f, 0.391f}, { 508.0f, 0.4f, 0.288f, 0.517f},
  { 412.0f, 0.5f, 0.369f, 0.638f}, { 344.0f, 0.6f, 0.448f, 0.764f},
  { 298.0f, 0.7f, 0.533f, 0.884f}, { 263.0f, 0.8f, 0.620f, 1.002f},
  { 235.0f, 0.9f, 0.709f, 1.118f}, { 213.0f, 1.0f, 0.801f, 1.233f},
  { 195.0f, 1.1f, 0.895f, 1.346f},
};

void printMcpEstimate(uint16_t volatileWiper, uint16_t nonvolatileWiper, uint16_t tcon) {
  constexpr uint16_t WIPER_MASK = 0x01FF;
  constexpr float RAB_TYPICAL_OHMS = 5000.0f;
  constexpr float RW_TYPICAL_OHMS = 75.0f;
  const uint16_t code = volatileWiper & WIPER_MASK;

  if ((volatileWiper & ~WIPER_MASK) || (nonvolatileWiper & ~WIPER_MASK) || code > 256) {
    Serial.println("[MCP estimate] Invalid/reserved wiper bits returned; no MIC2099 estimate.");
    return;
  }
  // The Current Limit 5 Click schematic uses the A-to-wiper rheostat path to
  // ILIMIT. This is the same 5 kOhm/75 Ohm typical model retained in the
  // project's prior inspection budget, not a measured resistance.
  const float bottom = RAB_TYPICAL_OHMS * float(code) / 256.0f;
  const float estimatedOhms = RAB_TYPICAL_OHMS - bottom
                             + bottom * RW_TYPICAL_OHMS / (bottom + RW_TYPICAL_OHMS);
  if ((tcon & 0x000F) != 0x000F) {
    Serial.printf("[MCP estimate] TCON=0x%04X does not show the expected active P0 A/W/B path; no current estimate.\n", tcon);
    return;
  }

  const LimitTableRow *closest = &MIC2099_LIMIT_TABLE[0];
  for (const auto &row : MIC2099_LIMIT_TABLE) {
    if (fabsf(row.resistanceOhms - estimatedOhms) < fabsf(closest->resistanceOhms - estimatedOhms)) {
      closest = &row;
    }
  }
  if (estimatedOhms < 195.0f || estimatedOhms > 1920.0f) {
    Serial.printf("[MCP estimate] Wiper code=%u => RILIMIT about %.1f ohm typical; outside MIC2099 Table 2 range (195-1920 ohm), so no limit estimate.\n",
                  code, estimatedOhms);
    return;
  }
  Serial.printf("[MCP estimate] Wiper code=%u => RILIMIT about %.1f ohm typical; nearest MIC2099 Table 2 row: %.1f A nominal (%.3f-%.3f A data-sheet range). NOT bench verified.\n",
                code, estimatedOhms, closest->nominalAmps, closest->minimumAmps, closest->maximumAmps);
}

bool readMcpSnapshot(uint16_t &volatileWiper, uint16_t &nonvolatileWiper,
                     uint16_t &tcon, uint16_t &status) {
  const bool wiperOk = readMcpRegister(0x0C, "volatile WIPER0", volatileWiper);
  const bool nvWiperOk = readMcpRegister(0x2C, "nonvolatile WIPER0", nonvolatileWiper);
  const bool tconOk = readMcpRegister(0x4C, "TCON", tcon);
  const bool statusOk = readMcpRegister(0x5C, "STATUS", status);
  if (!(wiperOk && nvWiperOk && tconOk && statusOk)) {
    Serial.println("[MCP4561] Register snapshot INVALID due to the read error(s) above; no stale values or limit estimate used.");
    return false;
  }
  return true;
}

void reportMcpRegisters() {
  uint16_t volatileWiper = 0, nonvolatileWiper = 0, tcon = 0, status = 0;
  if (!readMcpSnapshot(volatileWiper, nonvolatileWiper, tcon, status)) return;
  Serial.printf("[MCP4561 SNAPSHOT] volatile WIPER0=0x%04X | nonvolatile WIPER0=0x%04X | TCON=0x%04X | STATUS=0x%04X\n",
                volatileWiper, nonvolatileWiper, tcon, status);
  printMcpEstimate(volatileWiper, nonvolatileWiper, tcon);
}

bool writeVolatileWiper0(uint16_t code) {
  if (code > 256) return false;
  // Address 0x00 + CC=00 (Write Data): D8 resides in command bit 0, then
  // D7:D0 follows. This never addresses nonvolatile Wiper0 (0x02).
  Wire.beginTransmission(MCP4561_ADDRESS);
  Wire.write(uint8_t((code >> 8) & 0x01));
  Wire.write(uint8_t(code & 0xFF));
  const uint8_t result = Wire.endTransmission(true);
  if (result != 0) {
    Serial.printf("[MCP4561] volatile WIPER0 write failed: %u (%s)\n", result, i2cError(result));
    return false;
  }
  return true;
}

void setProvisional400mA() {
  // Establish and retain fail-safe hardware states before any I2C write.
  digitalWrite(TS3_OE_PIN, HIGH);
  digitalWrite(LIMITER_EN_PIN, LOW);
  limiterRequestedOn = false;
  if (!i2cReady) {
    Serial.println("[MCP4561] limit_400ma REJECTED: I2C is unavailable; EN6 remains LOW.");
    return;
  }
  uint16_t volatileBefore = 0, nonvolatileBefore = 0, tcon = 0, status = 0;
  if (!readMcpSnapshot(volatileBefore, nonvolatileBefore, tcon, status)) {
    Serial.println("[MCP4561] limit_400ma REJECTED: valid pre-write snapshot unavailable.");
    return;
  }
  if ((tcon & 0x000F) != 0x000F) {
    Serial.printf("[MCP4561] limit_400ma REJECTED: TCON=0x%04X does not confirm active A/W/B terminals.\n", tcon);
    return;
  }
  if (status & 0x0002) {
    Serial.printf("[MCP4561] limit_400ma REJECTED: STATUS=0x%04X reports WiperLock0.\n", status);
    return;
  }
  Serial.printf("[MCP4561] Writing volatile WIPER0 only: code=%u (0x%03X), provisional 0.4 A target; EN6 LOW/OE41 HIGH.\n",
                PROVISIONAL_400MA_WIPER_CODE, PROVISIONAL_400MA_WIPER_CODE);
  if (!writeVolatileWiper0(PROVISIONAL_400MA_WIPER_CODE)) return;

  uint16_t volatileAfter = 0, nonvolatileAfter = 0, tconAfter = 0, statusAfter = 0;
  if (!readMcpSnapshot(volatileAfter, nonvolatileAfter, tconAfter, statusAfter)) {
    Serial.println("[MCP4561] Volatile write ACKed, but readback failed; EN6 remains LOW. Do not assume the setting applied.");
    return;
  }
  if (volatileAfter != PROVISIONAL_400MA_WIPER_CODE) {
    Serial.printf("[MCP4561] Volatile write/readback MISMATCH: expected 0x%04X, got 0x%04X. EN6 remains LOW.\n",
                  PROVISIONAL_400MA_WIPER_CODE, volatileAfter);
    return;
  }
  Serial.printf("[MCP4561] Volatile WIPER0 readback VERIFIED: 0x%04X. NV WIPER0 before=0x%04X after=0x%04X (%s).\n",
                volatileAfter, nonvolatileBefore, nonvolatileAfter,
                nonvolatileBefore == nonvolatileAfter ? "unchanged" : "CHANGED—inspect before enabling");
  printMcpEstimate(volatileAfter, nonvolatileAfter, tconAfter);
  Serial.println("[MCP4561] Volatile setting is lost on reset/power cycle; it is not a bench-verified current limit.");
}

void report() {
  uint8_t probe = 255;
  if (i2cReady) {
    Wire.beginTransmission(MCP4561_ADDRESS);
    // Address phase only: no register selection, wiper write, EEPROM access,
    // or current-limit configuration occurs in this test.
    probe = Wire.endTransmission(true);
  }

  Serial.printf("[Power Path SAFE] EN6=%s | FLT7 RAW=%s | OE41=%s | PR1_21=%s | S40=%s | ST47 RAW=%s\n",
                digitalRead(LIMITER_EN_PIN) == LOW ? "LOW (OFF)" : "HIGH (30-second manual test)",
                digitalRead(LIMITER_FLT_PIN) == LOW ? "LOW" : "HIGH",
                digitalRead(TS3_OE_PIN) == HIGH ? "HIGH (USB disconnected)" : maxRouteActive ? "LOW (PORT1/MAX requested)" : pcRouteActive ? "LOW (PORT2/PC requested)" : "LOW (UNEXPECTED)",
                digitalRead(TPS_PR1_PIN) == LOW ? "LOW (VIN2/PC requested)" : "HIGH (VIN1/external requested)",
                digitalRead(TS3_SELECT_PIN) == LOW ? "LOW (PORT1/MAX)" : "HIGH (PORT2/PC)",
                digitalRead(TPS_ST_PIN) == LOW ? "LOW" : "HIGH");
  if (!i2cReady) {
    Serial.println("[I2C] Initialization FAILED; MCP4561 was not probed.");
  } else if (probe == 0) {
    Serial.println("[I2C] MCP4561 expected address 0x2F ACK; ACK alone is not device identity.");
    reportMcpRegisters();
  } else {
    Serial.printf("[I2C] MCP4561 expected address 0x2F NO ACK: %u (%s)\n", probe, i2cError(probe));
  }
  Serial.println("[Safety] GPIO readbacks/raw ST/raw FLT do not prove physical voltage, switching, source selection, or USB isolation.");
}

void disableLimiter(const char *reason) {
  // Always break USB data first, then remove limiter power.
  digitalWrite(TS3_OE_PIN, HIGH);
  if(maxHostReady && !maxDisconnectPending && (maxRouteActive || hcd_port_connect_status(MAX_PORT) || tuh_connected(1))) {
    maxDisconnectPending=true;maxDisconnectedAt=millis();
  }
  maxRouteActive = false;
  pcRouteActive = false;
  enumRetryPending = false;
  retryDetachExpected = false;
  digitalWrite(LIMITER_EN_PIN, LOW);
  lastPowerReason=reason;
  limiterRequestedOn = false;
  limiterAutoTimeout = false;
  if(!transferringToPc) {
    approvedForInsertion=inspectedForInsertion=false;
    approvedSession=inspectedSession=0;
    approvalDeadlineAt=0;
  }
  if (workflowActive && !transferringToPc) {
    workflowActive = false;
    pendingInsertion = 0;
    setApprovalState(ApprovalState::Off, reason);
  }
  Serial.printf("[Safety @%lu ms] OE41 HIGH, then EN6 LOW | %s\n", (unsigned long)millis(), reason);
  addWebEvent("OFF/fault @%lu ms: %s", (unsigned long)millis(), reason);
}

void enableLimiterForWindow(bool useAutoTimeout = true) {
  if(!insertionPresent()) { addWebEvent("Power rejected: insertion switch not confirmed LOW"); return; }
  if (tamperLatched) { Serial.println("[Tamper] Enable rejected: admin unlock required"); return; }
  if (limiterRequestedOn) {
    Serial.println("[Limiter] Already ON; existing 30-second deadline is not extended.");
    return;
  }
  // OE is explicitly kept HIGH; this command never enables USB data.
  digitalWrite(TS3_OE_PIN, HIGH);
  if (digitalRead(LIMITER_EN_PIN) != LOW) {
    disableLimiter("on REJECTED: EN6 was not initially LOW");
    return;
  }
  if (digitalRead(LIMITER_FLT_PIN) == LOW) {
    lastPowerReason="FLT7 LOW before enable";
    Serial.println("[Limiter] on REJECTED: FLT7 is already LOW; EN6 remains LOW.");
    return;
  }
  if (!i2cReady) {
    Serial.println("[Limiter] on REJECTED: I2C unavailable; EN6 remains LOW.");
    lastPowerReason="Shared I2C initialization unavailable";
    return;
  }
  uint16_t volatileWiper = 0;
  if (!readMcpRegister(0x0C, "volatile WIPER0 pre-enable", volatileWiper)) {
    lastPowerReason="MCP4561 volatile WIPER0 read failed";
    Serial.println("[Limiter] on REJECTED: volatile WIPER0 readback failed; EN6 remains LOW.");
    return;
  }
  if (volatileWiper != PROVISIONAL_400MA_WIPER_CODE) {
    lastPowerReason=String("MCP4561 WIPER0 is 0x")+String(volatileWiper,HEX)+"; expected 0xEA";
    Serial.printf("[Limiter] on REJECTED: volatile WIPER0=0x%04X, need 0x%04X; run limit_400ma first. EN6 remains LOW.\n",
                  volatileWiper, PROVISIONAL_400MA_WIPER_CODE);
    return;
  }
  limiterFaultSeen = false;
  limiterRequestedOn = true;
  limiterAutoTimeout = useAutoTimeout;
  limiterEnabledAt = millis();
  digitalWrite(LIMITER_EN_PIN, HIGH);
  if (limiterFaultSeen || digitalRead(LIMITER_FLT_PIN) == LOW) {
    disableLimiter("FLT7 LOW at enable; immediate shutoff");
    return;
  }
  Serial.printf("[Limiter] EN6 HIGH | WIPER0=0x00EA verified | %s | OE41 remains HIGH until a route is accepted.\n",
                useAutoTimeout ? "30-second automatic deadline" : "manual off required (PC route)");
}

void startMaxPort1Test(bool workflow = false) {
  if(maxDisconnectPending) {
    lastPowerReason="Previous USB detach cleanup pending; power/data stay OFF";
    addWebEvent("MAX scan deferred: previous host session still clearing");return;
  }
  if(!insertionPresent()) { addWebEvent("MAX rejected: insert drive and release/re-press switch between plugs"); return; }
  if (tamperLatched) return;
  disableLimiter("m preflight: PORT1 data remains disconnected");
  // MODE is physically tied to 3V3: PR1 HIGH requests TPS VIN1/external.
  // OE is HIGH and EN is LOW throughout this source-selection change.
  digitalWrite(TPS_PR1_PIN, HIGH);
  delay(1);
  enumFirstDescriptorSeen = false;
  enumRetryPending = false;
  retryDetachExpected = false;
  enumRetryUsed = false;
  if (!i2cReady) {
    Serial.println("[m] REJECTED: I2C unavailable; EN6 LOW/OE41 HIGH.");
    lastPowerReason="Shared I2C unavailable before MAX inspection";
    return;
  }
  if (workflow) {
    // Employee operation includes the same documented volatile-only setup as
    // the dashboard button. EN/OE remain fail-safe during setup and readback.
    // The checks below still reject failed writes or mismatched readback.
    setProvisional400mA();
  }
  uint16_t volatileWiper = 0;
  if (!readMcpRegister(0x0C, "volatile WIPER0 m preflight", volatileWiper) ||
      volatileWiper != PROVISIONAL_400MA_WIPER_CODE) {
    lastPowerReason=String("Limiter setup/readback failed: WIPER0 0x")+String(volatileWiper,HEX)+"; expected 0xEA";
    Serial.printf("[m] REJECTED: volatile WIPER0=0x%04X, need 0x%04X. Run limit_400ma first.\n",
                  volatileWiper, PROVISIONAL_400MA_WIPER_CODE);
    return;
  }
  if (!initializeMaxHost()) {
    disableLimiter("m rejected: MAX host initialization failed");
    return;
  }
  enableLimiterForWindow(!workflow);
  if (!limiterRequestedOn) {
    disableLimiter("m rejected: limiter preflight/enable failed");
    return;
  }
  // INA219 conversion is short but finite. Keep data disconnected while the
  // powered branch settles, then require a fresh in-window reading.
  delay(20);
  const InaSample sample = readIna219();
  if (!sample.valid) {
    disableLimiter("MAX pre-route blocked: INA219 read failed; no valid voltage available");
    return;
  }
  if (sample.busVolts < INA_MIN_VOLTS || sample.busVolts > INA_MAX_VOLTS || digitalRead(LIMITER_FLT_PIN) == LOW) {
    Serial.printf("[m] REJECTED: pre-route bus=%.3f V FLT7=%s; required 4.25-5.25 V and FLT7 HIGH.\n",
                  sample.busVolts, digitalRead(LIMITER_FLT_PIN) == LOW ? "LOW" : "HIGH");
    char reason[144];
    snprintf(reason,sizeof(reason),"MAX pre-route blocked: INA %.3f V (require 4.25-5.25 V), FLT7 %s",
      sample.busVolts,digitalRead(LIMITER_FLT_PIN)==LOW?"LOW":"HIGH");
    disableLimiter(reason);
    return;
  }
  Serial.printf("[m] accepted: bus=%.3f V current=%.3f mA FLT7=HIGH; enabling PORT1/MAX data.\n",
                sample.busVolts, sample.currentMilliamps);
  addWebEvent("m accepted: INA %.3f V, FLT7 HIGH, VIN1 requested", sample.busVolts);
  selectMaxPort1();
  Serial.println("[m] PORT1/MAX data enabled for this 30-second gated test; wait for host logs.");
}

void startPcPort2Test() {
  if(!InsertionPolicy::canRoutePc(insertionSnapshot())) { addWebEvent("PC rejected: current physical insertion must be inspected and approved"); return; }
  if (tamperLatched) return;
  if (limiterRequestedOn || maxRouteActive || pcRouteActive) {
    Serial.println("[p] REJECTED: start only from OFF. Send off first; do not switch routes while active.");
    return;
  }
  if (!i2cReady) {
    Serial.println("[p] REJECTED: I2C unavailable; EN6 LOW/OE41 HIGH.");
    return;
  }

  // Required disabled-first sequence: select PORT2 while data remains off,
  // enable the guarded power branch, verify it, then connect data.
  digitalWrite(TS3_OE_PIN, HIGH);
  // MODE is physically tied to 3V3: PR1 LOW requests TPS VIN2/PC.
  // EN remains LOW until the guarded limiter enable below.
  digitalWrite(TPS_PR1_PIN, LOW);
  delay(1);
  digitalWrite(TS3_SELECT_PIN, HIGH);
  enableLimiterForWindow(false);
  if (!limiterRequestedOn) {
    disableLimiter("p rejected: limiter preflight/enable failed");
    return;
  }
  delay(20);
  const InaSample sample = readIna219();
  if (!sample.valid || sample.busVolts < INA_MIN_VOLTS || sample.busVolts > INA_MAX_VOLTS ||
      digitalRead(LIMITER_FLT_PIN) == LOW) {
    Serial.printf("[p] REJECTED: pre-route INA=%s%.3f V FLT7=%s; required valid 4.25-5.25 V and FLT7 HIGH.\n",
                  sample.valid ? "" : "invalid/", sample.busVolts,
                  digitalRead(LIMITER_FLT_PIN) == LOW ? "LOW" : "HIGH");
    String reason="PC pre-route blocked: INA ";
    reason+=sample.valid?String(sample.busVolts,3)+" V":"READ FAILED";
    reason+=" (require 4.25-5.25 V), FLT7 ";
    reason+=digitalRead(LIMITER_FLT_PIN)==LOW?"LOW":"HIGH";
    disableLimiter(reason.c_str());
    return;
  }
  Serial.printf("[p] accepted: bus=%.3f V current=%.3f mA FLT7=HIGH; enabling PORT2/PC data.\n",
                sample.busVolts, sample.currentMilliamps);
  addWebEvent("p accepted: INA %.3f V, FLT7 HIGH, VIN2 requested", sample.busVolts);
  selectPcPort2();
  Serial.println("[p] PORT2/PC active with no automatic timeout. Safely eject in Windows, then send off.");
}

void dispatchCommand(const char *text, const char *origin) {
  if (!text || !*text) return;
  if (workflowActive && (!strcmp(text,"m") || !strcmp(text,"p") || !strcmp(text,"on") || !strcmp(text,"limit_400ma"))) {
    addWebEvent("Diagnostic command rejected during approval workflow"); return;
  }
  if (pcRouteActive && !strcmp(text,"off")) {
    Serial.println("[PC] Safely eject in Windows first, then use admin confirmed revoke."); return;
  }
  addWebEvent("%s command: %s", origin, text);
  if (!strcmp(text, "on")) enableLimiterForWindow();
  else if (!strcmp(text, "off")) disableLimiter("manual off command");
  else if (!strcmp(text, "limit_400ma")) setProvisional400mA();
  else if (!strcmp(text, "m")) startMaxPort1Test();
  else if (!strcmp(text, "p")) startPcPort2Test();
  else if (!strcmp(text, "tft_redraw")) {
    requestTftRecovery();
    Serial.printf("[TFT] redraw requested by %s; routes and power unchanged.\n", origin);
  }
  else if (!strcmp(text, "status")) printStatus();
  else if (!strcmp(text, "debug")) {
    debugEnabled = !debugEnabled;
    Serial.printf("[debug] %s\n", debugEnabled ? "ON: 2-second detailed snapshots enabled" : "OFF: events only");
    addWebEvent("debug %s", debugEnabled ? "enabled" : "disabled");
  } else {
    Serial.printf("[Serial] Unknown command from %s: %s\n", origin, text);
    addWebEvent("rejected unknown command: %s", text);
  }
}

String webStatusText() {
  const InaSample sample = readIna219();
  uint16_t wiper = 0;
  const bool wiperValid = i2cReady && readMcpRegister(0x0C, "volatile WIPER0 web status", wiper);
  const char *route = maxRouteActive ? "PORT1/MAX" : pcRouteActive ? "PORT2/PC" : "OFF";
  const char *selectedVin = digitalRead(TPS_PR1_PIN) == HIGH ? "VIN1/external requested" : "VIN2/PC requested";
  String rfidText = rfidReady ? String("ready, UID=") + lastRfidUid + " type=" + lastRfidType +
                                   " @" + String(lastRfidReadAt) + " ms"
                               : String("unavailable, VersionReg=0x") + String(rfidVersion, HEX);
  char line[512];
  snprintf(line, sizeof(line),
           "Route: %s\nTPS selection: %s (GPIO readback only)\nEN6: %s | OE41: %s | FLT7 raw: %s\n"
           "INA219: %s\nWIPER0: %s\nMAX: %s, REV=0x%02X\nUSB: %s\nRFID: %s\n"
           "PC mode: safely eject the drive in Windows before OFF.",
           route, selectedVin,
           digitalRead(LIMITER_EN_PIN) == HIGH ? "HIGH" : "LOW",
           digitalRead(TS3_OE_PIN) == HIGH ? "HIGH" : "LOW",
           digitalRead(LIMITER_FLT_PIN) == HIGH ? "HIGH" : "LOW",
           sample.valid ? (String(sample.busVolts, 3) + " V, " + String(sample.currentMilliamps, 3) + " mA").c_str() : "unavailable/invalid",
           wiperValid ? (String("0x") + String(wiper, HEX)).c_str() : "unavailable",
           maxHostReady ? "host ready" : maxHostAttempted ? "host init failed" : "not started",
           maxRevision,
           usb.configured ? (String("configured VID=") + String(usb.vid, HEX) + " PID=" + String(usb.pid, HEX) + " product=" + usb.product).c_str()
                          : usb.attached ? "attached/enumerating" : "none",
           rfidText.c_str());
  return String(tamperLatched ? "TAMPER LOCKED" : approvalStateName()) + "\n" + approvalReason + "\nEmployee UID: " + employeeUid +
    "\nSaved USB approvals: " + String(approvedKeyCount) + " (copyable descriptor identifiers)" +
    "\nRequest/insertion: " + String(pendingInsertion) + "\n" + String(line) +
    "\nManufacturer: " + usb.manufacturer + "\nCapacity: " +
    (usb.capacityBytes ? String(double(usb.capacityBytes) / 1e9, 3) + " GB" : String("Unavailable")) +
    "\nUSB class: 0x" + String(usb.deviceClass ? usb.deviceClass : usb.interfaceClass, HEX);
}

bool requireAdmin() {
  const String origin=webServer.header("Origin");
  if(origin.length() && origin!=String("http://")+webServer.hostHeader()) {
    webServer.send(403,"text/plain","Cross-origin admin request rejected"); return false;
  }
  if (!adminSessionValid() || adminToken.isEmpty() ||
      webServer.header("Cookie") != String("ztadmin=") + adminToken) {
    webServer.send(401, "text/plain", "Admin login required / session expired"); return false;
  }
  return true;
}

String usbApprovalKey() {
  // Descriptor identifiers are copyable; this is a demo allow-list, not proof
  // of a physical device or a malware/file scan.
  return String(usb.vid,HEX)+":"+String(usb.pid,HEX)+":"+usb.manufacturer+":"+usb.product;
}

bool usbKnown() {
  const String key=usbApprovalKey();
  for(uint8_t i=0;i<approvedKeyCount;++i) if(approvedKeys[i]==key) return true;
  return false;
}

bool rememberUsb() {
  if(usbKnown()) return true;
  if(!accessStoreReady) return false;
  uint8_t slot=approvedKeyCount;
  for(uint8_t i=0;i<approvedKeyCount;++i)if(!approvedKeys[i].length()||approvedKeys[i]=="disabled"){slot=i;break;}
  if(slot>=32)return false;
  String name="usb"+String(slot);
  const String key=usbApprovalKey();
  if(accessStore.putString(name.c_str(),key)!=key.length()) return false;
  if(slot==approvedKeyCount){if(accessStore.putUChar("count",approvedKeyCount+1)!=1)return false;++approvedKeyCount;}
  approvedKeys[slot]=key;
  return true;
}

void approveCurrentUsb(bool save) {
  const bool allowedRole=save ? approvalState==ApprovalState::PendingAdmin :
    approvalState==ApprovalState::PendingEmployee && employeeRecentlyIdentified() && usbKnown();
  if(!allowedRole || !InsertionPolicy::canDecide(insertionSnapshot()) || tamperLatched || !workflowActive || !usb.configured ||
      !approvalDeadlineAt || int32_t(millis()-approvalDeadlineAt)>=0) return;
  if(save && !rememberUsb()) {
    disableLimiter("USB registry unavailable/full; approval not saved");
    setApprovalState(ApprovalState::Denied,"Could not persist USB approval; OFF"); return;
  }
  approvedForInsertion=true; approvedSession=physicalSession;
  transferringToPc=true;
  disableLimiter("Approved insertion: MAX disconnected before VIN2 handoff");
  startPcPort2Test();
  transferringToPc=false;
  pendingInsertion=0;
  if(pcRouteActive) {
    setApprovalState(ApprovalState::ApprovedPc,"Approved USB: PC route requested; Windows must enumerate; safe eject before removal");
    adminBlueUntil=millis()+1500;
    ManualSpeaker::queue(ManualSpeaker::Cue::Approved);
  } else {
    workflowActive=false;
    setApprovalState(ApprovalState::Fault,"PC fresh voltage/FLT/wiper validation failed; OFF");
  }
}

void handleRoleCard() {
  const uint8_t role=roleOf(lastRfidUid);
  lastCardDecision=role==1?"Employee identified":role==2?"Admin card identified":"Unknown/disabled card rejected";
  if(tamperLatched) {
    if(role==2 && vemlSampleValid && latestLux<=tamperThreshold &&
        uint32_t(millis()-lastVemlSampleAt)<2000 && accessStoreReady && accessStore.putBool("tamper",false)==1) {
      tamperLatched=false; adminBlueUntil=millis()+1500;
      setApprovalState(ApprovalState::Off,"Admin cleared tamper; employee card required to restart");
    } else addWebEvent("Tamper unlock rejected: admin card and fresh lux <=150 required");
    return;
  }
  if(role==1) {
    if(!insertionPresent()) {
      employeeIdentifiedAt=0;
      addWebEvent("Employee identification rejected: insert drive first");
      return;
    }
    snprintf(employeeUid,sizeof(employeeUid),"%s",lastRfidUid);
    employeeIdentifiedAt=millis();employeeSession=physicalSession;
    if(!limiterRequestedOn && !workflowActive) {
      if(digitalRead(LIMITER_FLT_PIN)==HIGH) limiterFaultSeen=false;
      snprintf(employeeUid,sizeof(employeeUid),"%s",lastRfidUid);
      employeeIdentifiedAt=millis();employeeSession=physicalSession;employeeStartQueued=true;
    } else if(approvalState==ApprovalState::PendingAdmin) {
      ManualSpeaker::queue(ManualSpeaker::Cue::WrongTamper);
      disableLimiter("Employee cannot approve unknown USB");
      setApprovalState(ApprovalState::Denied,"Wrong role: admin required; request rejected");
    }
  } else if(role==2) {
    if(approvalState==ApprovalState::PendingAdmin) cardApproveQueued=true;
    else if(!pcRouteActive) {
      ManualSpeaker::queue(ManualSpeaker::Cue::WrongTamper);
      disableLimiter("Admin card rejected for employee-only verification");
      setApprovalState(ApprovalState::Denied,"Wrong role: employee card required for saved USB");
    }
  } else if(!pcRouteActive) {
    ManualSpeaker::queue(ManualSpeaker::Cue::WrongTamper);
    disableLimiter("Unknown RFID card rejected");
    setApprovalState(ApprovalState::Denied,"Unknown card; access rejected");
  } else {
    ManualSpeaker::queue(ManualSpeaker::Cue::WrongTamper);
    addWebEvent("Unknown card rejected; mounted PC route unchanged, safe eject required");
  }
}

void serviceApproval() {
  if(tamperLatched) return;
  if(insertionScanQueued && !maxDisconnectPending) {
    insertionScanQueued=false;
    if(!limiterRequestedOn && !workflowActive && insertionPresent()) {
      if(digitalRead(LIMITER_FLT_PIN)==HIGH)limiterFaultSeen=false;
      clearUsbState("Switch-triggered fresh MAX inspection");
      startMaxPort1Test(true);
      if(maxRouteActive) {
        workflowActive=true;insertionId=physicalSession;inspectedAt=0;
        setApprovalState(ApprovalState::Inspecting,"Automatic MAX scan after insertion; reading USB descriptors");
        approvalDeadlineAt=millis()+APPROVAL_TIMEOUT_MS;
      } else setApprovalState(ApprovalState::Fault,lastPowerReason.c_str());
    }
  }
  if(employeeStartQueued && !maxDisconnectPending) {
    employeeStartQueued=false;
    if(!limiterRequestedOn && !workflowActive && InsertionPolicy::canInspect(insertionSnapshot())) {
      clearUsbState("Employee starts fresh USB insertion inspection");
      startMaxPort1Test(true);
      if(maxRouteActive) {
        workflowActive=true; insertionId=physicalSession; inspectedAt=0;
        setApprovalState(ApprovalState::Inspecting,"Employee recognized; insert USB and wait for MAX descriptors");
        approvalDeadlineAt=millis()+APPROVAL_TIMEOUT_MS;
      } else setApprovalState(ApprovalState::Fault,lastPowerReason.c_str());
      employeeIdentifiedAt=0;
    }
    else addWebEvent("Employee request rejected: confirmed insertion required");
  }
  if (workflowActive && approvalState == ApprovalState::Inspecting && usb.configured) {
    if(!inspectedAt) inspectedAt=millis();
    if(uint32_t(millis()-inspectedAt)<1500) return;
    pendingInsertion = insertionId;
    inspectedForInsertion=true; inspectedSession=physicalSession;
    if(usbKnown()) setApprovalState(ApprovalState::PendingEmployee,"Saved USB identified; tap an active employee card for this insertion");
    else setApprovalState(ApprovalState::PendingAdmin, "Unknown USB inspected; tap admin card to approve and save it");
    approvalDeadlineAt = millis() + APPROVAL_TIMEOUT_MS;
    if(usbKnown()) addWebEvent("Saved USB rule matched; current insertion requires employee verification");
  }
  if(workflowActive && approvalState==ApprovalState::PendingEmployee && employeeRecentlyIdentified()) approveCurrentUsb(false);
  if(cardApproveQueued) { cardApproveQueued=false; approveCurrentUsb(true); }
  if (workflowActive && approvalState != ApprovalState::ApprovedPc && approvalDeadlineAt &&
      int32_t(millis() - approvalDeadlineAt) >= 0) {
    disableLimiter("Approval/inspection deadline expired");
    setApprovalState(ApprovalState::TimedOut, "Request expired; identify again and request a new scan");
  }
}

void registerApprovalWeb() {
  static const char *headers[] = {"Cookie","Origin"};
  webServer.collectHeaders(headers, 2);
  webServer.on("/approved",HTTP_GET,[] {
    if(!requireAdmin()) return;
    String list="Saved USB descriptor identities (copyable; not cryptographic proof):\n";
    for(uint8_t i=0;i<approvedKeyCount;++i) list+=String(i+1)+". "+approvedKeys[i]+"\n";
    if(!approvedKeyCount) list+="No USBs approved yet.\n";
    webServer.send(200,"text/plain",list);
  });
  webServer.on("/login", HTTP_POST, [] {
    const String origin=webServer.header("Origin");
    if(origin.length() && origin!=String("http://")+webServer.hostHeader()) {webServer.send(403,"text/plain","Cross-origin login rejected");return;}
    if (int32_t(loginRetryAt - millis()) > 0) { webServer.send(429,"text/plain","Wait before retrying"); return; }
    loginRetryAt = millis() + 2000;
    if (webServer.arg("password") != DASHBOARD_PASSWORD) { webServer.send(403,"text/plain","Invalid admin password"); return; }
    char token[33];
    snprintf(token,sizeof(token),"%08lx%08lx%08lx%08lx",(unsigned long)esp_random(),(unsigned long)esp_random(),(unsigned long)esp_random(),(unsigned long)esp_random());
    adminToken = token; adminSessionUntil = millis() + ADMIN_SESSION_MS;
    webServer.sendHeader("Set-Cookie",String("ztadmin=")+adminToken+"; HttpOnly; SameSite=Strict; Path=/; Max-Age=600");
    webServer.send(200,"text/plain","Admin session opened for 10 minutes");
  });
  webServer.on("/request",HTTP_POST,[] {
    if (!InsertionPolicy::canInspect(insertionSnapshot()) || limiterRequestedOn || workflowActive) { webServer.send(409,"text/plain","Confirmed insertion and recent employee identification required; tamper must be unlocked"); return; }
    clearUsbState("New employee request; discard previous descriptor snapshot");
    startMaxPort1Test(true);
    if (!maxRouteActive) { webServer.send(409,"text/plain",lastPowerReason); return; }
    workflowActive = true; insertionId=physicalSession; inspectedAt=0;
    setApprovalState(ApprovalState::Inspecting,"Employee requested descriptor inspection; no file/malware scan");
    approvalDeadlineAt = millis()+APPROVAL_TIMEOUT_MS;
    employeeIdentifiedAt = 0;
    webServer.send(200,"text/plain","Inspection requested");
  });
  webServer.on("/decision",HTTP_POST,[] {
    if (!requireAdmin()) return;
    if (!InsertionPolicy::decisionAllowed(insertionSnapshot(),true,uint32_t(webServer.arg("request").toInt()),pendingInsertion,
          approvalDeadlineAt && int32_t(millis()-approvalDeadlineAt)<0) || approvalState != ApprovalState::PendingAdmin || !workflowActive || !usb.configured ||
        webServer.arg("request") != String(pendingInsertion) || int32_t(millis()-approvalDeadlineAt)>=0) {
      webServer.send(409,"text/plain","No matching current pending insertion"); return;
    }
    if (webServer.arg("action") == "deny") {
      disableLimiter("Admin denied current insertion"); setApprovalState(ApprovalState::Denied,"Admin denied; output OFF");
    } else if (webServer.arg("action") == "approve") {
      approveCurrentUsb(true);
    } else { webServer.send(400,"text/plain","Unknown decision"); return; }
    webServer.send(webServer.arg("action")=="approve" && !pcRouteActive?409:200,"text/plain",String(approvalStateName())+": "+approvalReason);
  });
  webServer.on("/revoke",HTTP_POST,[] {
    if (!requireAdmin()) return;
    if (pcRouteActive && webServer.arg("ejected") != "yes") { webServer.send(409,"text/plain","Confirm Windows safe eject first"); return; }
    disableLimiter("Admin normal revoke after safe eject confirmation");
    webServer.send(200,"text/plain","OFF; approval cleared");
  });
}

String webEventsText() {
  String result;
  for (uint8_t offset = 0; offset < webEventUsed; ++offset) {
    const int index = int(webEventNext) - 1 - offset < 0 ? int(webEventNext) - 1 - offset + WEB_EVENT_COUNT : int(webEventNext) - 1 - offset;
    result += webEvents[index];
    result += '\n';
  }
  return result;
}

String webTelemetryJson() {
  String json = "{\"ina\":{\"valid\":" + String(latestInaSample.valid ? "true" : "false") +
                ",\"voltage\":" + (latestInaSample.valid ? String(latestInaSample.busVolts, 4) : "null") +
                ",\"current\":" + (latestInaSample.valid ? String(latestInaSample.currentMilliamps, 4) : "null") +
                ",\"sampleAt\":" + String(latestInaSampleAt) + "},\"light\":{\"ready\":" + String(vemlReady ? "true" : "false") +
                ",\"valid\":" + String(vemlSampleValid ? "true" : "false") + ",\"lux\":" + (vemlSampleValid ? String(latestLux, 3) : "null") +
                ",\"als\":" + (vemlSampleValid ? String(latestAls) : "null") + ",\"white\":" + (vemlSampleValid ? String(latestWhite) : "null") + "},\"history\":[";
  for (uint8_t i = 0; i < inaHistoryUsed; ++i) {
    const uint8_t index = (inaHistoryNext + INA_HISTORY_SIZE - inaHistoryUsed + i) % INA_HISTORY_SIZE;
    const auto &point = inaHistory[index];
    if (i) json += ',';
    json += "{\"t\":" + String(point.at) + ",\"v\":" + String(point.volts, 4) + ",\"i\":" + String(point.milliamps, 4) + '}';
  }
  return json + "]}";
}

#include "product_web.h"
void beginWebInterface() {
  registerApprovalWeb();
  registerProductWeb();
  ManualSpeaker::routes(webServer,requireAdmin);
  auto page=[] {
    File f=LittleFS.open("/dashboard.html","r");
    if(!f) { webServer.send(503,"text/plain","Dashboard missing: upload power_path_safe LittleFS image. Serial safety remains active.");return; }
    webServer.streamFile(f,"text/html"); f.close();
  };
  webServer.on("/",HTTP_GET,page);
  webServer.on("/employee",HTTP_GET,page);
  webServer.on("/admin",HTTP_GET,page);
  webServer.on("/devices",HTTP_GET,page);
  webServer.on("/settings",HTTP_GET,page);
  webServer.on("/dashboard.css",HTTP_GET,[]{File f=LittleFS.open("/dashboard.css","r");if(f)webServer.streamFile(f,"text/css");else webServer.send(404);});
  webServer.on("/dashboard-dark.css",HTTP_GET,[]{File f=LittleFS.open("/dashboard-dark.css","r");if(f)webServer.streamFile(f,"text/css");else webServer.send(404);});
  webServer.on("/dashboard.js",HTTP_GET,[]{File f=LittleFS.open("/dashboard.js","r");if(f)webServer.streamFile(f,"application/javascript");else webServer.send(404);});
  webServer.on("/status",HTTP_GET,[]{webServer.send(200,"text/plain",webStatusText());});
  webServer.on("/events",HTTP_GET,[]{webServer.send(200,"text/plain",webEventsText());});
  webServer.on("/telemetry",HTTP_GET,[]{webServer.send(200,"application/json",webTelemetryJson());});
  webServer.on("/cmd",HTTP_POST,[]{
    if(!requireAdmin())return;
    if(webServer.arg("c")=="tft_redraw"){requestTftRecovery();webServer.send(200,"text/plain","Recovery queued until OFF");return;}
    webServer.send(403,"text/plain","Use inspection and insertion-bound approval controls");
  });
  WiFi.mode(WIFI_AP);
  const bool started=WiFi.softAP(AP_SSID,AP_PASSWORD);
  Serial.printf("[WiFi AP] %s | SSID=%s | page=http://%s/\n",started?"STARTED":"FAILED",AP_SSID,WiFi.softAPIP().toString().c_str());
  addWebEvent("Wi-Fi AP %s",started?"started":"FAILED");
  webServer.begin();
}

void printStatus() {
  Serial.printf("[interlock] GPIO2 raw=%s stable=%u inserted=%u queued=%u | tamper=%u cleanup=%u | %s | reason: %s\n",
    digitalRead(INSERTION_PIN)==LOW?"LOW":"HIGH",insertionStable,inserted,insertionScanQueued,
    tamperLatched,maxDisconnectPending,approvalStateName(),approvalReason.c_str());
  uint16_t wiper = 0;
  const bool wiperValid = i2cReady && readMcpRegister(0x0C, "volatile WIPER0 status", wiper);
  const InaSample sample = readIna219();
  const uint8_t cls = usb.deviceClass != 0 ? usb.deviceClass : usb.interfaceClass;
  Serial.printf("[status] EN6=%s OE41=%s PORT=%s FLT7=%s | INA=%s",
                digitalRead(LIMITER_EN_PIN) == LOW ? "LOW" : "HIGH",
                digitalRead(TS3_OE_PIN) == HIGH ? "HIGH" : "LOW",
                maxRouteActive ? "PORT1/MAX" : pcRouteActive ? "PORT2/PC" : "OFF",
                digitalRead(LIMITER_FLT_PIN) == LOW ? "LOW" : "HIGH",
                sample.valid ? "" : "unavailable");
  if (sample.valid) Serial.printf("%.3fV/%.3fmA", sample.busVolts, sample.currentMilliamps);
  if (wiperValid) Serial.printf(" | WIPER0=0x%04X", wiper);
  else Serial.print(" | WIPER0=unavailable");
  Serial.printf(" | MAX=%s rev=0x%02X | USB=%s",
                maxHostReady ? "ready" : maxHostAttempted ? "failed" : "not started", maxRevision,
                usb.configured ? "configured" : usb.attached ? "enumerating" : "none");
  if (usb.descriptorSeen) {
    Serial.printf(" | VID=%04X PID=%04X product=%s class=0x%02X(%s)",
                  usb.vid, usb.pid, usb.product, cls, usbClassName(cls));
  }
  Serial.println();
}

void serviceActiveSafety() {
  if (!limiterRequestedOn || uint32_t(millis() - lastSafetySampleAt) < 250) return;
  lastSafetySampleAt = millis();
  const InaSample sample = readIna219();
  if (!sample.valid) {
    disableLimiter("INA219 sample failure shutdown");
    setApprovalState(ApprovalState::Fault,"INA219 read failed; output OFF");
  } else if (sample.busVolts < INA_MIN_VOLTS || sample.busVolts > INA_MAX_VOLTS) {
    Serial.printf("[Safety @%lu ms] voltage shutdown: INA bus=%.3f V outside 4.25-5.25 V.\n",
                  (unsigned long)millis(), sample.busVolts);
    disableLimiter("INA219 voltage outside allowed range");
    setApprovalState(ApprovalState::Fault,"Measured INA voltage outside 4.25-5.25 V; output OFF");
  }
}

void serviceHeartbeat() {
  if (!maxRouteActive || !limiterRequestedOn || uint32_t(millis() - lastHeartbeatAt) < 10000) return;
  lastHeartbeatAt = millis();
  Serial.printf("[heartbeat] m active | MAX=%s | USB=%s | FLT7=%s\n",
                maxHostReady ? "ready" : "failed", usb.configured ? "configured" : usb.attached ? "enumerating" : "none",
                digitalRead(LIMITER_FLT_PIN) == LOW ? "LOW" : "HIGH");
  Serial.printf("[service] USB max gap=%lu us calls=%lu | TFT max stripe=%lu us | last enum error: %s\n",
    (unsigned long)usbMaxServiceGapUs,(unsigned long)usbServiceCalls,
    (unsigned long)tftMaxStripUs,usbLastFailure.c_str());
}

void serviceUsbHost() {
  if(!maxHostReady)return;
  const uint32_t tick=micros();
  if(usbLastServiceUs) {
    const uint32_t gap=uint32_t(tick-usbLastServiceUs);
    if(gap>usbMaxServiceGapUs)usbMaxServiceGapUs=gap;
  }
  usbLastServiceUs=tick;++usbServiceCalls;
  const uint32_t now=millis();
  if(maxIrqEnabled && (digitalRead(MAX_IRQ_PIN)==LOW || uint32_t(now-lastMaxIrqPollAt)>=2)) {
    lastMaxIrqPollAt=now;tuh_int_handler(MAX_PORT,false);
  }
  tuh_task_ext(0,false);
  if(maxDisconnectPending) {
    bool oldAddress=false;
    for(uint8_t a=1;a<=CFG_TUH_DEVICE_MAX;++a)oldAddress|=tuh_connected(a);
    const bool connected=hcd_port_connect_status(MAX_PORT),events=tuh_task_event_ready();
    if(InsertionPolicy::hostCleanupReady(millis(),maxDisconnectedAt,connected,oldAddress,events)) {
      maxDisconnectPending=false;
      addWebEvent("USB detach cleanup complete after %lu ms; fresh insertion may scan",(unsigned long)(millis()-maxDisconnectedAt));
    } else if(uint32_t(millis()-maxDisconnectedAt)>2000 && insertionScanQueued) {
      insertionScanQueued=false;
      addWebEvent("MAX scan blocked @%lu ms: old host connected=%u address=%u queued=%u; power/data OFF",(unsigned long)millis(),connected,oldAddress,events);
      setApprovalState(ApprovalState::Fault,"Previous USB host session did not detach cleanly; power/data remain OFF");
    }
  }
}

void serviceSerial() {
  unsigned budget = 32;
  while (budget-- && Serial.available()) {
    const char c = char(Serial.read());
    if (c == '\r' || c == '\n') {
      if (discardCommand) Serial.println("[Serial] Command too long; use limit_400ma, m, p, on, off, status, or debug.");
      else if (commandLength) {
        command[commandLength] = '\0';
        dispatchCommand(command, "serial");
      }
      commandLength = 0;
      discardCommand = false;
    } else if (!discardCommand) {
      if (commandLength < sizeof(command) - 1) command[commandLength++] = c;
      else { commandLength = 0; discardCommand = true; }
    }
  }
}
}

extern "C" {
void ztusb_max3421_init_stage(uint8_t stage, uint8_t value) {
  switch (stage) {
    case 2: Serial.printf("[MAX init] Driver REVISION=0x%02X\n", value); break;
    case 3: Serial.println("[MAX oscillator] waiting for OSCOK (100 ms deadline)"); break;
    case 4: Serial.printf("[MAX oscillator] FAILED: timeout USBIRQ=0x%02X\n", value); break;
    case 5: Serial.println("[MAX oscillator] OSCOK observed; host controller started"); break;
    default: break;
  }
}

void tuh_max3421_spi_cs_api(uint8_t, bool active) {
  if (active) {
    // The TinyUSB driver holds this mutex for one complete CS-framed transfer.
    // RFID polling uses the same mutex, so neither device can interleave SPI.
    maxSpiTransferLocked = lockSharedSpi();
    if (!maxSpiTransferLocked) return;
    digitalWrite(RFID_CS_PIN, HIGH);
    digitalWrite(TFT_CS_PIN, HIGH);
    SPI.beginTransaction(SPISettings(MAX_SPI_HZ, MSBFIRST, SPI_MODE0));
    digitalWrite(MAX_CS_PIN, LOW);
  } else {
    if (!maxSpiTransferLocked) return;
    digitalWrite(MAX_CS_PIN, HIGH);
    SPI.endTransaction();
    unlockSharedSpi();
    maxSpiTransferLocked = false;
  }
}

bool tuh_max3421_spi_xfer_api(uint8_t, const uint8_t *tx, uint8_t *rx, size_t count) {
  if(!maxSpiTransferLocked) return false;
  if (tx && rx) SPI.transferBytes(tx, rx, count);
  else if (tx) for (size_t i = 0; i < count; ++i) SPI.transfer(tx[i]);
  else if (rx) for (size_t i = 0; i < count; ++i) rx[i] = SPI.transfer(0);
  else return false;
  return true;
}

void tuh_max3421_int_api(uint8_t, bool enabled) { maxIrqEnabled = enabled; }

void tuh_event_hook_cb(uint8_t port, uint32_t eventid, bool) {
  if (port != MAX_PORT) return;
  if (eventid == HCD_EVENT_DEVICE_ATTACH) {
    retryDetachExpected=false;
    clearUsbState("Device attach event; enumerating");
    usb.attached = true;
    enumFirstDescriptorSeen = false;
    attachEventAt = millis();
    attachDiagnosticPending = true;
  } else if (eventid == HCD_EVENT_DEVICE_REMOVE) {
    handleUsbDetach("Device removed; prior descriptor state cleared");
  }
}

void ztusb_enum_trace(const char *event, uint8_t address, uint32_t a, uint32_t b, uint32_t c) {
  const bool descriptorStage = strstr(event, "DEVICE_DESC") != nullptr;
  if (descriptorStage && !enumFirstDescriptorSeen) {
    enumFirstDescriptorSeen = true;
    Serial.printf("[USB enum] first descriptor/control stage: %s | addr=%u result=0x%lX bytes=%lu state=%lu\n",
                  event, address, (unsigned long)a, (unsigned long)b, (unsigned long)c);
  }
  const bool enumFinishedFailed = !strcmp(event, "ENUM finished: success") && !a;
  const bool transferFailed = !strncmp(event, "ENUM_", 5) && a != XFER_RESULT_SUCCESS;
  const bool setConfigFailed = !strcmp(event, "SET_CONFIGURATION completion result") && a != XFER_RESULT_SUCCESS;
  const bool error = strstr(event, "ERROR") || enumFinishedFailed || transferFailed || setConfigFailed;
  if (error) {
    usbLastFailure=String(event)+" result=0x"+String(a,HEX)+" @"+String(millis())+" ms";
    Serial.printf("[USB enum ERROR] %s | addr=%u result=0x%lX bytes=%lu state=%lu | descriptor=%s\n",
                  event, address, (unsigned long)a, (unsigned long)b, (unsigned long)c,
                  usb.descriptorSeen ? "received" : "not received");
    addWebEvent("USB enum error: %s (0x%lX)", event, (unsigned long)a);
    snprintf(enumFailureEvent, sizeof(enumFailureEvent), "%s", event);
    enumFailureResult = a;
    enumFailureAt = millis();
    enumFailureDiagnosticPending = true;
    // TinyUSB enumerates initially at USB address 0. A failed completion with
    // addr=0 is therefore useful evidence, not a VID/PID or MAX-SPI result.
    if (usb.attached && !usb.descriptorSeen) scheduleOneEnumRetry("descriptor/control failure");
  }
}

void tuh_enum_descriptor_device_cb(uint8_t address, const tusb_desc_device_t *desc) {
  if (!desc || !address || !maxRouteActive || !insertionPresent() || tamperLatched) return;
  usb.attached = true;
  usb.descriptorSeen = true;
  usb.configured = false;
  usb.address = address;
  usb.descriptor = *desc;
  usb.vid = desc->idVendor;
  usb.pid = desc->idProduct;
  usb.deviceClass = desc->bDeviceClass;
  usb.productIndex = desc->iProduct;
  usb.manufacturerIndex = desc->iManufacturer;
  snprintf(usb.product, sizeof(usb.product), "%s", desc->iProduct ? "Unavailable" : "Not provided");
  Serial.printf("[USB descriptor] VID=%04X PID=%04X device-class=0x%02X | enumerating\n",
                usb.vid, usb.pid, usb.deviceClass);
  addWebEvent("USB descriptor: VID=%04X PID=%04X", usb.vid, usb.pid);
}

bool tuh_enum_descriptor_configuration_cb(uint8_t address, uint8_t,
                                            const tusb_desc_configuration_t *config) {
  if(!maxRouteActive || !insertionPresent() || tamperLatched) return false;
  if (!config) {
    Serial.println("[USB enum ERROR] configuration descriptor was null");
    return false;
  }
  const uint8_t *data = reinterpret_cast<const uint8_t *>(config);
  const size_t total = min(size_t(config->wTotalLength), size_t(CFG_TUH_ENUMERATION_BUFSIZE));
  for (size_t offset = 0; offset + 2 <= total;) {
    const uint8_t length = data[offset];
    if (length < 2 || offset + length > total) {
      Serial.printf("[USB enum ERROR] malformed configuration descriptor at offset %u\n", unsigned(offset));
      break;
    }
    if (data[offset + 1] == TUSB_DESC_INTERFACE && length >= 9) {
      const uint8_t cls = data[offset + 5];
      if (address == usb.address && (usb.interfaceClass == 0xFF || cls == 0x08)) usb.interfaceClass = cls;
      Serial.printf("[USB interface] class=0x%02X (%s) subclass=0x%02X protocol=0x%02X\n",
                    cls, usbClassName(cls), data[offset + 6], data[offset + 7]);
    }
    offset += length;
  }
  return true;
}

void requestProductString(uint8_t address);
void productStringDone(tuh_xfer_t *xfer) {
  if (!xfer || xfer->daddr != usb.address || !usb.configured || !maxRouteActive || !insertionPresent()) return;
  const uint8_t *bytes = reinterpret_cast<const uint8_t *>(usb.stringBuffer);
  const bool valid = xfer->result == XFER_RESULT_SUCCESS && xfer->actual_len >= 2 &&
                     bytes[1] == TUSB_DESC_STRING && bytes[0] >= 2 && !(bytes[0] & 1);
  if (usb.stringStage == 0) {
    if (valid && xfer->actual_len >= 4 && bytes[0] >= 4) {
      usb.language = uint16_t(bytes[2]) | (uint16_t(bytes[3]) << 8);
      usb.stringStage = 1;
      requestProductString(xfer->daddr);
    } else Serial.println("[USB product] Unavailable: language descriptor read failed");
    return;
  }
  if (!valid) {
    Serial.printf("[USB product] Unavailable: descriptor transfer error=%u\n", xfer->result);
    return;
  }
  const size_t length = min(size_t(bytes[0]), min(size_t(xfer->actual_len), sizeof(usb.stringBuffer)));
  char *target = usb.stringStage == 2 ? usb.manufacturer : usb.product;
  size_t used = 0;
  for (size_t i = 2; i + 1 < length && used < sizeof(usb.product) - 1; i += 2) {
    const uint16_t ch = uint16_t(bytes[i]) | (uint16_t(bytes[i + 1]) << 8);
    target[used++] = ch >= 32 && ch <= 126 ? char(ch) : '?';
  }
  target[used] = '\0';
  Serial.printf("[USB product] %s\n", usb.product);
  if (usb.stringStage == 1 && usb.manufacturerIndex) {
    usb.stringStage = 2; requestProductString(xfer->daddr);
  }
}

void requestProductString(uint8_t address) {
  if (!usb.productIndex && usb.stringStage == 1) {
    snprintf(usb.product,sizeof(usb.product),"Not provided");
    if (usb.manufacturerIndex) usb.stringStage=2;
    else return;
  }
  memset(usb.stringBuffer, 0, sizeof(usb.stringBuffer));
  const uint8_t index = usb.stringStage == 0 ? 0 : usb.stringStage == 2 ? usb.manufacturerIndex : usb.productIndex;
  const uint16_t language = usb.stringStage == 0 ? 0 : usb.language;
  if (!tuh_descriptor_get_string(address, index, language, usb.stringBuffer,
                                 sizeof(usb.stringBuffer), productStringDone, 0)) {
    Serial.println("[USB product] Unavailable: request was not queued");
  }
}

void tuh_mount_cb(uint8_t address) {
  if (address != usb.address || !maxRouteActive || !insertionPresent() || tamperLatched) return;
  usb.configured = true;
  const uint8_t cls = usb.deviceClass != 0 ? usb.deviceClass : usb.interfaceClass;
  Serial.printf("[USB] CONFIGURED | VID=%04X PID=%04X | product=%s | class=0x%02X (%s) | FLT7=%s\n",
                usb.vid, usb.pid, usb.product, cls, usbClassName(cls),
                digitalRead(LIMITER_FLT_PIN) == LOW ? "LOW" : "HIGH");
  addWebEvent("USB configured: %04X:%04X %s", usb.vid, usb.pid, usb.product);
  requestProductString(address);
  reportIna219();
}

void tuh_umount_cb(uint8_t address) {
  if (address == usb.address) handleUsbDetach("Device unmounted; state cleared");
}

void tuh_msc_mount_cb(uint8_t address) {
  if (address != usb.address || !maxRouteActive || !insertionPresent() || tamperLatched) return;
  usb.mscReady = true;
  const uint32_t blocks = tuh_msc_get_block_count(address, 0);
  const uint32_t blockSize = tuh_msc_get_block_size(address, 0);
  usb.capacityBytes = uint64_t(blocks) * uint64_t(blockSize);
  Serial.printf("[USB MSC] ready | blocks=%lu block-size=%lu | read-only metadata only\n",
                (unsigned long)blocks, (unsigned long)blockSize);
}

void tuh_msc_umount_cb(uint8_t address) {
  if (address == usb.address) {
    usb.mscReady = false;
    Serial.println("[USB MSC] interface removed");
  }
}
} // extern "C"

void setup() {
  // Establish every fail-safe output state before Serial, I2C, or any other work.
  digitalWrite(LIMITER_EN_PIN, LOW);
  pinMode(LIMITER_EN_PIN, OUTPUT);
  digitalWrite(LIMITER_EN_PIN, LOW);

  digitalWrite(TS3_OE_PIN, HIGH);
  pinMode(TS3_OE_PIN, OUTPUT);
  digitalWrite(TS3_OE_PIN, HIGH);

  digitalWrite(TPS_PR1_PIN, LOW);
  pinMode(TPS_PR1_PIN, OUTPUT);
  digitalWrite(TPS_PR1_PIN, LOW);

  digitalWrite(TS3_SELECT_PIN, LOW);
  pinMode(TS3_SELECT_PIN, OUTPUT);
  digitalWrite(TS3_SELECT_PIN, LOW);

  pinMode(LIMITER_FLT_PIN, INPUT);
  pinMode(TPS_ST_PIN, INPUT);

  // GPIO2 is dedicated to the Omron NO contact, COM at common GND.
  pinMode(INSERTION_PIN,INPUT_PULLUP);
  insertionContact=InsertionPolicy::opened(digitalRead(INSERTION_PIN)==LOW,millis());
  attachInterrupt(digitalPinToInterrupt(INSERTION_PIN),insertionRemovalISR,RISING);
  Serial.begin(115200);
  ManualSpeaker::begin();
  accessStoreReady=accessStore.begin("ztusb-demo",false);
  if(accessStoreReady) {
    tamperLatched=accessStore.getBool("tamper",false);
    approvedKeyCount=min(uint8_t(32),accessStore.getUChar("count",0));
    for(uint8_t i=0;i<approvedKeyCount;++i) {
      String name="usb"+String(i);
      approvedKeys[i]=accessStore.getString(name.c_str(),"");
    }
    tamperThreshold=accessStore.getFloat("threshold",150.0f);
    if(!isfinite(tamperThreshold)||tamperThreshold<0||tamperThreshold>100000)tamperThreshold=150.0f;
    tftContent=accessStore.getUChar("tft",0);if(tftContent>2)tftContent=0;
    if(accessStore.isKey("cards-v1")) {
      String records=accessStore.getString("cards-v1","");
      int pos=0;
      while(pos<int(records.length()) && cardCount<24) {
        int end=records.indexOf('\n',pos);if(end<0)end=records.length();
        String row=records.substring(pos,end);int comma=row.indexOf(',');
        if(comma>0) {
          String uid=row.substring(0,comma),role=row.substring(comma+1);
          if(validUid(uid)&&(role=="0"||role=="1"||role=="2")) {
            cards[cardCount].uid=uid;cards[cardCount++].role=role.toInt();
          }
        }
        pos=end+1;
      }
    } else {
      // Explicit preconfigured project cards, never enroll an unknown UID.
      cards[0].uid=EMPLOYEE_CARD;cards[0].role=1;
      cards[1].uid=ADMIN_CARD;cards[1].role=2;cardCount=2;
      if(!saveCards()) {tamperLatched=true;addWebEvent("Default card settings could not be saved; locked");}
    }
  } else {
    tamperLatched=true;
    setApprovalState(ApprovalState::Fault,"Registry unavailable; power remains locked");
  }
  if(tamperLatched) setApprovalState(ApprovalState::Fault,"Tamper lock retained; fresh safe lux and admin card required");
  // AP/server startup is independent of MAX initialization and USB attachment.
  // There is intentionally no wait for Serial or an upstream router.
  beginWebInterface();
  i2cReady = Wire.begin(SDA_PIN, SCL_PIN, 100000);
  if (i2cReady) {
    Wire.setTimeOut(25);
    inaReady = ina219.begin(&Wire);
    if (inaReady) {
      ina219.setCalibration_32V_2A();
    }
    initializeVeml7700();
  }
  statusRing.begin();
  statusRing.setBrightness(10);
  statusRing.clear();
  statusRing.show();
  ringReady = true;
  attachInterrupt(digitalPinToInterrupt(LIMITER_FLT_PIN), limiterFaultISR, FALLING);
  digitalWrite(RFID_CS_PIN, HIGH);
  pinMode(RFID_CS_PIN, OUTPUT);
  digitalWrite(TFT_CS_PIN, HIGH);
  pinMode(TFT_CS_PIN, OUTPUT);
  sharedSpiMutex = xSemaphoreCreateMutex();
  if (!sharedSpiMutex) {
    Serial.println("[SPI] Shared mutex FAILED; MAX/RFID SPI communication is disabled.");
    addWebEvent("SPI mutex allocation failed");
  }
  testMaxRevisionOnly();
  initializeRfid();
  initializeTft();
  uint8_t mcpProbe = 255;
  if (i2cReady) {
    Wire.beginTransmission(MCP4561_ADDRESS);
    mcpProbe = Wire.endTransmission(true);
  }
  Serial.printf("[boot] SAFE EN6=LOW OE41=HIGH PR1_21=LOW S40=LOW | I2C=%s MCP=%s INA=%s | MAX REV=0x%02X SPI-only | RFID=%s | commands: limit_400ma m p on off status debug\n",
                i2cReady ? "OK" : "FAIL", mcpProbe == 0 ? "ACK" : "NO-ACK", inaReady ? "OK" : "FAIL", maxRevision,
                rfidReady ? "READY" : "ERROR");
  lastReportAt = millis();
}

void loop() {
  serviceInsertion();
  serviceUsbHost();
  webServer.handleClient();
  serviceSerial();
  if (limiterRequestedOn && limiterFaultSeen) {
    disableLimiter("FLT7 LOW observed; ISR already forced EN6 LOW");
    setApprovalState(ApprovalState::Fault,"FLT asserted; physical data and power OFF");
  }
  serviceActiveSafety();
  serviceInsertion();
  if (limiterRequestedOn && limiterAutoTimeout && uint32_t(millis() - limiterEnabledAt) >= EN_WINDOW_MS) {
    disableLimiter("30-second deadline reached");
  }
  serviceUsbHost();
  serviceAttachDiagnostic();
  serviceEnumFailureDiagnostic();
  serviceEnumRetry();
  serviceVeml7700();
  serviceInsertion();
  serviceApproval();
  recordInaHistory();
  pollRfid();
  serviceUsbHost();
  serviceTft();
  serviceUsbHost();
  serviceRing();
  ManualSpeaker::service();
  serviceHeartbeat();
  if (debugEnabled && uint32_t(millis() - lastReportAt) >= REPORT_MS) {
    lastReportAt = millis();
    report();
  }
}
