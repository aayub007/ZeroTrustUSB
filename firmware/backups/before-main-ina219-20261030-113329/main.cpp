// DISPLAY + VEML7700 + RFID + RGB TEST. Full integrated firmware remains in the existing backup.
// ZeroTrustUSB: developed with ChatGPT assistance. Existing source credits and licenses remain applicable.
#include <Arduino.h>
#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_HX8357.h>
#include <MFRC522.h>
#include <Adafruit_INA219.h>
#include "enclosure_light.h"
#include <WiFi.h>
#include <WebServer.h>
#include <LittleFS.h>
#include <esp_system.h>
#include <esp_timer.h>
#include <driver/gpio.h>
#include <esp_intr_alloc.h>
#include <soc/gpio_struct.h>
#include "soc/gpio_reg.h"
#include "soc/io_mux_reg.h"
#include "soc/rtc_io_reg.h"
#include "soc/rtc_cntl_reg.h"
#include "soc/gpio_sig_map.h"
#include "esp_rom_gpio.h"
#include "secrets.h"
#include "rgb_card_test.h"
#include "usb_switch_pins.h"
#include "max3421_diagnostic.h"
#include "limiter_readonly.h"
#include "usb_inspection_host.h"

constexpr int SPI_MOSI = 11;
constexpr int SPI_MISO = 13;
constexpr int SPI_SCK  = 12;

constexpr int TFT_CS = 6;
constexpr int TFT_DC = 5;
constexpr int I2C_SDA = 17;
constexpr int I2C_SCL = 18;
EnclosureLight light;
bool i2cReady = false;
constexpr uint8_t INA219_TEST_ADDRESS=0x40;
Adafruit_INA219 ina219Detection(INA219_TEST_ADDRESS);
bool ina219TestDone=false,ina219Found=false;

constexpr int TPS_PR1=21, TPS_ST=47;
// Existing assignments/active levels in TS3USB30.cpp, Current_limit_5_click.cpp
// and inspection_hardware.h. Dashboard Start controls bounded PORT1 inspection;
// serial load enabling and all computer passthrough remain disabled.
constexpr int USB_DISABLE=UsbSwitchPins::OE, USB_SELECT=UsbSwitchPins::S, LOAD_ENABLE=48;
constexpr int CURRENT_LIMIT_FLT=1;
constexpr uint32_t LIMITER_TEST_MS=5000;
bool limiterTesting=false,limiterInterruptReady=false;
bool inspectionOwnsOutputs=false;
volatile bool limiterFaultLatched=false;
volatile bool limiterExpired=false;
esp_timer_handle_t limiterTimer=nullptr;
uint32_t limiterStartedAt=0,limiterVoltageAt=0;
void limiterTimeout(void *) {
  // Timer task cuts EN without waiting for display, networking or I2C work.
  GPIO.out_w1ts=1UL<<USB_DISABLE;
  GPIO.out1_w1tc.val=1UL<<(LOAD_ENABLE-32);
  limiterExpired=true;
}
void IRAM_ATTR limiterFaultISR(void *) {
  // Native IRAM interrupt: drop EN even while the main loop is busy.
  GPIO.out_w1ts=1UL<<USB_DISABLE;
  GPIO.out1_w1tc.val=1UL<<(LOAD_ENABLE-32);
  limiterFaultLatched=true;
}
void beginCurrentLimitTest() {
  // Run before Serial, I2C and all peripherals. GPIO48 is exclusively EN.
  // No LED_BUILTIN/RGB_BUILTIN/neopixelWrite driver is started on GPIO48;
  // the only active NeoPixel driver is the external GPIO42 ring.
  digitalWrite(LOAD_ENABLE,LOW);pinMode(LOAD_ENABLE,OUTPUT);
  pinMode(CURRENT_LIMIT_FLT,INPUT_PULLUP);
  digitalWrite(USB_DISABLE,HIGH);pinMode(USB_DISABLE,OUTPUT);
  digitalWrite(USB_SELECT,LOW);pinMode(USB_SELECT,OUTPUT);
  // No other active component registers GPIO interrupts in this build.
  limiterInterruptReady=gpio_install_isr_service(ESP_INTR_FLAG_IRAM)==ESP_OK &&
    gpio_isr_handler_add(static_cast<gpio_num_t>(CURRENT_LIMIT_FLT),limiterFaultISR,nullptr)==ESP_OK &&
    gpio_set_intr_type(static_cast<gpio_num_t>(CURRENT_LIMIT_FLT),GPIO_INTR_NEGEDGE)==ESP_OK &&
    gpio_intr_enable(static_cast<gpio_num_t>(CURRENT_LIMIT_FLT))==ESP_OK;
  esp_timer_create_args_t timerArgs={};
  timerArgs.callback=limiterTimeout;timerArgs.name="limiter-off";
  if(esp_timer_create(&timerArgs,&limiterTimer)!=ESP_OK) limiterTimer=nullptr;
}
void stopLimiterTest(const char *reason) {
  digitalWrite(USB_DISABLE,HIGH);
  digitalWrite(LOAD_ENABLE,LOW);
  limiterTesting=false;
  if(limiterTimer) esp_timer_stop(limiterTimer);
  Serial.printf("[TEST_LIMITER] %s | EN LOW; USB data disabled; current-limit protection NOT verified\n",reason);
}
void startLimiterTest() {
  Serial.println("[TEST_LIMITER] Serial load test disabled; use authenticated dashboard inspection controls.");
}
void pollLimiterCommand() {
  static char command[32];
  static size_t length=0;
  static bool overflow=false;
  for(unsigned i=0;i<32 && Serial.available();++i) {
    const int c=Serial.read();
    if(c=='\r' || c=='\n') {
      command[length]=0;
      if(overflow) Serial.println("[TEST_LIMITER] Command too long; ignored.");
      else if(length) {
        if(!strcmp(command,"TEST_LIMITER")) startLimiterTest();
        else Serial.println("[TEST_LIMITER] Unknown command; send exactly TEST_LIMITER with newline.");
      }
      length=0;overflow=false;
    } else if(length<sizeof(command)-1) command[length++]=char(c);
    else overflow=true;
  }
}
void serviceLimiterTest() {
  if(inspectionOwnsOutputs) return;
  digitalWrite(USB_DISABLE,HIGH);
  digitalWrite(USB_SELECT,LOW);
  if(!limiterTesting) { digitalWrite(LOAD_ENABLE,LOW);return; }
  if(limiterFaultLatched || digitalRead(CURRENT_LIMIT_FLT)==LOW) {
    stopLimiterTest("ABORT: FLT LOW; EN dropped by interrupt or input check");return;
  }
  if(limiterExpired || uint32_t(millis()-limiterStartedAt)>=LIMITER_TEST_MS) stopLimiterTest("DONE: 5-second interval ended");
}
void pollLimiterVoltage() {
  if(!limiterTesting || uint32_t(millis()-limiterVoltageAt)<500) return;
  limiterVoltageAt=millis();
  const float voltage=ina219Detection.getBusVoltage_V();
  const bool valid=ina219Detection.success() && isfinite(voltage);
  serviceLimiterTest(); // Recheck the deadline/fault after the bounded I2C read.
  if(!valid) { stopLimiterTest("ABORT: INA219 bus-voltage read failed; no value substituted");return; }
  Serial.printf("[TEST_LIMITER] INA219 bus voltage: %.3f V | elapsed %lu ms | measurement node must be wired to the output to assess switching\n",
    voltage,(unsigned long)(millis()-limiterStartedAt));
}
void pollCurrentLimitTest() {
  serviceLimiterTest();
  static uint32_t lastReport=0;
  const uint32_t now=millis();
  if(uint32_t(now-lastReport)<1000) return;
  lastReport=now;
  Serial.printf("[Current Limit 5] EN(GPIO48)=%s | test=%s | FLT(GPIO1)=%s | %s; limiter function NOT verified\n",
    digitalRead(LOAD_ENABLE)==LOW?"LOW":"HIGH",inspectionOwnsOutputs?"INSPECTION":limiterTesting?"ACTIVE":"IDLE",digitalRead(CURRENT_LIMIT_FLT)==LOW?"LOW":"HIGH",
    digitalRead(CURRENT_LIMIT_FLT)==LOW?"FLT asserted":"FLT not asserted; pull-up alone does not verify connection");
}
constexpr uint32_t PR1_MASK=uint32_t(1)<<TPS_PR1;
esp_err_t pr1DirectionResult=ESP_FAIL;

