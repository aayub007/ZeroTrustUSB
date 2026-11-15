// ZeroTrustUSB: developed with ChatGPT assistance.
// Combines the existing TPS2116, Current-Limit and INA219 test initialization.
// MCP4561 is probed with address-only transactions: NO pot/EEPROM writes.
#include "arduino/ports/esp32/tusb_config_esp32.h"
#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_INA219.h>
#include <Adafruit_VEML7700.h>
#include <SPI.h>
#include <MFRC522.h>
#include <Adafruit_HX8357.h>
#include <freertos/semphr.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/queue.h>
#include <stdarg.h>
#include <ctype.h>
#include <math.h>
#include <string.h>
#include "voltage_window.h"
#ifdef ZT_IOT_DASHBOARD
#include <WiFi.h>
#include <WebServer.h>
#include <Preferences.h>
#include <Adafruit_NeoPixel.h>
#include <esp_system.h>
#include "secrets.h"
#include "iot_page.h"
#include <esp_timer.h>
#include <driver/ledc.h>
#include <soc/ledc_struct.h>
#endif

// Driver hooks are inserted only for this environment at SPI transaction boundaries.
// All three CS lines are inactive before another owner begins; delays happen unlocked.
static SemaphoreHandle_t sharedSpiMutex = nullptr;
extern "C" void power_chain_spi_lock() {
  xSemaphoreTake(sharedSpiMutex, portMAX_DELAY);
  digitalWrite(8, HIGH); digitalWrite(10, HIGH); digitalWrite(12, HIGH);
}
extern "C" void power_chain_spi_unlock() { xSemaphoreGive(sharedSpiMutex); }

// TinyUSB callbacks and USB worker use the same transaction hooks.
#include "usb_host.h"