struct Pr1Snapshot {
  uint32_t mux,matrix,rtc,hold;
  bool latch,enabled,input,openDrain;
};

Pr1Snapshot readPr1Snapshot() {
  return {REG_READ(IO_MUX_GPIO21_REG),REG_READ(GPIO_FUNC21_OUT_SEL_CFG_REG),
    REG_READ(RTC_IO_RTC_PAD21_REG),REG_READ(RTC_CNTL_PAD_HOLD_REG),
    (GPIO.out&PR1_MASK)!=0,(GPIO.enable&PR1_MASK)!=0,
    (GPIO.in&PR1_MASK)!=0,GPIO.pin[TPS_PR1].pad_driver!=0};
}

bool pr1RoutingMatches(const Pr1Snapshot &s) {
  return ((s.mux&MCU_SEL_M)>>MCU_SEL_S)==PIN_FUNC_GPIO &&
    (s.mux&FUN_IE)!=0 && (s.mux&(FUN_PU|FUN_PD|SLP_SEL))==0 &&
    (s.matrix&GPIO_FUNC21_OUT_SEL_M)==SIG_GPIO_OUT_IDX &&
    (s.matrix&GPIO_FUNC21_OEN_SEL)!=0 &&
    (s.matrix&(GPIO_FUNC21_OUT_INV_SEL|GPIO_FUNC21_OEN_INV_SEL))==0 &&
    (s.rtc&RTC_IO_PAD21_MUX_SEL)==0 && (s.hold&RTC_CNTL_PAD21_HOLD)==0 &&
    !s.openDrain && s.enabled && !s.latch;
}

void logPr1Snapshot(const char *phase,const Pr1Snapshot &s) {
  Serial.printf("[PR1 mux audit] %s @%lu ms | MCU_SEL=%u (GPIO=%u) IE=%u PU=%u PD=%u sleep=%u | OUT_SEL=%u (GPIO=%u) OUT_INV=%u OEN_SEL=%u OEN_INV=%u | RTC_mux=%u hold=%u open_drain=%u | OE=%u latch=%u input=%u | muxRaw=0x%08lX matrixRaw=0x%08lX rtcRaw=0x%08lX\n",
    phase,(unsigned long)millis(),unsigned((s.mux&MCU_SEL_M)>>MCU_SEL_S),unsigned(PIN_FUNC_GPIO),
    !!(s.mux&FUN_IE),!!(s.mux&FUN_PU),!!(s.mux&FUN_PD),!!(s.mux&SLP_SEL),
    unsigned(s.matrix&GPIO_FUNC21_OUT_SEL_M),unsigned(SIG_GPIO_OUT_IDX),
    !!(s.matrix&GPIO_FUNC21_OUT_INV_SEL),!!(s.matrix&GPIO_FUNC21_OEN_SEL),!!(s.matrix&GPIO_FUNC21_OEN_INV_SEL),
    !!(s.rtc&RTC_IO_PAD21_MUX_SEL),!!(s.hold&RTC_CNTL_PAD21_HOLD),s.openDrain,
    s.enabled,s.latch,s.input,(unsigned long)s.mux,(unsigned long)s.matrix,(unsigned long)s.rtc);
}

void configurePr1Low(bool explicitRoute=true) {
  digitalWrite(TPS_PR1,LOW);
  pinMode(TPS_PR1,OUTPUT);
  // Retain the output driver and enable input sensing for actual pad readback.
  // digitalRead reads the input path, not the output latch.
  pr1DirectionResult=gpio_set_direction(gpio_num_t(TPS_PR1),GPIO_MODE_INPUT_OUTPUT);
  gpio_set_pull_mode(gpio_num_t(TPS_PR1),GPIO_FLOATING);
  if(explicitRoute) {
    // gpio_config also returns RTC-capable GPIO21 to digital IO_MUX ownership.
    gpio_hold_dis(gpio_num_t(TPS_PR1));
    gpio_config_t config={};
    config.pin_bit_mask=uint64_t(1)<<TPS_PR1;
    config.mode=GPIO_MODE_INPUT_OUTPUT; // Push-pull output plus input sensing.
    config.pull_up_en=GPIO_PULLUP_DISABLE;
    config.pull_down_en=GPIO_PULLDOWN_DISABLE;
    config.intr_type=GPIO_INTR_DISABLE;
    pr1DirectionResult=gpio_config(&config);
    esp_rom_gpio_connect_out_signal(TPS_PR1,SIG_GPIO_OUT_IDX,false,false);
    // Make output enable explicitly software-controlled, never inverted.
    REG_SET_BIT(GPIO_FUNC21_OUT_SEL_CFG_REG,GPIO_FUNC21_OEN_SEL);
    REG_CLR_BIT(GPIO_FUNC21_OUT_SEL_CFG_REG,GPIO_FUNC21_OUT_INV_SEL|GPIO_FUNC21_OEN_INV_SEL);
    REG_CLR_BIT(IO_MUX_GPIO21_REG,SLP_SEL);
  }
  digitalWrite(TPS_PR1,LOW); // Explicit LOW after direction configuration too.
}

void keepPr1Low() {
  const Pr1Snapshot before=readPr1Snapshot();
  if(!pr1RoutingMatches(before)) {
    logPr1Snapshot("CONFLICT before restore",before);
    configurePr1Low();
    logPr1Snapshot("after restore",readPr1Snapshot());
  }
}

void beginTps2116Test() {
  digitalWrite(USB_DISABLE,HIGH);pinMode(USB_DISABLE,OUTPUT);
  digitalWrite(LOAD_ENABLE,LOW);pinMode(LOAD_ENABLE,OUTPUT);
  configurePr1Low();
  logPr1Snapshot("main startup",readPr1Snapshot());
  pinMode(TPS_ST,INPUT_PULLUP);
  Serial.println("[TPS2116] MODE physically tied to 3V3; PR1 GPIO21 LOW requests VIN2.");
  Serial.println("[TPS2116] ST GPIO47 uses INPUT_PULLUP; ST LOW is expected, not a fault.");
  Serial.println("[TS3USB30] OE GPIO14 HIGH: USB data disabled; S GPIO15 LOW: PORT1 selected. Load EN GPIO48 starts LOW.");
}
void pollTps2116Test() {
  keepPr1Low();
  static uint32_t lastReport=0;
  const uint32_t now=millis();
  if(uint32_t(now-lastReport)<1000) return;
  lastReport=now;
  const Pr1Snapshot pr1State=readPr1Snapshot();
  logPr1Snapshot("main periodic",pr1State);
  if(pr1State.input)
    Serial.println("[TPS2116] PR1 input HIGH despite LOW request: physical LOW and VIN2 selection are NOT verified");
  const bool pr1=pr1State.input,st=digitalRead(TPS_ST)==HIGH;
  Serial.printf("[TPS2116 PR1-MUX v3] PR1(GPIO21) input=%s | ST(GPIO47)=%s | %s | only dashboard PORT1 inspection may enable data/load\n",
    pr1?"HIGH":"LOW",st?"HIGH":"LOW",
    st?"ST HIGH: unexpected for requested VIN2; check supply/MODE/wiring":
       "ST LOW: expected with VIN2 requested; not a fault (output voltage unverified)");
}

// One scan per boot, one address per loop: keep the other component tests live.
// INA219 bus voltage is read only during a manually requested no-load test.
void pollIna219Detection() {
  static uint8_t address=1;
  static uint16_t foundCount=0;
  static uint32_t lastProbe=0;
  if(ina219TestDone) return;
  if(!i2cReady) {
    ina219TestDone=true;
    Serial.println("[INA219] NOT FOUND: shared I2C bus initialization failed.");
    return;
  }
  if(uint32_t(millis()-lastProbe)<10) return;
  lastProbe=millis();
  if(address==1) Serial.println("[I2C] Scanning 0x01-0x7E on SDA17 / SCL18 (shared bus)");
  Wire.beginTransmission(address);
  const uint8_t error=Wire.endTransmission();
  if(error==0) { ++foundCount;Serial.printf("[I2C] FOUND address 0x%02X\n",address); }
  else if(error!=2) Serial.printf("[I2C] Address 0x%02X: bus error %u\n",address,error);
  if(++address<=0x7E) return;
  Serial.printf("[I2C] Scan complete: %u responding address(es).\n",foundCount);
  Serial.println("[Current Limit 5] I2C ACKs are communication evidence only, not board identity or protection verification.");
  Serial.println("[Current Limit 5] Scan completed; nominal volatile limiter setup follows before dashboard inspection is available.");
  // Use the already configured Wire instance; do not assign another bus/pin set.
  ina219Found=ina219Detection.begin(&Wire) && ina219Detection.success();
  ina219TestDone=true;
  Serial.printf("[INA219] %s at 0x40 | communication check; bus-voltage readings available during TEST_LIMITER.\n",
                ina219Found?"FOUND":"NOT FOUND");
  Serial.println("[INA219] Detection alone does not enable load power; USB data remains disabled.");
}

// Other devices sharing SPI
constexpr int RFID_CS = 8;
constexpr int RFID_RST = 7;
constexpr int MAX_CS  = 10;
MFRC522 rfid(RFID_CS, RFID_RST);
bool readerAvailable = false, cardHeld = false;
uint8_t absentPolls = 0;
String lastUid;
uint32_t scanCount = 0;
String rfidDetail = "Waiting for a card response";


WebServer server(80);
bool accessPointReady=false,filesystemReady=false,displayInitialized=false,readerUidVerified=false;
String bootId;
byte readerVersion=0;
uint64_t readerCheckedAtMs=0,lastScanAtMs=0;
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

bool knownReaderVersion(byte version) {
  return version == 0x90 || version == 0x91 || version == 0x92 || version == 0x88 || version == 0x12;
}

void initializeRfid() {
  digitalWrite(TFT_CS, HIGH); digitalWrite(MAX_CS, HIGH);
  rfid.PCD_Init();
  rfid.PCD_AntennaOn();
}

// -1: use the screen's built-in reset circuit
Adafruit_HX8357 tft(&SPI, TFT_CS, TFT_DC, -1);

void deselect(int pin) {
  digitalWrite(pin, HIGH);
  pinMode(pin, OUTPUT);
}

void showLight() {
  digitalWrite(RFID_CS, HIGH); digitalWrite(MAX_CS, HIGH);
  tft.fillRect(20, 120, 440, 58, HX8357_BLACK);
  tft.setCursor(20, 125);
  tft.setTextColor(light.available ? HX8357_WHITE : HX8357_RED);
  tft.setTextSize(light.available ? 3 : 2);
  if (light.available) {
    tft.print(light.lux, 2);
    tft.print(" lux");
  } else tft.print("Sensor unavailable.");
  tft.setCursor(20, 163);
  tft.setTextSize(1);
  tft.print(light.available ? "VEML7700 connected" : "Check 3V3 / SDA17 / SCL18");
}

void showRfid() {
  digitalWrite(RFID_CS, HIGH); digitalWrite(MAX_CS, HIGH);
  tft.fillRect(20, 190, 440, 55, HX8357_BLACK);
  tft.setTextSize(2);
  tft.setTextColor(readerAvailable ? HX8357_CYAN : HX8357_RED);
  tft.setCursor(20, 192);
  tft.print(readerAvailable ? "RFID: scan test" : "RFID: reader unavailable");
  tft.setCursor(20, 217);
  tft.setTextColor(HX8357_WHITE);
  tft.print(lastUid.isEmpty() ? "No card scanned" : "UID: " + lastUid);
  tft.setTextSize(1);
  tft.setTextColor(HX8357_YELLOW);
  tft.setCursor(20, 237);
  tft.print(rfidDetail);
}

void reportCardStatus(const char *phase, MFRC522::StatusCode result) {
  static uint32_t lastReport = 0;
  static int lastResult = -1;
  if (int(result) == lastResult && millis() - lastReport < 2000) return;
  lastResult = int(result); lastReport = millis();
  digitalWrite(TFT_CS, HIGH); digitalWrite(MAX_CS, HIGH);
  const byte antenna = rfid.PCD_ReadRegister(MFRC522::TxControlReg);
  Serial.printf("[RFID] %s: ", phase);
  Serial.print(MFRC522::GetStatusCodeName(result));
  Serial.printf(" | TxControl=0x%02X | antenna-enable=%s\n", antenna, (antenna & 3) == 3 ? "ON" : "OFF");
  rfidDetail = result == MFRC522::STATUS_TIMEOUT ? "No card reply (timeout); antenna/registers in Serial" :
               String(phase) + ": " + String(MFRC522::GetStatusCodeName(result));
  showRfid();
}