namespace {
#ifdef ZT_IOT_DASHBOARD
void dashboardCard(const char *uid);
void dashboardBegin();
void dashboardTick();
uint8_t dashboardDisplayMode=0; // 0=live, 1=message, 2=blank (not backlight power)
char dashboardDisplayMessage[79]={};
bool dashboardOutputFault=false;
uint32_t dashboardPowerFaultAt=0;
char dashboardOutputReason[96]={};
#endif
constexpr uint8_t EN = 6, FLT = 7, PR1 = 21, ST = 47;
constexpr uint8_t SDA_PIN = 4, SCL_PIN = 5, MCP_ADDRESS = 0x2F, INA_ADDRESS = 0x40;
constexpr uint32_t REPORT_MS = 1000, RETRY_MS = 2000;
Adafruit_INA219 ina219(INA_ADDRESS);
constexpr uint8_t LIGHT_ADDRESS = VEML7700_I2CADDR_DEFAULT;
constexpr uint32_t LIGHT_SETTLE_MS = 200;
Adafruit_VEML7700 lightSensor;
bool lightDriverReady = false, lightReady = false;
uint32_t lightConfiguredAt = 0;
bool i2cReady = false, mcpAck = false, inaReady = false;
bool requestedOn = false, reporting = false;
uint32_t probedAt = 0, reportedAt = 0;
char command[20] = {};
size_t commandLength = 0;
bool discardCommand = false;
constexpr uint8_t ROUTE_OE = 41, ROUTE_SELECT = 40;
constexpr uint32_t ROUTE_SETTLE_US = 10;
// Diagnostic 5V +/-5% policy at board INPUT, not the bare chip VCC rating,
// certification, measured calibration, or a new limiter shutdown threshold.
constexpr float ROUTE_MIN_V = 4.75f, ROUTE_MAX_V = 5.25f;
static_assert(ROUTE_MIN_V*1000==VoltagePolicy::MIN_MV && ROUTE_MAX_V*1000==VoltagePolicy::MAX_MV,"Gate/display limits must stay identical");
enum class Route { Off, Host, Pc };
Route requestedRoute = Route::Off;
// Explicit GPIO-only route test; switch USB-C/data pins remain disconnected.
constexpr bool VOLTAGE_DIAGNOSTIC_ONLY=false;
bool everQualified=false, routeFaultLatched=false;
const char *lastRouteFault="none";
const char *testMode() {
#ifdef ZT_IOT_DASHBOARD
  return "DASHBOARD / USB UNAVAILABLE";
#else
  return VOLTAGE_DIAGNOSTIC_ONLY ? "DIAGNOSTIC" : "MANUAL GPIO";
#endif
}
constexpr uint16_t INA_AVERAGED_CONFIG=0x3E1F; // Bus 16x, shunt 12-bit single, continuous.
constexpr uint32_t INA_SETTLE_MS=20; // 8.51ms bus + 0.532ms shunt nominal; allow startup margin.
VoltagePolicy::Window voltage;
struct InaSample {
  bool valid=false;
  uint32_t at=0;
  uint16_t busRaw=0,shuntRaw=0,currentRaw=0,powerRaw=0;
  float bus=0,shunt=0,current=0,power=0;
} inaSample;
bool voltageLogging=true;
uint32_t voltagePollAt=0,inaConfiguredAt=0;
void serviceVoltage();
void printVoltageStatus();

const char *routeName(Route route) {
  return route == Route::Host ? "HOST/PORT1" : route == Route::Pc ? "PC/PORT2" : "OFF";
}
void routeOff() {
  // No I2C/SPI/Serial wait on the way to disabled OE.
  digitalWrite(ROUTE_OE, HIGH);
  requestedRoute = Route::Off;
}
void rememberRouteFault(const char *reason) {
  if(requestedRoute!=Route::Off) { routeFaultLatched=true; lastRouteFault=reason; }
}
const char *qualificationPhase() {
  if(!requestedOn) return "POWER OFF";
  if(routeFaultLatched) return "ROUTE FAULT / MANUAL RETRY";
  if(requestedRoute!=Route::Off) return "ACTIVE ROUTE MONITOR";
  if(voltage.qualified(millis()) && inaReady && inaSample.valid) return "QUALIFIED / ROUTE OFF";
  return everQualified ? "REQUALIFY / ROUTE OFF" : "STARTUP QUALIFICATION";
}
void printRouteStatus();
void requestRoute(Route route);
void serviceRoute();

// RFID and TFT workers share transaction-level SPI locking; waits never run on the power loop.
constexpr uint8_t RFID_CS = 8, RFID_RST = 9;
constexpr uint32_t RFID_POLL_MS = 50, RFID_RETRY_MS = 2000;
MFRC522 reader(RFID_CS, RFID_RST);
struct RfidEvent {
  uint32_t at = 0, generation = 0;
  bool card = false;
  char message[180] = {};
  char uid[32] = {}, type[64] = {};
};
QueueHandle_t rfidEvents = nullptr;
TaskHandle_t rfidTaskHandle = nullptr;
portMUX_TYPE rfidLock = portMUX_INITIALIZER_UNLOCKED;
bool rfidPollingRequested = true, rfidVersionRequested = false, rfidRetryRequested = false;
bool rfidResponding = false, rfidVersionObserved = false;
uint8_t rfidLastVersion = 0;
uint32_t rfidGeneration = 0, rfidVersionAt = 0, rfidDropped = 0;


// Main-loop snapshots are copied to a length-one queue, never shared as Strings.
// No I2C or Serial work takes the SPI mutex. Reporting keeps its existing semantics.
struct Screen {
  char lines[12][40] = {};
};
QueueHandle_t screenQueue = nullptr;
TaskHandle_t screenTask = nullptr;
bool inaSampleValid = false, lightSampleValid = false;
float screenBus = 0, screenCurrent = 0, screenLux = 0;
uint32_t inaSampleAt = 0, lightSampleAt = 0, lastCardAt = 0;
char lastUid[32] = "none", lastType[64] = "none";
portMUX_TYPE redrawLock = portMUX_INITIALIZER_UNLOCKED;
bool redrawRequested = false;
Adafruit_HX8357 tft(&SPI, 10, 11, -1, HX8357D);

void publishScreen() {
  if (!screenQueue) return;
  Screen view;
  snprintf(view.lines[0], 40, "ZeroTrustUSB");
  snprintf(view.lines[1], 40, "Load+switch power request: %s", requestedOn ? "ON" : "OFF");
  if (!inaReady || !inaSampleValid) snprintf(view.lines[2], 40, "INA219: SENSOR ERROR / no sample");
  else if(!voltage.fresh(millis())) snprintf(view.lines[2],40,"INA219: STALE (no gate approval)");
  else snprintf(view.lines[2],40,"V %.3f avg %.3f I %.2f mA",inaSample.bus,
    voltage.sum/(1000.0f*voltage.count),inaSample.current);
  if (!lightReady) snprintf(view.lines[3], 40, "VEML7700: SENSOR ERROR");
  else if (!lightSampleValid) snprintf(view.lines[3], 40, "Light: waiting / invalid sample");
  else snprintf(view.lines[3], 40, "Light %.2f lux %s", screenLux,
                uint32_t(millis()-lightSampleAt)>3000 ? "STALE" : "");
  portENTER_CRITICAL(&rfidLock);
  const bool responds = rfidResponding, observed = rfidVersionObserved;
  portEXIT_CRITICAL(&rfidLock);
  snprintf(view.lines[4], 40, "RFID: %s", !rfidTaskHandle ? "WORKER ERROR" : !observed ? "initializing" : responds ? "SPI responding" : "SENSOR ERROR");
  snprintf(view.lines[5], 40, "Historical UID: %s", lastUid);
  // UID line may need all 29 UID characters: label is on the preceding row below.
  if (lastCardAt) snprintf(view.lines[5], 40, "Last UID @%lu ms (history)", (unsigned long)lastCardAt);
  snprintf(view.lines[6], 40, "%s", lastUid);
  snprintf(view.lines[7], 40, "Type: %.32s", lastType);
#ifdef ZT_IOT_DASHBOARD
  snprintf(view.lines[8],40,"USB inspection unavailable");
  snprintf(view.lines[9],40,"Module damaged; replacement pending");
#else
  PowerUsb::copyScreen(view.lines[8],view.lines[9]);
#endif
  snprintf(view.lines[10],40,"%s O=%c S=%c %s",routeName(requestedRoute),
    digitalRead(ROUTE_OE)==HIGH?'H':'L',digitalRead(ROUTE_SELECT)==HIGH?'H':'L',
    !requestedOn?"PWR OFF":requestedRoute!=Route::Off?"GPIO ACTIVE":voltage.qualified(millis())?"READY":"QUALIFY");
  snprintf(view.lines[11],40,"INA=1k+switch; OFF != MAX power off");
#ifdef ZT_IOT_DASHBOARD
  if(dashboardDisplayMode) {
    memset(&view,0,sizeof(view));
    if(dashboardDisplayMode==1) {
      snprintf(view.lines[0],40,"ZeroTrustUSB / Custom message");
      snprintf(view.lines[2],40,"%.39s",dashboardDisplayMessage);
      if(strlen(dashboardDisplayMessage)>39) snprintf(view.lines[3],40,"%.39s",dashboardDisplayMessage+39);
      snprintf(view.lines[9],40,"Message only; no USB access decision");
      snprintf(view.lines[10],40,"USB inspection unavailable");
      snprintf(view.lines[11],40,"Damaged module; replacement pending");
    }
  }
#endif
  xQueueOverwrite(screenQueue, &view);
}

void displayWorker(void *) {
  // initSPI's default begin() is suppressed by the scoped build hook.
  // Official HX8357 begin sends each command as a guarded transaction, then
  // waits for reset/sleep-out with CS HIGH and the mutex released.
  tft.begin(4000000);
  tft.setRotation(3); // Landscape flipped 180 degrees to face the user.
  tft.setTextWrap(false); tft.setTextSize(2);
  Serial.println("[TFT] HX8357D init commands sent; CS10 DC11 RST=-1, rotation3, 4MHz. Physical operation NOT verified.");
  Screen previous;
  bool full = true;
  for (;;) {
    Screen next;
    if (xQueueReceive(screenQueue, &next, pdMS_TO_TICKS(250)) != pdTRUE) continue;
    portENTER_CRITICAL(&redrawLock);
    full |= redrawRequested; redrawRequested = false;
    portEXIT_CRITICAL(&redrawLock);
    if (full) {
      // Bounded bands instead of one ~0.6-second full-screen transaction.
      for (int y=0; y<320; y+=2) {
        tft.fillRect(0,y,480,2,HX8357_BLACK);
        vTaskDelay(1);
      }
    }
    for (unsigned row=0; row<12; ++row) {
      if (!full && strcmp(next.lines[row], previous.lines[row])==0) continue;
      const int y = 6 + row*26;
      // Fixed-size background glyphs overwrite old text; no full-row erase.
      char padded[40]; memset(padded, ' ', 39); padded[39]='\0';
      memcpy(padded, next.lines[row], strlen(next.lines[row]));
      tft.setCursor(6,y);
      tft.setTextColor(row==0 ? HX8357_CYAN : HX8357_WHITE,HX8357_BLACK);
      // Yield between four-character bursts, so USB priority 2 gets bus time.
      for(unsigned col=0; col<39; ++col) {
        tft.write(uint8_t(padded[col]));
        if((col&3)==3) vTaskDelay(1);
      }
      vTaskDelay(1);
    }
    previous=next; full=false;
    vTaskDelay(pdMS_TO_TICKS(250));
  }
}

void initializeSharedDisplay() {
  digitalWrite(8,HIGH); pinMode(8,OUTPUT);
  digitalWrite(10,HIGH); pinMode(10,OUTPUT);
  digitalWrite(12,HIGH); pinMode(12,OUTPUT);
  sharedSpiMutex=xSemaphoreCreateMutex();
  if (!sharedSpiMutex) { Serial.println("[SPI] Mutex FAILED; RFID/TFT disabled; Serial off remains available"); return; }
  SPI.begin(17,18,16,8); // Only bus initialization, before either worker starts.
  screenQueue=xQueueCreate(1,sizeof(Screen));
  if (!screenQueue || xTaskCreatePinnedToCore(displayWorker,"power_chain_tft",6144,nullptr,1,&screenTask,0)!=pdPASS) {
    screenTask=nullptr;
    if(screenQueue) { vQueueDelete(screenQueue); screenQueue=nullptr; }
    Serial.println("[TFT] Worker/queue FAILED; Serial power controls and RFID remain available");
  }
}

void queueRfidEvent(bool card, uint32_t generation, const char *format, ...) {
  RfidEvent event;
  event.at = millis(); event.card = card; event.generation = generation;
  va_list arguments;
  va_start(arguments, format);
  vsnprintf(event.message, sizeof(event.message), format, arguments);
  va_end(arguments);
  if (card) {
    // Capture structured historical fields from this same completed read.
    size_t used = 0;
    for (uint8_t i = 0; i < reader.uid.size; ++i)
      used += snprintf(event.uid + used, sizeof(event.uid) - used, i ? ":%02X" : "%02X", reader.uid.uidByte[i]);
    snprintf(event.type, sizeof(event.type), "%s", String(reader.PICC_GetTypeName(reader.PICC_GetType(reader.uid.sak))).c_str());
  }
  if (xQueueSend(rfidEvents, &event, 0) != pdTRUE) {
    portENTER_CRITICAL(&rfidLock); ++rfidDropped; portEXIT_CRITICAL(&rfidLock);
  }
}

bool readRfidVersion(bool announce) {
  const uint8_t value = reader.PCD_ReadRegister(MFRC522::VersionReg);
  const bool responds = value != 0x00 && value != 0xFF;
  portENTER_CRITICAL(&rfidLock);
  const bool changed = !rfidVersionObserved || value != rfidLastVersion;
  rfidLastVersion = value; rfidVersionAt = millis();
  rfidVersionObserved = true; rfidResponding = responds;
  portEXIT_CRITICAL(&rfidLock);
  if (announce || changed) {
    const char *description = !responds ? "communication/power problem; UID polling unavailable" :
        value == 0xB2 ? "unknown 0xB2; previously working reader, accepted for polling" :
        value == 0x90 ? "MFRC522 v0.0 reported" : value == 0x91 ? "MFRC522 v1.0 reported" :
        value == 0x92 ? "MFRC522 v2.0 reported" : "unknown/clone version; accepted for polling, not declared defective";
    queueRfidEvent(false, 0, "VersionReg=0x%02X | %s; version alone does not verify card operation", value, description);
  }
  return responds;
}

bool initializeRfidReader() {
  // Identical reader reset/init and settling to the working individual test.
  reader.PCD_Init();
  vTaskDelay(pdMS_TO_TICKS(4));
  return readRfidVersion(true);
}

void rfidWorker(void *) {
  bool responds = initializeRfidReader();
  uint32_t retryAt = millis(), versionAt = millis(), pollAt = millis(), errorAt = millis() - 1000;
  for (;;) {
    portENTER_CRITICAL(&rfidLock);
    const bool enabled = rfidPollingRequested;
    const bool versionRequest = rfidVersionRequested, retryRequest = rfidRetryRequested;
    const uint32_t generation = rfidGeneration;
    rfidVersionRequested = rfidRetryRequested = false;
    portEXIT_CRITICAL(&rfidLock);
    if (enabled && !responds && (retryRequest || uint32_t(millis() - retryAt) >= RFID_RETRY_MS)) {
      responds = initializeRfidReader();
      retryAt = versionAt = millis();
    } else if (versionRequest || (enabled && uint32_t(millis() - versionAt) >= RFID_RETRY_MS)) {
      responds = readRfidVersion(versionRequest);
      versionAt = millis();
    }
    if (enabled && responds && uint32_t(millis() - pollAt) >= RFID_POLL_MS) {
      pollAt = millis();
      // REQA ignores HALTed cards: do not issue WakeupA or reset healthy readers
      // on each scan. A card must leave the field and be presented again.
      if (reader.PICC_IsNewCardPresent()) {
        reader.uid.size = 0;
        memset(reader.uid.uidByte, 0, sizeof(reader.uid.uidByte));
        if (reader.PICC_ReadCardSerial()) {
          char uid[32] = {};
          size_t used = 0;
          const bool validSize = reader.uid.size == 4 || reader.uid.size == 7 || reader.uid.size == 10;
          if (validSize) {
            for (uint8_t i = 0; i < reader.uid.size; ++i)
              used += snprintf(uid + used, sizeof(uid) - used, i ? ":%02X" : "%02X", reader.uid.uidByte[i]);
          }
          const auto type = reader.PICC_GetType(reader.uid.sak);
          const String typeName(reader.PICC_GetTypeName(type));
          // Clean up even if stop/start invalidated the result during a read.
          const auto halted = reader.PICC_HaltA();
          reader.PCD_StopCrypto1();
          portENTER_CRITICAL(&rfidLock);
          const bool current = rfidPollingRequested && generation == rfidGeneration;
          portEXIT_CRITICAL(&rfidLock);
          if (current && validSize)
            queueRfidEvent(true, generation, "UID=%s | type=%s | SAK=0x%02X | remove and re-present to read again; observation ONLY",
                           uid, typeName.c_str(), reader.uid.sak);
          else if (!validSize)
            queueRfidEvent(false, 0, "UID read INVALID: unexpected size=%u; no UID reported", reader.uid.size);
          if (halted != MFRC522::STATUS_OK)
            queueRfidEvent(false, 0, "Halt warning: %s; remove card before retrying", String(reader.GetStatusCodeName(halted)).c_str());
        } else {
          reader.PCD_StopCrypto1();
          if (uint32_t(millis() - errorAt) >= 1000) {
            errorAt = millis();
            queueRfidEvent(false, 0, "Card responded but UID selection/read FAILED; no stale UID printed; remove/retry one card");
          }
        }
      }
    }
    vTaskDelay(pdMS_TO_TICKS(5));
  }
}

void printRfidStatus() {
  portENTER_CRITICAL(&rfidLock);
  const bool requested = rfidPollingRequested, responding = rfidResponding, observed = rfidVersionObserved;
  const uint8_t version = rfidLastVersion;
  const uint32_t at = rfidVersionAt, dropped = rfidDropped;
  portEXIT_CRITICAL(&rfidLock);
  Serial.printf("[RFID] worker=%s | polling requested=%s | last version=%s0x%02X @%lu ms | last probe=%s | dropped log events=%lu\n",
                rfidTaskHandle ? "RUNNING" : "UNAVAILABLE", requested ? "ON" : "OFF", observed ? "" : "NOT YET READ / ",
                version, (unsigned long)at, observed ? responding ? "SPI response" : "ERROR" : "PENDING", (unsigned long)dropped);
  Serial.println("RFID is observation only; a historical version is not a current card/authorization result.");
}

void initializeRfid() {
  digitalWrite(RFID_CS, HIGH); pinMode(RFID_CS, OUTPUT);
  if (!sharedSpiMutex) { Serial.println("[RFID] Shared SPI unavailable"); return; }
  Serial.printf("[RFID] MOSI16 SCK17 MISO18 CS8 RST9 IRQ unused | SPI=%lu Hz MODE0 | polling requested at startup\n",
                (unsigned long)MFRC522_SPICLOCK);
  rfidEvents = xQueueCreate(12, sizeof(RfidEvent));
  if (!rfidEvents) { Serial.println("[RFID] Event queue allocation FAILED; RFID disabled; power-chain controls unchanged"); return; }
  if (xTaskCreatePinnedToCore(rfidWorker, "power_chain_rfid", 6144, nullptr, 1, &rfidTaskHandle, 0) != pdPASS) {
    rfidTaskHandle = nullptr;
    vQueueDelete(rfidEvents); rfidEvents = nullptr;
    Serial.println("[RFID] Worker creation FAILED; RFID disabled; power-chain controls unchanged");
  }
}

void requestRfid(bool enabled) {
  if (!rfidTaskHandle) { Serial.println("[RFID] Worker unavailable; reset to retry; output request unchanged"); return; }
  portENTER_CRITICAL(&rfidLock);
  rfidPollingRequested = enabled;
  ++rfidGeneration; // Invalidate in-flight/queued card reads from the old session.
  if (enabled) { rfidVersionRequested = true; rfidRetryRequested = !rfidResponding; }
  portEXIT_CRITICAL(&rfidLock);
  Serial.println(enabled ? "[RFID] Polling START requested; remove/re-present a previously read card"
                         : "[RFID] Polling STOP requested; pending card results discarded; output request unchanged");
}

void serviceRfidEvents() {
  // Bounded output, AFTER Serial command parsing. Worker never blocks waiting
  // for a Serial write or log queue space; no RFID waits in this power loop.
  RfidEvent event;
  if (!rfidEvents || xQueueReceive(rfidEvents, &event, 0) != pdTRUE) return;
  if (event.card) {
    portENTER_CRITICAL(&rfidLock);
    const bool current = rfidPollingRequested && event.generation == rfidGeneration;
    portEXIT_CRITICAL(&rfidLock);
    if (!current || uint32_t(millis() - event.at) > 1500) return;
    snprintf(lastUid,sizeof(lastUid),"%s",event.uid);
    snprintf(lastType,sizeof(lastType),"%s",event.type);
    lastCardAt=event.at;
#ifdef ZT_IOT_DASHBOARD
    dashboardCard(event.uid);
#endif
  }
  Serial.printf("[RFID event @%lu ms] %s\n", (unsigned long)event.at, event.message);
}

const char *level(int value) { return value == HIGH ? "HIGH" : "LOW"; }
const char *i2cError(uint8_t error) {
  switch (error) {
    case 0: return "ACK";
    case 1: return "buffer/length error";
    case 2: return "address NACK";
    case 3: return "data NACK";
    case 5: return "timeout";
    default: return "bus error";
  }
}

void disableOutput(const char *reason,bool fault=true) {
  // Available regardless of I2C state; never wait for a sensor to disable.
  if(fault) rememberRouteFault(reason);
  routeOff(); // OE HIGH must precede EN LOW for manual AND fault stops.
  const int oeBeforeEn=digitalRead(ROUTE_OE);
  digitalWrite(EN, LOW);
  const int enAfter=digitalRead(EN);
#ifdef ZT_IOT_DASHBOARD
  dashboardOutputFault=fault;
  if(fault)dashboardPowerFaultAt=millis();
  snprintf(dashboardOutputReason,sizeof(dashboardOutputReason),"%s",fault?reason:"");
#endif
  requestedOn = false;
  everQualified=false;
  voltage.reset(); inaSample.valid=false; inaSampleValid=false;
  Serial.printf("[output] OFF requested: %s | EN6=%s (GPIO readback, not physical isolation proof)\n", reason, level(digitalRead(EN)));
  Serial.printf("[output sequence] OE41_before_EN_LOW=%s | OE41_after=%s EN6_after=%s | GPIO readbacks, not measured isolation\n",
    level(oeBeforeEn),level(digitalRead(ROUTE_OE)),level(enAfter));
  Serial.println("[route] OFF requested before EN LOW; no automatic route recovery; direct MAX USB power unaffected");
}

bool beginI2c() {
  if (!i2cReady) {
    i2cReady = Wire.begin(SDA_PIN, SCL_PIN, 100000);
    if (i2cReady) Wire.setTimeOut(25);
    else Serial.println("[I2C] Initialization FAILED; output remains disabled");
  }
  return i2cReady;
}

uint8_t probe(uint8_t address) {
  Wire.beginTransmission(address);
  // In particular, 0x2F receives no register pointer, command or payload.
  return Wire.endTransmission();
}

// Same checked little-endian register reads as the successful individual test.
// Adafruit's raw/lux getters do not expose I2C transaction failure.
bool readLightRegister(uint8_t reg, uint16_t &value) {
  Wire.beginTransmission(LIGHT_ADDRESS);
  Wire.write(reg);
  const uint8_t result = Wire.endTransmission(false);
  if (result) {
    Serial.printf("[VEML7700] Register 0x%02X selection ERROR %u (%s)\n", reg, result, i2cError(result));
    return false;
  }
  const size_t count = Wire.requestFrom(uint16_t(LIGHT_ADDRESS), size_t(2), true);
  if (count != 2) {
    Serial.printf("[VEML7700] Register 0x%02X READ ERROR: %u/2 bytes\n", reg, unsigned(count));
    while (Wire.available()) Wire.read();
    return false;
  }
  value = uint8_t(Wire.read());
  value |= uint16_t(Wire.read()) << 8;
  return true;
}

bool validLightConfig() {
  uint16_t config = 0, powerSave = 0;
  if (!readLightRegister(VEML7700_ALS_CONFIG, config) ||
      !readLightRegister(VEML7700_ALS_POWER_SAVE, powerSave)) return false;
  // 1x, 100ms, sensor enabled, interrupts/power saving off.
  if ((config & 0x1BC3) || (powerSave & 1)) {
    Serial.printf("[VEML7700] Settings mismatch ALS=0x%04X PSM=0x%04X\n", config, powerSave);
    return false;
  }
  return true;
}

bool initializeLight() {
  lightReady = false;
  if (!lightDriverReady) lightDriverReady = lightSensor.begin(&Wire);
  if (!lightDriverReady) {
    Serial.println("[VEML7700] Initialization FAILED after address ACK; retry in 2s");
    return false;
  }
  lightSensor.setGain(VEML7700_GAIN_1);
  lightSensor.setIntegrationTime(VEML7700_IT_100MS, false);
  lightSensor.interruptEnable(false);
  lightSensor.powerSaveEnable(false);
  lightSensor.enable(true);
  Wire.setClock(100000);
  if (!validLightConfig()) {
    Serial.println("[VEML7700] Initialization FAILED: settings readback; retry in 2s");
    return false;
  }
  lightConfiguredAt = millis();
  lightReady = true;
  Serial.println("[VEML7700] Initialization SUCCESS | gain=1x | integration=100ms | first sample after 200ms settling");
  return true;
}

void refreshLight(bool announce) {
  // Separate observational sensor: never call enable/disableOutput here.
  if (!i2cReady) {
    lightReady = false;
    if (announce) Serial.println("[VEML7700] SENSOR ERROR: shared I2C unavailable");
    return;
  }
  const bool wasReady = lightReady;
  const uint8_t result = probe(LIGHT_ADDRESS);
  if (result) lightReady = false;
  else if (!lightReady) initializeLight();
  if (announce || wasReady != lightReady || !lightReady)
    Serial.printf("[I2C] VEML7700 expected 0x10: %s (%u) | initialized=%s | ACK alone is NOT device identification\n",
                  i2cError(result), result, lightReady ? "YES" : "NO");
}

void printLightSample() {
  lightSampleValid=false;
  if (!lightReady) {
    Serial.println("[VEML7700] SENSOR ERROR / unavailable; lux/raw ALS INVALID, no stale value or zero substituted");
    return;
  }
  if (uint32_t(millis() - lightConfiguredAt) < LIGHT_SETTLE_MS) {
    Serial.println("[VEML7700] WAITING for integration/settling; no lux/raw ALS sample yet");
    return;
  }
  uint16_t als = 0;
  if (!validLightConfig() || !readLightRegister(VEML7700_ALS_DATA, als)) {
    lightReady = false;
    Serial.println("[VEML7700] SENSOR ERROR; lux/raw ALS INVALID, no value substituted; retry in 2s; output request unchanged");
    return;
  }
  if (als == 65535) {
    Serial.println("[VEML7700] SATURATED | raw ALS=65535 counts | lux INVALID at current gain; output request unchanged");
    return;
  }
  // Same normal linear lux conversion as Adafruit and the individual test:
  // 0.0036 * (800/100ms) * (2/1x) = 0.0576 lux/count, from this SAME ALS read.
  const float lux = als * 0.0576f;
  screenLux=lux; lightSampleAt=millis(); lightSampleValid=true;
  Serial.printf("[VEML7700 @%lu ms] Enclosure light=%.3f lux | raw ALS=%u counts | gain=1x IT=100ms | fresh sample\n",
                (unsigned long)millis(), lux, unsigned(als));
}

bool readInaRegister(uint8_t reg, uint16_t &value) {
  Wire.beginTransmission(INA_ADDRESS);
  Wire.write(reg);
  const uint8_t result = Wire.endTransmission(false);
  if (result) {
    Serial.printf("[INA219] Register 0x%02X selection ERROR %u (%s)\n", reg, result, i2cError(result));
    return false;
  }
  const size_t count = Wire.requestFrom(uint16_t(INA_ADDRESS), size_t(2), true);
  if (count != 2) {
    Serial.printf("[INA219] Register 0x%02X READ ERROR: %u/2 bytes\n", reg, unsigned(count));
    while (Wire.available()) Wire.read();
    return false;
  }
  value = uint16_t(Wire.read()) << 8;
  value |= uint8_t(Wire.read());
  return true;
}

bool writeInaConfig(uint16_t config) {
  Wire.beginTransmission(INA_ADDRESS);
  Wire.write(uint8_t(INA219_REG_CONFIG));
  Wire.write(uint8_t(config>>8)); Wire.write(uint8_t(config));
  const uint8_t result=Wire.endTransmission();
  if(result) Serial.printf("[INA219] Config write ERROR %u (%s)\n",result,i2cError(result));
  return result==0;
}

bool initializeIna() {
  // Reuse the individual test's library preset and checked readbacks.
  inaReady = false;
  if (!ina219.begin(&Wire)) {
    Serial.println("[INA219] Initialization FAILED after address ACK");
    return false;
  }
  ina219.setCalibration_32V_2A(); // Standard 0.1-ohm shunt. INA registers only.
  const bool written = ina219.success();
  Wire.setClock(100000);
  uint16_t config = 0, calibration = 0;
  if (!written || !readInaRegister(0x00, config) || !readInaRegister(0x05, calibration)) {
    Serial.println("[INA219] Initialization FAILED: preset write/readback error");
    return false;
  }
  // Public 1.2.3 API has ADC constants but no averaging setter. Change only
  // BADC bits, leaving range, gain, SADC, mode and calibration/divisors intact.
  if(config!=0x399F || calibration!=0x1000 ||
     !writeInaConfig((config & ~INA219_CONFIG_BADCRES_MASK) | INA219_CONFIG_BADCRES_12BIT_16S_8510US) ||
     !readInaRegister(0x00,config) || !readInaRegister(0x05,calibration)) {
    Serial.println("[INA219] ADC averaging write/readback FAILED; not ready, no route enable"); return false;
  }
  inaReady = config == INA_AVERAGED_CONFIG && calibration == 0x1000;
  voltage.reset(); inaSample.valid=false; inaSampleValid=false; everQualified=false;
  inaConfiguredAt=millis(); voltagePollAt=millis();
  Serial.println("[INA ADC] bus=16x/8.51ms + shunt=1x/0.532ms nominal; continuous cycle ~9.042ms; initial settle20ms. CAL stays0x1000.");
  Serial.printf("[INA219] Initialization %s | config=0x%04X calibration=0x%04X | 32V/2A library preset, assumes 0.1 ohm shunt, NOT measured calibration\n",
                inaReady ? "SUCCESS" : "FAILED", config, calibration);
  return inaReady;
}

void refreshDevices(bool announce) {
  probedAt = millis();
  if (!beginI2c()) {
    mcpAck = inaReady = false;
    if (requestedOn) disableOutput("I2C unavailable; manual on required after recovery");
    return;
  }
  const bool oldMcp = mcpAck, oldIna = inaReady;
  const uint8_t mcpResult = probe(MCP_ADDRESS);
  const uint8_t inaResult = probe(INA_ADDRESS);
  mcpAck = mcpResult == 0;
  if (inaResult) inaReady = false;
  // Disable before retrying INA initialization if a required device was lost.
  if (requestedOn && (!mcpAck || !inaReady))
    disableOutput("Required I2C device unavailable; no automatic output restart");
  if (!inaResult && !inaReady) initializeIna();
  if (announce || oldMcp != mcpAck || oldIna != inaReady || !mcpAck || !inaReady) {
    Serial.printf("[I2C] MCP4561 expected 0x2F: %s (%u) | address ACK is NOT confirmed identity or current-limit verification\n", i2cError(mcpResult), mcpResult);
    Serial.printf("[I2C] INA219 0x40: %s (%u) | initialized=%s | SDA4/SCL5 100kHz\n", i2cError(inaResult), inaResult, inaReady ? "YES" : "NO");
  }
}

void printVoltageStatus() {
  const auto decision=voltage.verdict(millis());
  if(!inaReady || !voltage.valid || !inaSample.valid) {
    Serial.printf("[voltage] INVALID / awaiting fresh CNVR conversion | phase=%s mode=%s OE41=%s\n",
      qualificationPhase(),testMode(),level(digitalRead(ROUTE_OE))); return;
  }
  Serial.printf("[voltage @%lu] raw=0x%04X counts=%u VIN-=%.3f V CNVR=%u OVF=%u age=%lu ms | n=%u span=%lu ms min=%.3f max=%.3f mean=%.4f V | evidence=%s | clean=%u/10 phase=%s\n",
    (unsigned long)inaSample.at,inaSample.busRaw,unsigned(inaSample.busRaw>>3),inaSample.bus,
    unsigned((inaSample.busRaw>>1)&1),unsigned(inaSample.busRaw&1),
    (unsigned long)(millis()-inaSample.at),voltage.count,(unsigned long)voltage.span(),
    voltage.minimum()/1000.0f,voltage.maximum()/1000.0f,voltage.sum/(1000.0f*voltage.count),VoltagePolicy::name(decision),voltage.inRangeCount(),qualificationPhase());
}
void printInaSample() {
  // Status never starts a competing conversion/read or retimestamps old data.
  if(!inaReady || !inaSample.valid || !voltage.fresh(millis())) {
    Serial.println("[INA219] INVALID / WAITING / STALE; no fresh value substituted");
    printVoltageStatus(); return;
  }
  Serial.printf("[INA219 @%lu ms] SAME validated sample | raw bus=0x%04X | VIN-=%.3f V shunt=%.3f mV current=%.3f mA power=%.3f mW\n",
    (unsigned long)inaSample.at,inaSample.busRaw,inaSample.bus,inaSample.shunt,inaSample.current,inaSample.power);
  printVoltageStatus();
}
void failVoltage(const char *reason) {
  rememberRouteFault(reason); everQualified=false;
  voltage.reset(); inaSample.valid=false; inaSampleValid=false; inaReady=false;
  routeOff();
  if(requestedOn) disableOutput(reason);
  Serial.printf("[voltage] INVALID: %s; no zero/stale value or automatic route restoration\n",reason);
}
void serviceVoltage() {
  // ALL I2C access is main-loop-owned, including VEML and these register reads.
  // No worker/ISR accesses Wire. Fresh CNVR is consumed by the sole power read.
  if(VOLTAGE_DIAGNOSTIC_ONLY) routeOff();
  const uint32_t now=millis();
  if(voltage.valid && !voltage.fresh(now)) {
#ifdef ZT_IOT_DASHBOARD
    if(requestedOn)disableOutput("INA219 stale >150ms; 5 V output disabled");
#endif
    rememberRouteFault("STALE >150ms"); everQualified=false;
    voltage.reset(); inaSample.valid=false; inaSampleValid=false; routeOff();
    Serial.println("[voltage] STALE >150ms: window reset, route disabled; no automatic restoration");
  }
  if(!inaReady || !i2cReady || uint32_t(now-inaConfiguredAt)<INA_SETTLE_MS ||
      uint32_t(now-voltagePollAt)<VoltagePolicy::PERIOD_MS) return;
  voltagePollAt=now;
  uint16_t config=0,calibration=0,word=0;
  if(!readInaRegister(0x00,config) || !readInaRegister(0x05,calibration) || !readInaRegister(0x02,word)) {
    failVoltage("I2C register read failed"); return;
  }
  if(config!=INA_AVERAGED_CONFIG || calibration!=0x1000) { failVoltage("INA config/calibration changed or reset"); return; }
  if(word&1) { failVoltage("INA math overflow OVF=1"); return; }
  if(word&4) { failVoltage("INA reserved bus-register bit2 unexpected"); return; }
  // Not ready is NOT a new sample and must never refresh its timestamp.
  if(!(word&2)) return;
  InaSample next;
  next.busRaw=word;
  if(!readInaRegister(0x01,next.shuntRaw) || !readInaRegister(0x04,next.currentRaw) || !readInaRegister(0x03,next.powerRaw)) {
    failVoltage("INA companion register read failed"); return;
  }
  next.at=millis(); next.valid=true;
  next.bus=VoltagePolicy::decodeMillivolts(word)/1000.0f;
  next.shunt=int16_t(next.shuntRaw)*0.01f; // 10uV/bit.
  next.current=int16_t(next.currentRaw)*0.1f; // Preserved 32V/2A, CAL0x1000: 100uA/bit.
  next.power=next.powerRaw*2.0f; // Same preset's 2mW/bit.
  inaSample=next; voltage.add(word,next.at);
  screenBus=next.bus;screenCurrent=next.current;inaSampleAt=next.at;inaSampleValid=true;
  if(requestedOn && !everQualified && voltage.qualified(next.at)) {
    everQualified=true;
    Serial.println("[qualification] READY: 10/10 fresh samples within 4.75..5.25 V; route stays OFF until explicit command");
  }
  static VoltagePolicy::Verdict previous=VoltagePolicy::Verdict::Invalid;
  const auto state=voltage.verdict(next.at);
  if(voltageLogging) printVoltageStatus();
  if(state!=previous) {
    Serial.printf("[voltage evidence] %s -> %s | unchanged %.2f..%.2f V | phase=%s mode=%s OE41=%s\n",
      VoltagePolicy::name(previous),VoltagePolicy::name(state),ROUTE_MIN_V,ROUTE_MAX_V,
      qualificationPhase(),testMode(),level(digitalRead(ROUTE_OE)));
    previous=state;
  }
}
bool sampleRouteVoltage() {
  // Cached from the SINGLE validated conversion pipeline; no second bus read.
  return inaReady && inaSample.valid && voltage.fresh(millis());
}
bool routeVoltageInRange() { return voltage.qualified(millis()); }
void printRouteStatus() {
  Serial.printf("[route] Requested=%s | OE41=%s S40=%s (actual GPIO readbacks) | limiter power requested=%s EN6=%s\n",
    routeName(requestedRoute),level(digitalRead(ROUTE_OE)),level(digitalRead(ROUTE_SELECT)),
    requestedOn?"ON":"OFF",level(digitalRead(EN)));
  Serial.printf("[route mode] %s | phase=%s | last active-route fault=%s; never automatically restored\n",
    testMode(),qualificationPhase(),lastRouteFault);
  printVoltageStatus();
  Serial.println("[route] Data pins/USB-C UNCONNECTED: GPIO request/readback is not verified USB routing. Direct MAX drive bypasses switch/INA.");
}
void requestRoute(Route next) {
#ifdef ZT_IOT_DASHBOARD
  routeOff();
  Serial.println("[route] Unavailable: MAX3421E damaged; replacement pending. Data remains disabled.");
  return;
#endif
  // Reuse the individual test's disabled-first sequencing and 10us gaps.
  routeOff();
  if(next==Route::Off) { printRouteStatus(); return; }
  if(VOLTAGE_DIAGNOSTIC_ONLY) {
    Serial.println("[route] REJECTED: voltage diagnosis interlock, OE HIGH; no USB data enable in this build");
    printRouteStatus(); return;
  }
  if(!requestedOn || digitalRead(EN)!=HIGH || !mcpAck || !inaReady) {
    Serial.println("[route] REJECTED: limiter power OFF, readback mismatch, or required sensor unavailable; OE stays HIGH");
    printRouteStatus(); return;
  }
  if(!sampleRouteVoltage()) {
    disableOutput("Route voltage read invalid; manual on and route command required after recovery");
    printRouteStatus(); return;
  }
  if(!routeVoltageInRange()) {
    Serial.printf("[route] REJECTED: full fresh clean window required (%u/10 in range); latest %.3f V, limits %.2f..%.2f V; OE HIGH, power unchanged\n",
                  voltage.inRangeCount(),inaSample.bus,ROUTE_MIN_V,ROUTE_MAX_V);
    printRouteStatus(); return;
  }
  delayMicroseconds(ROUTE_SETTLE_US);
  if(digitalRead(ROUTE_OE)!=HIGH) {
    Serial.println("[route] REJECTED: OE HIGH readback failed; S unchanged, enable skipped"); return;
  }
  const int oeBeforeSelect=digitalRead(ROUTE_OE);
  const int select = next==Route::Pc ? HIGH : LOW;
  digitalWrite(ROUTE_SELECT,select);
  delayMicroseconds(ROUTE_SETTLE_US);
  if(digitalRead(ROUTE_SELECT)!=select) {
    Serial.println("[route] REJECTED: S readback mismatch; OE stays requested HIGH"); return;
  }
  digitalWrite(ROUTE_OE,LOW);
  if(digitalRead(ROUTE_OE)!=LOW) {
    routeOff(); Serial.println("[route] REJECTED: OE LOW readback mismatch; returned to OFF"); return;
  }
  requestedRoute=next;
  routeFaultLatched=false;
  Serial.printf("[route sequence] OE41_before_S=%s -> S40=%s -> OE41=%s | explicit %s request, GPIO ONLY\n",
    level(oeBeforeSelect),level(digitalRead(ROUTE_SELECT)),level(digitalRead(ROUTE_OE)),routeName(next));
  printRouteStatus();
}
void serviceRoute() {
  if(VOLTAGE_DIAGNOSTIC_ONLY) { routeOff(); return; }
  if(requestedRoute==Route::Off) return;
  if(!requestedOn || !inaReady || !mcpAck || digitalRead(EN)!=HIGH || !sampleRouteVoltage()) {
    rememberRouteFault("power/sensor/stale voltage"); routeOff(); Serial.println("[route fault] OFF: power/sensor/stale voltage; no automatic restore"); return;
  }
  if(digitalRead(ROUTE_OE)!=LOW || digitalRead(ROUTE_SELECT)!=(requestedRoute==Route::Pc?HIGH:LOW)) {
    rememberRouteFault("route GPIO readback mismatch"); routeOff(); Serial.println("[route fault] OFF: route GPIO readback mismatch"); return;
  }
  const auto decision=voltage.verdict(millis());
  if(VoltagePolicy::tripsActiveRoute(decision)) {
    rememberRouteFault(VoltagePolicy::name(decision));
    routeOff(); Serial.printf("[route fault] OFF: %s after active route; manual request required\n",VoltagePolicy::name(decision));
  }
}

void status() {
  Serial.printf("[TPS] VIN1 requested (MODE=3V3) | PR1 GPIO21=%s | ST GPIO47 RAW=%s\n", level(digitalRead(PR1)), level(digitalRead(ST)));
  Serial.printf("[Click] Requested output=%s | EN GPIO6=%s | FLT GPIO7 RAW=%s | MCP ACK=%s INA initialized=%s\n",
                requestedOn ? "ON" : "OFF", level(digitalRead(EN)), level(digitalRead(FLT)), mcpAck ? "YES" : "NO", inaReady ? "YES" : "NO");
  if (digitalRead(PR1) != HIGH || digitalRead(EN) != (requestedOn ? HIGH : LOW))
    Serial.println("[GPIO] Readback differs from request; check wiring/contention");
  Serial.println("ST/FLT are RAW only: unpowered TPS/Click inputs are NOT valid health checks; upstream input power is not independently measured.");
  printInaSample();
  printLightSample();
  printRfidStatus();
  printRouteStatus();
  Serial.printf("[reporting] %s | current-limit setting UNVERIFIED and UNCHANGED | no overload/current-limit verification\n", reporting ? "ON" : "OFF");
}

void enableOutput() {
  everQualified=false;
  routeOff(); // on never restores or selects a route, including repeated on.
  voltage.reset(); inaSample.valid=false; inaSampleValid=false;
  refreshDevices(true); // Recheck both addresses immediately before enable.
  if (!mcpAck || !inaReady) {
    disableOutput("on rejected: both MCP ACK and INA initialization are required");
    return;
  }
  if (digitalRead(PR1) != HIGH) {
    disableOutput("on rejected: PR1 does not read HIGH for VIN1 request");
    return;
  }
  digitalWrite(EN, HIGH);
  requestedOn = true;
  routeFaultLatched=false; lastRouteFault="none";
#ifdef ZT_IOT_DASHBOARD
  dashboardOutputFault=false;dashboardOutputReason[0]='\0';
#endif
  Serial.printf("[output] ON requested manually | EN6=%s | early readings may still be settling; not proof of output voltage\n", level(digitalRead(EN)));
}

void policyTest() {
  // Local math-only fixtures: never insert synthetic values into live voltage.
  if(requestedRoute!=Route::Off) { Serial.println("[policy_test] REJECTED: use route_off first"); return; }
  unsigned passed=0,failed=0;
  auto check=[&](bool ok,const char *label) {
    if(ok) ++passed; else { ++failed; Serial.printf("[policy_test] FAIL: %s\n",label); }
  };
  auto encodeSample=[](uint16_t mv) { return uint16_t(((mv/4)<<3)|2); };
  using namespace VoltagePolicy;
  check(decodeMillivolts(0x2922)==5264,"bus decode/flags");
  Window startup;
  startup.add(encodeSample(2600),0);
  for(uint8_t i=1;i<10;++i) startup.add(encodeSample(4892),uint32_t(i)*50);
  check(startup.minimum()==2600 && startup.count==10,"startup low retained");
  check(startup.verdict(450)==Verdict::SustainedLow && !startup.qualified(450),"startup mean evidence cannot qualify");
  startup.add(encodeSample(4892),500);
  check(startup.minimum()==4892 && startup.qualified(500),"ten clean samples qualify after low rolls out");
  check(!startup.qualified(651) && tripsActiveRoute(startup.verdict(651)),"stale rejection");
  Window spike;
  for(uint8_t i=0;i<10;++i) spike.add(encodeSample(5240),uint32_t(i)*50);
  spike.add(encodeSample(5264),500);
  check(spike.verdict(500)==Verdict::TransientHigh && !tripsActiveRoute(spike.verdict(500)),"single high active-route debounce");
  check(!spike.qualified(500),"single high blocks a new route");
  spike.add(encodeSample(5240),550);
  check(!spike.qualified(550),"in-range mean alone cannot qualify dirty window");
  for(uint8_t i=2;i<=10;++i) spike.add(encodeSample(5240),500+uint32_t(i)*50);
  check(spike.qualified(1000),"requalification needs clean window, never writes GPIO");
  Window high,low;
  for(uint8_t i=0;i<10;++i) { high.add(encodeSample(4892),uint32_t(i)*50); low.add(encodeSample(4892),uint32_t(i)*50); }
  for(uint8_t i=0;i<3;++i) { high.add(encodeSample(5264),500+uint32_t(i)*50); low.add(encodeSample(4700),500+uint32_t(i)*50); }
  check(high.verdict(600)==Verdict::SustainedHigh && tripsActiveRoute(high.verdict(600)),"three high samples trip");
  check(low.verdict(600)==Verdict::SustainedLow && tripsActiveRoute(low.verdict(600)),"three low samples trip");
  high.reset(); check(!high.qualified(600) && tripsActiveRoute(high.verdict(600)),"invalid evidence fails closed");
  low.add(encodeSample(4892),751); check(low.count==1 && !low.qualified(751),"long gap resets window");
  Window wrap; wrap.add(encodeSample(4892),UINT32_MAX-25); wrap.add(encodeSample(4892),24);
  check(wrap.count==2 && wrap.span()==50 && wrap.fresh(24),"millis wrap handling");
  check(!VOLTAGE_DIAGNOSTIC_ONLY,"manual GPIO mode selected");
  Serial.printf("[policy_test] %s %u/%u | isolated synthetic math fixtures; live ADC/GPIO/I2C untouched\n",
    failed?"FAIL":"PASS",passed,passed+failed);
}

void help() {
  Serial.println("Complete-line commands (Enter): on | off | status | start | stop | h");
  Serial.printf("Mode: %s | explicit routes after 10/10 clean fresh samples; USB-C/data pins physically disconnected\n",testMode());
  Serial.println("Startup low samples stay visible as qualification evidence; sustained/stale/invalid evidence trips an already active route");
  Serial.println("policy_test: isolated software policy checks; no GPIO/I2C changes or simulated sensor measurements");
  Serial.println("voltage_status | voltage_start | voltage_stop; raw/stat logging starts ON, sampling always runs");
  Serial.println("10-sample window (~450ms), 3 consecutive outside (~100ms) or window mean outside -> sustained; isolated sample != proven noise");
  Serial.println("Routes: route_off | route_host | route_pc | route_status; data pins UNCONNECTED, no actual drive routing");
  Serial.printf("Route-enable design gate %.2f..%.2f V: single CNVR pipeline, 50ms polling/150ms stale; not calibration/certification\n",ROUTE_MIN_V,ROUTE_MAX_V);
  Serial.println("usb_status: asynchronous controller/enumeration status; USB-A powered separately before TPS, NOT controlled by limiter");
  Serial.println("TFT: tft_redraw; start/stop controls full reports and light sampling; INA voltage diagnosis continues");
  Serial.println("RFID commands: rfid_start | rfid_stop | rfid_version (complete lines). No card scan changes power or assigns roles");
  Serial.println("on: manual EN HIGH after fresh MCP ACK/INA readiness checks; use only with external VIN1 powered");
  Serial.println("off: OE HIGH BEFORE EN LOW, no I2C needed; status: GPIOs + fresh INA and VEML7700 lux/raw ALS samples");
  Serial.println("VEML7700 is observational only: no tamper threshold or output interlock; errors do not change output request");
  Serial.println("start/stop: 1Hz full reports + light samples; INA50ms pipeline always runs; use off to disable load");
  Serial.println("Missing I2C devices retry every 2s. Communication loss/invalid INA sample disables output; recovery NEVER enables it automatically");
  Serial.println("TPS VIN1=external 5V, VIN2 unused, USB-C unplugged; PR1 stays HIGH; INA219 measures 1k resistor + switch board, NOT the direct MAX USB drive");
  Serial.println("MCP pot/EEPROM untouched; limiter setting unverified. FLT remains raw; route voltage gate does not claim limiter overload/voltage protection");
}

void runCommand() {
  command[commandLength] = '\0';
  char *start = command;
  while (*start == ' ' || *start == '\t') ++start;
  char *end = start + strlen(start);
  while (end > start && (end[-1] == ' ' || end[-1] == '\t')) *--end = '\0';
  if (!strcmp(start, "off")) disableOutput("manual off",false);
  else if (!strcmp(start, "policy_test")) policyTest();
  else if (!strcmp(start, "route_off")) requestRoute(Route::Off);
  else if (!strcmp(start, "route_host")) requestRoute(Route::Host);
  else if (!strcmp(start, "route_pc")) requestRoute(Route::Pc);
  else if (!strcmp(start, "voltage_status")) printVoltageStatus();
  else if (!strcmp(start, "voltage_start")) { voltageLogging=true; Serial.println("[voltage] Raw/window logging ON; route request unchanged"); }
  else if (!strcmp(start, "voltage_stop")) { voltageLogging=false; Serial.println("[voltage] Raw logging OFF; sampling/gate/stale checks continue"); }
  else if (!strcmp(start, "route_status")) printRouteStatus();
  else if (!strcmp(start, "rfid_start")) requestRfid(true);
  else if (!strcmp(start, "rfid_stop")) requestRfid(false);
  else if (!strcmp(start, "rfid_version")) {
    if (!rfidTaskHandle) Serial.println("[RFID] Worker unavailable; no fresh version read possible");
    else {
      portENTER_CRITICAL(&rfidLock); rfidVersionRequested = true; portEXIT_CRITICAL(&rfidLock);
      Serial.println("[RFID] Fresh version read requested asynchronously; result follows");
    }
  }
  else if (!strcmp(start, "usb_status")) PowerUsb::requestStatus();
  else if (!strcmp(start, "tft_redraw")) {
    portENTER_CRITICAL(&redrawLock); redrawRequested=true; portEXIT_CRITICAL(&redrawLock);
    Serial.println("[TFT] Redraw requested asynchronously");
  }
  else if (!strcmp(start, "on")) enableOutput();
  else if (!strcmp(start, "status")) { refreshDevices(false); refreshLight(false); status(); }
  else if (!strcmp(start, "start")) {
    reporting = true; reportedAt = millis();
    Serial.println("[reporting] STARTED (1Hz); output request unchanged");
  } else if (!strcmp(start, "stop")) {
    reporting = false;
    Serial.println("[reporting] STOPPED; output request unchanged; use off to disable output");
  } else if (!strcmp(start, "h")) help();
  else if (*start) Serial.println("Unknown command; send h + Enter");
}
#ifdef ZT_IOT_DASHBOARD
#include "../../dashboard/firmware/iot_dashboard.h"
#endif
}