void pollRfid() {
  static uint32_t lastCheck = 0, lastPoll = 0, lastStatus = 0;
  const uint32_t now = millis();
  digitalWrite(TFT_CS, HIGH); digitalWrite(MAX_CS, HIGH);
  if (now - lastCheck >= 1000) {
    lastCheck = now;
    byte version = rfid.PCD_ReadRegister(MFRC522::VersionReg);
    bool responding = version != 0x00 && version != 0xFF;
    if (responding && !readerAvailable) {
      initializeRfid();
      version = rfid.PCD_ReadRegister(MFRC522::VersionReg);
      responding = version != 0x00 && version != 0xFF;
    }
    readerVersion=version; readerCheckedAtMs=uptimeMs();
    const bool changed = responding != readerAvailable;
    if (changed) {
      readerAvailable = responding; cardHeld = false; absentPolls = 0; readerUidVerified=false;
      logEvent("reader",responding?"RFID SPI responding; awaiting a card UID":"RFID reader unavailable");
      showRfid();
    }
    if (changed || now - lastStatus >= 5000) {
      lastStatus = now;
      Serial.printf("[RFID] version=0x%02X | %s\n", version,
                    !readerAvailable ? "Reader unavailable; check 3V3 and SPI wires" :
                    readerUidVerified ? "UID reading observed" : knownReaderVersion(version) ? "Known version; scan test active" : "UNRECOGNIZED version; card reading not yet verified");
      if (readerAvailable) {
        const byte mode = rfid.PCD_ReadRegister(MFRC522::ModeReg);
        const byte ask = rfid.PCD_ReadRegister(MFRC522::TxASKReg);
        Serial.printf("[RFID] config read-back: Mode=0x%02X (expect 0x3D), TxASK=0x%02X (expect 0x40) | SPI=%lu Hz\n",
                      mode, ask, (unsigned long)MFRC522_SPICLOCK);
      }
    }
  }
  if (!readerAvailable || now - lastPoll < 120) return;
  lastPoll = now;
  byte atqa[2], length = sizeof(atqa);
  // Match the library's fresh-card REQA sequence; WUPA checks a halted held card.
  rfid.PCD_WriteRegister(MFRC522::TxModeReg, 0x00);
  rfid.PCD_WriteRegister(MFRC522::RxModeReg, 0x00);
  rfid.PCD_WriteRegister(MFRC522::ModWidthReg, 0x26);
  const auto result = cardHeld ? rfid.PICC_WakeupA(atqa, &length) : rfid.PICC_RequestA(atqa, &length);
  if (result == MFRC522::STATUS_TIMEOUT) {
    if (absentPolls < 4) ++absentPolls;
    if (absentPolls >= 4) cardHeld = false;
    reportCardStatus("Card request", result);
    return;
  }
  absentPolls = 0;
  if (result != MFRC522::STATUS_OK && result != MFRC522::STATUS_COLLISION) { reportCardStatus("Card request", result); return; }
  const auto selected = rfid.PICC_Select(&rfid.uid);
  if (selected != MFRC522::STATUS_OK) { reportCardStatus("UID selection", selected); return; }
  String uid;
  for (byte i = 0; i < rfid.uid.size && i < sizeof(rfid.uid.uidByte); ++i) {
    if (i) uid += ' ';
    if (rfid.uid.uidByte[i] < 0x10) uid += '0';
    uid += String(rfid.uid.uidByte[i], HEX);
  }
  uid.toUpperCase();
  const bool fresh = !cardHeld || uid != lastUid;
  cardHeld = true;
  if (fresh) {
    lastUid = uid; ++scanCount; readerUidVerified=true;lastScanAtMs=uptimeMs();
    RgbCardTest::card(rfid.uid.uidByte,rfid.uid.size);
    logEvent("rfid","UID read: "+lastUid+" (identification only)");
    rfidDetail = "UID received; remove card before next tap";
    Serial.printf("[RFID] scan %lu | UID: %s | identification only\n", (unsigned long)scanCount, lastUid.c_str());
  }
  rfid.PICC_HaltA(); rfid.PCD_StopCrypto1();
  if (fresh) showRfid();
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
// See docs/controlled-usb-inspection.md. These are DESIGN values, not calibration.
// ADI USB Battery Charging Overview, Table 1: low-power port 4.40..5.25 V.
// This existing design window is retained for the 500mA test, NOT a calibrated power measurement.
constexpr float INSPECTION_MIN_V=4.40f,INSPECTION_MAX_V=5.25f;
constexpr bool inspectionVoltageInRange(float v) { return v>=INSPECTION_MIN_V && v<=INSPECTION_MAX_V; }
static_assert(inspectionVoltageInRange(4.740f) && !inspectionVoltageInRange(4.399f) && !inspectionVoltageInRange(5.251f),"Low-power voltage-window regression");
#include "inspection_budget.h"
constexpr uint16_t INSPECTION_WIPER=InspectionBudget::WIPER;
constexpr uint32_t INSPECTION_MAX_MS=30000,INSPECTION_ENUM_MS=10000,INSPECTION_RAMP_MS=1500;
// A stage can start later in the same poll, after a slow host initialization.
// Reject stale timestamps instead of turning a negative elapsed time into an
// unsigned multi-billion-millisecond timeout. Durations stay below 2^31 ms.
constexpr bool inspectionDeadlineReached(uint32_t now,uint32_t started,uint32_t duration) {
  return int32_t(now-started)>=0 && uint32_t(now-started)>=duration;
}
static_assert(!inspectionDeadlineReached(77950,77997,10000),"Stale pre-host-init timestamp must not expire a new stage");
static_assert(!inspectionDeadlineReached(78020,77997,10000),"Captured 23ms regression must not time out");
static_assert(inspectionDeadlineReached(87997,77997,10000),"Real 10-second deadline must still expire");
static_assert(!inspectionDeadlineReached(500,0xFFFFF000u,10000) && inspectionDeadlineReached(10000,0xFFFFFF00u,10000),"Deadline must handle millis wrap");
String inspectionState="idle",inspectionReason;
uint64_t inspectionChangedAt=0;
bool inspectionConfigured=false,inspectionConfigurationAttempted=false;
uint16_t inspectionSavedWiper=0;
uint32_t inspectionStartedAt=0,inspectionDataAt=0,inspectionSampleAt=0,inspectionConfigCheckAt=0;
unsigned inspectionStableSamples=0;
float inspectionVoltage=NAN;
float inspectionShuntMv=NAN;
float inspectionCurrentMa=NAN;
uint32_t inspectionPowerSampleAt=0;
bool sampleInspectionPower(const char *phase) {
  inspectionVoltage=ina219Detection.getBusVoltage_V();
  const bool voltageOk=ina219Detection.success() && isfinite(inspectionVoltage);
  inspectionShuntMv=ina219Detection.getShuntVoltage_mV();
  const bool shuntOk=ina219Detection.success() && isfinite(inspectionShuntMv);
  inspectionCurrentMa=ina219Detection.getCurrent_mA();
  const bool currentOk=ina219Detection.success() && isfinite(inspectionCurrentMa);
  if(!voltageOk) inspectionVoltage=NAN;
  if(!shuntOk) inspectionShuntMv=NAN;
  if(!currentOk) inspectionCurrentMa=NAN;
  inspectionPowerSampleAt=millis();
  // Sequential register reads, not an atomic simultaneous electrical capture.
  // Bus voltage is VIN- to GND; shunt voltage is VIN+ minus VIN-.
  Serial.printf("[USB power] %s @%lu ms | bus/VBUS(VIN- to GND)=%s V | shunt(VIN+ minus VIN-)=%s mV | current=%s mA (assumes R100 shunt; NOT bench calibrated) | FLT=%d EN=%d OE=%d\n",
    phase,(unsigned long)inspectionPowerSampleAt,
    voltageOk?String(inspectionVoltage,3).c_str():"unavailable",
    shuntOk?String(inspectionShuntMv,3).c_str():"unavailable",
    currentOk?String(inspectionCurrentMa,3).c_str():"unavailable",
    digitalRead(CURRENT_LIMIT_FLT),digitalRead(LOAD_ENABLE),digitalRead(USB_DISABLE));
  if(!voltageOk || !shuntOk || !currentOk)
    Serial.printf("[USB power] INA219 read failure: bus=%s shunt=%s current=%s\n",
      voltageOk?"OK":"FAILED",shuntOk?"OK":"FAILED",currentOk?"OK":"FAILED");
  return voltageOk && shuntOk && currentOk;
}
String inspectionConfigError="Waiting for I2C and MAX communication diagnostics";
bool readLimiterLive(uint8_t reg,uint16_t &value) {
  Wire.beginTransmission(LimiterReadonly::ADDRESS);
  Wire.write(LimiterReadonly::readCommand(reg));
  if(Wire.endTransmission(false)!=0 || Wire.requestFrom(LimiterReadonly::ADDRESS,uint8_t(2))!=2) return false;
  const uint8_t high=Wire.read(),low=Wire.read();value=((uint16_t(high)<<8)|low)&0x1FF;return true;
}
bool configureInspectionLimiter() {
  LimiterReadonly::holdDisabled();
  uint16_t status,tcon,saved;
  if(!readLimiterLive(5,status) || !readLimiterLive(4,tcon) || !readLimiterLive(2,saved)) { inspectionConfigError="MCP4561 STATUS/TCON/saved-wiper read failed";return false; }
  if((status&0x1F0)!=0x1F0 || status&0x0A || saved>256 || (tcon&15)!=15) {
    inspectionConfigError="MCP4561 busy, wiper locked, invalid data or disconnected TCON terminals; no unlock/settings override attempted";return false;
  }
  inspectionSavedWiper=saved;
  // Only register 0x00 (VOLATILE wiper0). Never address EEPROM for writing.
  Wire.beginTransmission(LimiterReadonly::ADDRESS);Wire.write(uint8_t(0x00));Wire.write(uint8_t(INSPECTION_WIPER));
  if(Wire.endTransmission()!=0) { inspectionConfigError="Volatile nominal-500mA wiper write failed";return false; }
  uint16_t wiper,afterSaved;
  if(!readLimiterLive(0,wiper) || wiper!=INSPECTION_WIPER || !readLimiterLive(2,afterSaved) || afterSaved!=saved) {
    inspectionConfigError="Volatile wiper readback mismatch or saved-wiper readback changed";return false;
  }
  LimiterReadonly::detail="Startup read-only snapshot; current volatile target 239 read back separately. Nominal 500mA NOT bench verified; saved wiper unchanged";
  inspectionConfigError="";
  Serial.printf("[USB inspection] VOLATILE wiper0=%u read back | saved wiper0=%u unchanged | nominal Rlimit=%.1f ohm (~500mA target); NOT bench verified\n",wiper,saved,LimiterReadonly::estimateResistance(wiper));
  return true;
}
void blockInspection(const String &reason,const char *state) {
  const String stopReason=reason;
  // Disconnect USB data before dropping power. Never select PORT2.
  digitalWrite(USB_DISABLE,HIGH);
  digitalWrite(LOAD_ENABLE,LOW);
  digitalWrite(USB_SELECT,LOW);
  inspectionOwnsOutputs=false;
  limiterTesting=false;
  if(limiterTimer) esp_timer_stop(limiterTimer);
  InspectionHost::stop();
  inspectionState=state;inspectionReason=stopReason;inspectionChangedAt=uptimeMs();
  logEvent("usb-inspection",stopReason+" | last VBUS="+(isfinite(inspectionVoltage)?String(inspectionVoltage,3):String("unavailable"))+
    " V; shunt="+(isfinite(inspectionShuntMv)?String(inspectionShuntMv,3):String("unavailable"))+
    " mV; current="+(isfinite(inspectionCurrentMa)?String(inspectionCurrentMa,3):String("unavailable"))+
    " mA; sampledAt="+String(inspectionPowerSampleAt)+" ms; OE HIGH then EN LOW");
}
void requestInspectionStart() {
  if(!requireAdmin()) return;
  if(server.arg("bootId")!=bootId) {
    jsonResponse(409,"{\"error\":\"Stale firmware session; refresh before requesting inspection\"}");return;
  }
  if(inspectionOwnsOutputs) { jsonResponse(409,"{\"error\":\"Inspection already active; deadline not extended\"}");return; }
  if(!ina219TestDone || !LimiterReadonly::attempted || !ina219Found || !Max3421Diagnostic::communicationVerified || !limiterInterruptReady || !limiterTimer) {
    const String why=!Max3421Diagnostic::communicationVerified?Max3421Diagnostic::status:
      !ina219Found?String("INA219 not found"):!limiterInterruptReady?String("FLT interrupt unavailable"):!limiterTimer?String("Shutoff timer unavailable"):inspectionConfigError;
    blockInspection("Inspection prerequisites unavailable: "+why,"blocked_configuration");
    jsonResponse(409,"{\"error\":"+quote(inspectionReason)+"}");return;
  }
  if(digitalRead(CURRENT_LIMIT_FLT)==LOW) {
    blockInspection("Inspection rejected: Current Limit FLT LOW was observed; data disconnected before load power off.","fault");
    jsonResponse(409,"{\"error\":"+quote(inspectionReason)+"}");return;
  }
  // Reverify/reapply the VOLATILE target while both outputs are still disabled.
  inspectionConfigured=configureInspectionLimiter();
  if(!inspectionConfigured) { blockInspection(inspectionConfigError,"blocked_configuration");jsonResponse(409,"{\"error\":"+quote(inspectionReason)+"}");return; }
  limiterFaultLatched=false;limiterExpired=false;inspectionVoltage=NAN;inspectionShuntMv=NAN;inspectionCurrentMa=NAN;inspectionPowerSampleAt=0;
  InspectionHost::vid=InspectionHost::pid=0;InspectionHost::present=false;
  InspectionHost::manufacturer=InspectionHost::product=InspectionHost::serial=InspectionHost::descriptorSummary="";
  inspectionStartedAt=millis();inspectionSampleAt=inspectionStartedAt-100;inspectionStableSamples=0;
  if(esp_timer_start_once(limiterTimer,uint64_t(INSPECTION_MAX_MS)*1000)!=ESP_OK) {
    blockInspection("Could not arm inspection shutoff timer","fault");jsonResponse(500,"{\"error\":"+quote(inspectionReason)+"}");return;
  }
  digitalWrite(USB_SELECT,LOW);digitalWrite(USB_DISABLE,HIGH);
  inspectionOwnsOutputs=true;digitalWrite(LOAD_ENABLE,HIGH);
  if(limiterFaultLatched || digitalRead(CURRENT_LIMIT_FLT)==LOW || limiterExpired) {
    blockInspection("FLT asserted during power enable","fault");jsonResponse(409,"{\"error\":"+quote(inspectionReason)+"}");return;
  }
  inspectionState="checking_power";inspectionReason="EN HIGH, USB data disconnected; checking 4.40-5.25V existing design window and FLT";inspectionChangedAt=uptimeMs();
  logEvent("usb-inspection",inspectionReason);jsonResponse(202,"{\"ok\":true}");
}
void pollInspectionFault() {
  static uint32_t lastStatus=0;
  if(uint32_t(millis()-lastStatus)>=5000) {
    lastStatus=millis();
    Serial.printf("[USB inspection status] %s | %s | EN=%d OE=%d S=%d\n",inspectionState.c_str(),inspectionReason.c_str(),digitalRead(LOAD_ENABLE),digitalRead(USB_DISABLE),digitalRead(USB_SELECT));
  }
  if(!inspectionOwnsOutputs && !Max3421Diagnostic::communicationVerified && Max3421Diagnostic::stage==4 && inspectionReason!=Max3421Diagnostic::status) {
    inspectionState="controller_error";inspectionReason=Max3421Diagnostic::status;inspectionChangedAt=uptimeMs();logEvent("usb-inspection",inspectionReason);
  }
  if(!inspectionConfigurationAttempted && LimiterReadonly::attempted && ina219TestDone && Max3421Diagnostic::communicationVerified) {
    inspectionConfigurationAttempted=true;
    inspectionConfigured=configureInspectionLimiter();
    inspectionState=inspectionConfigured?"ready":"blocked_configuration";
    inspectionReason=inspectionConfigured?"Ready for dashboard Start: volatile nominal 500mA readback matched; NOT bench verified":inspectionConfigError;
    inspectionChangedAt=uptimeMs();logEvent("usb-inspection",inspectionReason);
  }
  if(!inspectionOwnsOutputs) return;
  const uint32_t now=millis();
  if(limiterFaultLatched || digitalRead(CURRENT_LIMIT_FLT)==LOW) { blockInspection("Current Limit FLT LOW observed; data disconnected before power off","fault");return; }
  if(limiterExpired || uint32_t(now-inspectionStartedAt)>=INSPECTION_MAX_MS) { blockInspection("30-second inspection timeout; data disconnected before power off","timeout");return; }
  if(uint32_t(now-inspectionSampleAt)>=100) {
    inspectionSampleAt=now;
    if(!sampleInspectionPower("inspection")) { blockInspection("INA219 bus/shunt/current read failed; see per-register diagnostic; no reading substituted","fault");return; }
    Serial.printf("[USB inspection] INA219 switched VBUS=%.3f V | FLT=%d | existing design window 4.40..5.25 V, NOT calibration\n",inspectionVoltage,digitalRead(CURRENT_LIMIT_FLT));
    if(inspectionVoltage>INSPECTION_MAX_V) { blockInspection("Overvoltage: "+String(inspectionVoltage,3)+" V exceeds 5.25 V DESIGN threshold","fault");return; }
    if(inspectionState=="checking_power") {
      inspectionStableSamples=inspectionVoltage>=INSPECTION_MIN_V?inspectionStableSamples+1:0;
      if(inspectionStableSamples>=3) {
        if(!InspectionHost::begin()) { blockInspection(InspectionHost::failure,"fault");return; }
        if(limiterFaultLatched || limiterExpired || digitalRead(CURRENT_LIMIT_FLT)==LOW) { blockInspection("Fault during USB host startup","fault");return; }
        // Host init took bounded time: use a fresh voltage before connecting data.
        if(!sampleInspectionPower("after host initialization")) {
          blockInspection("INA219 bus/shunt/current read failed after USB host initialization; see per-register diagnostic; no reading substituted","fault");return;
        }
        if(!inspectionVoltageInRange(inspectionVoltage)) {
          blockInspection("VBUS="+String(inspectionVoltage,3)+" V after host initialization; outside 4.40-5.25 V existing design window","fault");return;
        }
        digitalWrite(USB_SELECT,LOW);digitalWrite(USB_DISABLE,LOW);
        if(limiterFaultLatched || limiterExpired || digitalRead(CURRENT_LIMIT_FLT)==LOW) { blockInspection("Fault during USB data enable","fault");return; }
        inspectionDataAt=millis();inspectionConfigCheckAt=inspectionDataAt;inspectionState="enumerating";inspectionChangedAt=uptimeMs();inspectionReason="PORT1 data enabled; enumerating at nominal 500mA; computer access unavailable";
        logEvent("usb-inspection",inspectionReason);
      } else if(uint32_t(now-inspectionStartedAt)>=INSPECTION_RAMP_MS) { blockInspection("VBUS did not reach 4.40-5.25 V existing design window within 1500 ms; last="+String(inspectionVoltage,3)+" V","fault");return; }
    } else if(inspectionVoltage<INSPECTION_MIN_V) { blockInspection("Undervoltage: "+String(inspectionVoltage,3)+" V below 4.40 V existing design threshold (possible 500mA budget/inrush or wiring issue)","fault");return; }
  }
  if(inspectionState=="enumerating" || inspectionState=="enumerated") {
    const uint32_t busNow=millis(); // Refresh after host init may have started this stage.
    if(inspectionDeadlineReached(busNow,inspectionConfigCheckAt,500)) {
      inspectionConfigCheckAt=busNow;uint16_t wiper,tcon;
      if(!readLimiterLive(0,wiper) || wiper!=INSPECTION_WIPER || !readLimiterLive(4,tcon) || (tcon&15)!=15) { inspectionConfigured=false;blockInspection("Limiter volatile setting or TCON readback changed/lost","fault");return; }
    }
    InspectionHost::poll();
    if(!InspectionHost::failure.isEmpty()) { blockInspection(InspectionHost::failure,"failed");return; }
    if(limiterFaultLatched || limiterExpired || digitalRead(CURRENT_LIMIT_FLT)==LOW) { blockInspection("Fault during USB polling","fault");return; }
    if(inspectionState=="enumerating" && InspectionHost::present) {
      inspectionState="enumerated";inspectionReason=InspectionHost::descriptorSummary+"; inspection only, no computer access";inspectionChangedAt=uptimeMs();logEvent("usb-inspection",inspectionReason);
    } else if(inspectionState=="enumerating" && inspectionDeadlineReached(millis(),inspectionDataAt,INSPECTION_ENUM_MS)) blockInspection(InspectionHost::timeoutReason(),"timeout");
  }
}
void requestInspectionStop() {
  if(!requireAdmin()) return;
  blockInspection("Inspection stopped by dashboard administrator; USB data disconnected, load disabled.","stopped");
  jsonResponse(200,"{\"ok\":true}");
}
String sessionJson() { return "{\"username\":" + quote(DASHBOARD_USERNAME) + ",\"role\":\"admin\"}"; }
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
}void serveDashboard() {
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
}String benchStateJson() {
  const uint64_t now=uptimeMs();
  const bool lightValid=light.available && isfinite(light.lux) && now-light.sampledAtMs<=1500;
  const bool dashboardReady=filesystemReady && LittleFS.exists("/index.html") && LittleFS.exists("/dashboard.csp");
  String out; out.reserve(10000);
  out="{\"benchMode\":true,\"bootId\":"+quote(bootId)+",\"uptimeMs\":"+number(now)+",\"registryRevision\":0";
  out+=",\"inspection\":{\"implemented\":true,\"active\":"+String(inspectionOwnsOutputs?"true":"false")+",\"state\":"+quote(inspectionState)+",\"reason\":"+quote(inspectionReason)+
    ",\"limiterConfigurationVerified\":false,\"voltageCriteriaVerified\":false,\"controllerVerified\":"+String(Max3421Diagnostic::communicationVerified?"true":"false")+
    ",\"limiterReadbackMatched\":"+String(inspectionConfigured?"true":"false")+",\"nominalCurrentMa\":"+String(InspectionBudget::MILLIAMPS)+",\"volatileWiper\":"+String(INSPECTION_WIPER)+",\"voltageMinDesign\":"+String(INSPECTION_MIN_V,2)+",\"voltageMaxDesign\":"+String(INSPECTION_MAX_V,2)+",\"voltage\":"+(isfinite(inspectionVoltage)?String(inspectionVoltage,3):String("null"))+
    ",\"currentMa\":"+(isfinite(inspectionCurrentMa)?String(inspectionCurrentMa,3):String("null"))+",\"powerSampledAtMs\":"+String(inspectionPowerSampleAt)+",\"vid\":"+(InspectionHost::vid?String(InspectionHost::vid):String("null"))+",\"pid\":"+(InspectionHost::vid?String(InspectionHost::pid):String("null"))+
    ",\"manufacturer\":"+quote(InspectionHost::manufacturer)+",\"product\":"+quote(InspectionHost::product)+",\"serial\":"+quote(InspectionHost::serial)+",\"descriptors\":"+quote(InspectionHost::descriptorSummary)+
    ",\"busDiagnostics\":"+quote(InspectionHost::busSummary)+
    ",\"controllerRevision\":"+String(Max3421Diagnostic::revision)+",\"changedAtMs\":"+number(inspectionChangedAt)+
    ",\"oeHigh\":"+String(digitalRead(USB_DISABLE)==HIGH?"true":"false")+",\"selectLow\":"+String(digitalRead(USB_SELECT)==LOW?"true":"false")+
    ",\"enLow\":"+String(digitalRead(LOAD_ENABLE)==LOW?"true":"false")+",\"fltHigh\":"+String(digitalRead(CURRENT_LIMIT_FLT)==HIGH?"true":"false")+",\"computerAccess\":false}";
  out+=",\"limiterReadOnly\":{\"attempted\":"+String(LimiterReadonly::attempted?"true":"false")+",\"readbackValid\":"+String(LimiterReadonly::valid?"true":"false")+
    ",\"verified\":false,\"detail\":"+quote(LimiterReadonly::detail)+",\"raw\":[";
  for(unsigned i=0;i<4;++i) { if(i) out+=',';out+=LimiterReadonly::readOk[i]?String(LimiterReadonly::raw[i]):String("null"); }
  out+="],\"nominalResistanceOhm\":"+(isfinite(LimiterReadonly::nominalResistance)?String(LimiterReadonly::nominalResistance,1):String("null"))+
    ",\"nominalCurrentEstimateA\":"+(isfinite(LimiterReadonly::nominalAmps)?String(LimiterReadonly::nominalAmps,3):String("null"))+"}";
  out+=",\"demo\":{\"blinkEnabled\":false},\"reader\":{\"ready\":"+String(readerAvailable?"true":"false")+
    ",\"version\":"+String(readerVersion)+",\"checkedAtMs\":"+number(readerCheckedAtMs)+",\"cardReadVerified\":"+String(readerUidVerified?"true":"false")+",\"detail\":"+quote(rfidDetail)+"}";
  out+=",\"card\":{\"sequence\":"+String(scanCount)+",\"uid\":"+quote(lastUid)+",\"name\":"+quote(RgbCardTest::name)+",\"role\":"+quote(RgbCardTest::role)+",\"result\":"+
    quote(RgbCardTest::result)+",\"scannedAtMs\":"+(lastScanAtMs?number(lastScanAtMs):String("null"))+",\"colour\":"+quote(RgbCardTest::colour)+"}";
  out+=",\"display\":{\"driverInitialized\":"+String(displayInitialized?"true":"false")+",\"panelVerified\":false,\"controller\":\"HX8357D\",\"width\":480,\"height\":320}";
  out+=",\"rgb\":{\"implemented\":true,\"pin\":42,\"ledCount\":16,\"brightness\":20,\"rolesLoaded\":"+String(RgbCardTest::rolesLoaded?"true":"false")+",\"colour\":"+quote(RgbCardTest::colour)+",\"reason\":"+quote(RgbCardTest::reason)+",\"scanning\":"+String(RgbCardTest::pending?"true":"false")+"}";
  out+=",\"usb\":{\"state\":\"not_implemented\",\"requestId\":0,\"switchInserted\":false,\"routingIntegrated\":false,\"powerIntegrated\":false}";
  out+=",\"usbHost\":{\"implemented\":true,\"ready\":"+String(InspectionHost::ready?"true":"false")+",\"present\":"+String(inspectionOwnsOutputs && InspectionHost::present?"true":"false")+
    ",\"identified\":"+String(inspectionOwnsOutputs && InspectionHost::present?"true":"false")+",\"vid\":"+String(InspectionHost::vid)+",\"pid\":"+String(InspectionHost::pid)+
    ",\"identity\":"+quote(InspectionHost::descriptorSummary)+",\"manufacturer\":"+quote(InspectionHost::manufacturer)+",\"product\":"+quote(InspectionHost::product)+",\"serial\":"+quote(InspectionHost::serial)+
    ",\"approved\":false,\"accessGranted\":false,\"vbusVerified\":null,\"status\":"+quote(inspectionReason)+"}";
  out+=",\"speaker\":{\"implemented\":false,\"pwmReady\":false,\"playing\":false,\"busy\":false,\"state\":\"not_implemented\",\"selected\":\"\",\"error\":\"Not implemented in current test\",\"files\":[]}";
  out+=",\"sensors\":{\"integrated\":true,\"lightIntegrated\":true,\"powerIntegrated\":false,\"powerConnected\":false,\"voltage\":null,\"current\":null,\"power\":null,\"powerSampleId\":0,\"powerSampledAtMs\":null";
  out+=",\"lightConnected\":"+String(lightValid?"true":"false")+",\"lux\":"+(lightValid?String(light.lux,2):String("null"));
  out+=",\"lightSampleId\":"+String(light.sampleId)+",\"lightSampledAtMs\":"+(lightValid?number(light.sampledAtMs):String("null"))+"}";
  out+=",\"components\":[";
  unsigned count=0;
  auto component=[&](const char *id,const char *name,bool implemented,const char *status,const String &detail) {
    if(count++) out+=',';
    out+="{\"id\":"+quote(id)+",\"name\":"+quote(name)+",\"implemented\":"+String(implemented?"true":"false")+
      ",\"status\":"+quote(status)+",\"detail\":"+quote(detail)+"}";
  };
  component("light","VEML7700 enclosure light",true,lightValid?"Working":"Unavailable",lightValid?String(light.lux,2)+" lux; shared TFT/Serial sample":"No valid current sample; check SDA17 / SCL18 / 3V3");
  component("rfid","MFRC522 UID reading",true,!readerAvailable?"Unavailable":readerUidVerified?"Working":"Unverified",!readerAvailable?"Reader not responding":readerUidVerified?"UID received this connection; no USB permission granted":"SPI response only; tap a compatible card to verify reading");
  component("tft","HX8357D display",true,displayInitialized?"Output active":"Unavailable","Driver initialized; physical screen feedback is not wired");
  component("wifi","ESP32 Wi-Fi AP",true,accessPointReady?"Working":"Unavailable","Local AP; no laptop server or Internet needed");
  component("dashboard","Wi-Fi dashboard",true,dashboardReady?"Working":"Unavailable",dashboardReady?"Read-only authenticated live telemetry":"Upload LittleFS; auto-format is disabled");
  component("rgb","NeoPixel ring",true,"Output active",RgbCardTest::colour+"; GPIO42 / 16 pixels; "+RgbCardTest::reason+"; physical output unverified");
  component("usb","MAX3421E controlled inspection",true,inspectionState.c_str(),inspectionReason);
  const char *future[][2]={{"power","INA219 voltage / current"},{"routing","Computer USB passthrough"},
    {"authorization","USB authorization"},{"cards","RFID role management"},{"audio","Speaker playback"},{"protection","Tamper / electrical cutoff"},{"source","TPS2116 power-source monitoring"}};
  for(const auto &feature:future) component(feature[0],feature[1],false,"Not implemented","Not active in the current incremental test; saved project files remain preserved");
  out+="],\"log\":[";
  for(size_t i=0;i<eventSize;++i) {
    const auto &event=events[(eventHead+EVENT_COUNT-eventSize+i)%EVENT_COUNT];
    if(i) out+=',';
    out+="{\"id\":"+String(event.id)+",\"atMs\":"+number(event.ms)+",\"kind\":"+quote(event.kind)+",\"message\":"+quote(event.message)+"}";
  }
  return out+"]}";
}

void beginDashboard() {
  Serial.println("[web] mounting existing LittleFS; no formatting");
  filesystemReady=LittleFS.begin(false);
  logEvent("dashboard",filesystemReady?"LittleFS mounted; live TFT/light/RFID dashboard enabled":"LittleFS unavailable; upload filesystem");
  const char *headers[]={"Cookie","Origin","Sec-Fetch-Site","Accept-Encoding","X-ZeroTrustUSB-Request"};
  server.collectHeaders(headers,5);
  server.on("/",HTTP_GET,serveDashboard); server.on("/index.html",HTTP_GET,serveDashboard);
  server.on("/api/login",HTTP_POST,loginDashboard);
  server.on("/api/session",HTTP_GET,[]() { if(requireAdmin()) jsonResponse(200,sessionJson()); });
  server.on("/api/state",HTTP_GET,[]() { if(requireAdmin()) jsonResponse(200,benchStateJson()); });
  server.on("/api/inspection/start",HTTP_POST,requestInspectionStart);
  server.on("/api/inspection/stop",HTTP_POST,requestInspectionStop);
  server.on("/api/cards",HTTP_GET,[]() {
    if(requireAdmin()) jsonResponse(200,"{\"editable\":false,\"loaded\":false,\"revision\":0,\"cards\":[],\"status\":\"Role management not implemented in current test; stored records untouched\"}");
  });
  server.on("/api/logout",HTTP_POST,[]() {
    if(!requireAdmin()) return;
    auto *session=currentSession();session->token="";session->admin=false;
    server.sendHeader("Set-Cookie","ztusb_session=; Path=/; HttpOnly; SameSite=Strict; Max-Age=0");
    jsonResponse(200,"{\"ok\":true}");
  });
  server.on("/health",HTTP_GET,[]() {
    const bool pageReady=filesystemReady && LittleFS.exists("/index.html") && LittleFS.exists("/dashboard.csp");
    jsonResponse(pageReady?200:503,"{\"benchMode\":true,\"filesystemReady\":"+String(filesystemReady?"true":"false")+",\"dashboardReady\":"+String(pageReady?"true":"false")+"}");
  });
  server.onNotFound([]() {
    if(server.uri().startsWith("/api/")) {
      if(!requireAdmin()) return;
      jsonResponse(501,"{\"error\":\"Not implemented in the current TFT/light/RFID test\"}");return;
    }
    securityHeaders();server.send(404,"text/plain","Not found");
  });
  if(accessPointReady) server.begin();
}