void setup() {
  // Establish switch disabled before power shutdown or any peripheral init.
  digitalWrite(ROUTE_OE,HIGH); pinMode(ROUTE_OE,OUTPUT); digitalWrite(ROUTE_OE,HIGH);
  // Reuse Click active-HIGH EN: establish OFF before peripheral initialization.
  digitalWrite(EN, LOW); pinMode(EN, OUTPUT); digitalWrite(EN, LOW);
  digitalWrite(ROUTE_SELECT,LOW); pinMode(ROUTE_SELECT,OUTPUT); digitalWrite(ROUTE_SELECT,LOW);
  // MODE is physically 3V3: HIGH requests VIN1 on this TPS2116 wiring.
  digitalWrite(PR1, HIGH); pinMode(PR1, OUTPUT); digitalWrite(PR1, HIGH);
  pinMode(ST, INPUT); // Existing external 10k pull-up to 3V3.
  pinMode(FLT, INPUT); // Existing Click onboard pull-up; never drive FLT.
  Serial.begin(115200);
  Serial.println("\nPOWER CHAIN + LIGHT + RFID | Serial 115200 | RFID scans NEVER enable power or authorize access");
  Serial.println("Startup: EN6 LOW / output OFF; PR1 GPIO21 HIGH -> request VIN1; ST47 and FLT7 input-only");
  Serial.println("External 5V -> TPS VIN1 -> TPS VOUT -> Click VEXT+ -> VOUT+ -> INA VIN+ -> VIN- -> 1k -> common GND");
  Serial.println("VIN2 disconnected; TPS USB-C unplugged; Click mikroBUS 5V unconnected; VCC SEL=3V3 VIN SEL=EXT");
  Serial.println("Shared I2C SDA4/SCL5 100kHz; expected 0x10 VEML7700, 0x2F MCP4561, 0x40 INA219 (ACK alone not identity)");
  Serial.println("VEML7700 VIN/VCC->3V3, GND->common GND, SDA4/SCL5; gain1x IT100ms. NO MCP4561 pot/EEPROM writes");
  Serial.println("FeatherWing USB-A: separate external 5V BEFORE TPS; limiter OFF controls resistor + switch board only. INA219 does NOT measure USB device current.");
  Serial.println("Switch #5871: 5V from INA VIN-; OE41 external 10k to 3V3, S40; startup OE HIGH/S LOW. USB-C/data pins disconnected.");
  Serial.println("Switch power LED should follow limiter power if LED is enabled and no alternate supply/backfeed exists; observe physically.");
  Serial.println("Report mode initially OFF. 5V/1k implies about 5mA and 25mW nominal load, NOT a measured value or overload test");
  help();
  refreshDevices(true);
  refreshLight(true);
  initializeSharedDisplay();
  initializeRfid();
#ifndef ZT_IOT_DASHBOARD
  if(sharedSpiMutex) PowerUsb::begin();
#else
  voltageLogging=false;
  dashboardBegin();
#endif
  status();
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
  serviceVoltage();
  serviceRoute();
  serviceRfidEvents();
#ifndef ZT_IOT_DASHBOARD
  PowerUsb::serviceLogs();
#else
  dashboardTick();
#endif
  if (uint32_t(millis() - probedAt) >= RETRY_MS) { refreshDevices(false); refreshLight(false); }
  if (reporting && uint32_t(millis() - reportedAt) >= REPORT_MS) {
    reportedAt = millis();
    // Avoid repeating the multi-kilobyte manual status/help descriptions at 1Hz:
    // UART backpressure must not routinely starve the 50ms sampler.
    printInaSample();
    printLightSample();
    Serial.printf("[report] power=%s EN6=%s ST47=%s FLT7=%s route=%s OE41=%s | mode=%s, GPIO only; data pins disconnected\n",
      requestedOn?"ON":"OFF",level(digitalRead(EN)),level(digitalRead(ST)),level(digitalRead(FLT)),
      routeName(requestedRoute),level(digitalRead(ROUTE_OE)),testMode());
  }
  serviceRoute();
  publishScreen();
  delay(1);
}