void setup() {
  beginCurrentLimitTest();
  Serial.begin(115200);
  blockInspection("Startup: PORT1 selected, data disconnected and EN LOW. Waiting for nominal volatile limiter setup.","idle");
  Serial.println("[Current Limit 5] Shared SDA17/SCL18 scan scheduled; EN48 LOW, FLT1 INPUT_PULLUP; onboard GPIO48 RGB driver inactive.");
  Serial.printf("[TEST_LIMITER] FLT interrupt: %s | shutoff timer: %s\n",limiterInterruptReady?"READY":"FAILED",limiterTimer?"READY":"FAILED");
  Serial.println("[USB inspection] EN48 starts LOW; only authenticated dashboard Start can enable PORT1 inspection. TEST_LIMITER disabled.");
  beginTps2116Test(); // Disable downstream paths before requesting the source.
  bootId=String(esp_random(),HEX);
  pinMode(16,OUTPUT);digitalWrite(16,LOW); // Speaker disabled; no audio driver runs.
  RgbCardTest::begin();
  startAccessPoint();
  delay(1500);

  deselect(TFT_CS);
  deselect(RFID_CS);
  deselect(MAX_CS);

  SPI.begin(SPI_SCK, SPI_MISO, SPI_MOSI, TFT_CS);
  Max3421Diagnostic::begin();

  tft.begin(HX8357D);
  tft.setRotation(1);  // Landscape: 480 x 320
  tft.fillScreen(HX8357_BLACK);
  tft.setTextWrap(false);

  tft.fillRect(0, 0, 480, 55, HX8357_BLUE);
  tft.setTextColor(HX8357_WHITE);
  tft.setTextSize(3);
  tft.setCursor(20, 16);
  tft.print("ZeroTrustUSB");

  tft.setTextColor(HX8357_GREEN);
  tft.setTextSize(2);
  tft.setCursor(20, 80);
  tft.print("DISPLAY / LIGHT / RFID / RGB");

  tft.setTextColor(HX8357_WHITE);
  tft.setTextSize(2);

  tft.setCursor(20, 100);
  tft.print("Enclosure light");
  showLight();

  tft.drawFastHLine(20, 250, 440, HX8357_BLUE);
  displayInitialized=true;

  Serial.println("Display started.");
  i2cReady = Wire.begin(I2C_SDA, I2C_SCL, 100000);
  Wire.setTimeOut(20);
  Serial.println(i2cReady ? "VEML7700: waiting at 0x10 on SDA17 / SCL18." :
                           "VEML7700: I2C initialization failed.");
  digitalWrite(TFT_CS, HIGH); digitalWrite(MAX_CS, HIGH);
  initializeRfid();
  const byte version = rfid.PCD_ReadRegister(MFRC522::VersionReg);
  readerAvailable = version != 0x00 && version != 0xFF;
  readerVersion=version;readerCheckedAtMs=uptimeMs();
  Serial.printf("[RFID] CS8 RST7 SCK12 MOSI11 MISO13 | version=0x%02X | %s\n", version,
                !readerAvailable ? "Reader unavailable; check wiring" :
                knownReaderVersion(version) ? "Known version; scan test active" : "UNRECOGNIZED version; card reading unverified");
  showRfid();
  beginDashboard();
  Serial.println("[web] ready: connect to the configured AP and open http://192.168.4.1/");
}

void loop() {
  pollCurrentLimitTest();
  pollInspectionFault();
  pollLimiterCommand();
  serviceLimiterTest();
  pollLimiterVoltage();
  pollTps2116Test();
  pollAccessPoint();
  pollRfid();
  Max3421Diagnostic::poll();
  pollIna219Detection();
  LimiterReadonly::poll(i2cReady,ina219TestDone);
  if(RgbCardTest::poll()) {
    logEvent("rgb",RgbCardTest::reason);
    rfidDetail=RgbCardTest::reason;
    showRfid();
  }
  const uint32_t now = millis();
  if (i2cReady && light.poll(now, uptimeMs())) {
    if (light.available) Serial.printf("Enclosure light: %.2f lux | VEML7700 connected\n", light.lux);
    else Serial.println("Enclosure light: Sensor unavailable.");
    static bool wasAvailable=false;
    if(wasAvailable!=light.available) { wasAvailable=light.available;logEvent("light",light.available?"VEML7700 valid readings available":"VEML7700 sensor unavailable"); }
    showLight();
  }
  server.handleClient();
  static uint32_t previousSecond = UINT32_MAX;
  uint32_t seconds = millis() / 1000;

  if (seconds != previousSecond) {
    previousSecond = seconds;

    digitalWrite(RFID_CS, HIGH); digitalWrite(MAX_CS, HIGH);
    tft.fillRect(20, 270, 440, 30, HX8357_BLACK);
    tft.setTextColor(HX8357_YELLOW);
    tft.setTextSize(2);
    tft.setCursor(20, 275);
    if(InspectionHost::vid) {
      char label[45];snprintf(label,sizeof(label),"USB %04X:%04X %s",InspectionHost::vid,InspectionHost::pid,inspectionState.c_str());tft.print(label);
    } else { tft.print("USB: ");tft.print(inspectionState); }
  }

  serviceLimiterTest();
  delay(10);
}
