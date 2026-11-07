// ZeroTrustUSB: developed with ChatGPT assistance.
// One-shot startup PORT2 test plus Serial controls. No TPS2116 or authorization.
#include <Arduino.h>
#include <Wire.h>
#include <SPI.h>
#include <Adafruit_INA219.h>
#include <math.h>
#include <esp_timer.h>
#include <esp_intr_alloc.h>
#include <driver/gpio.h>
#include <soc/gpio_struct.h>
#include "usb_switch_pins.h"
#include "inspection_budget.h"
#include "max3421_diagnostic.h"
#include "usb_inspection_host.h"

namespace {
constexpr uint8_t EN=48,FLT=1,INA_ADDRESS=0x40,POT_ADDRESS=0x2F;
constexpr uint8_t OE=UsbSwitchPins::OE,S=UsbSwitchPins::S;
// Experimental stop thresholds, not USB certification or device voltage ratings.
constexpr float MIN_V=4.40f,MAX_V=5.40f;
constexpr uint32_t RAMP_MS=1500,ENUM_MS=10000,SESSION_MS=30000,SAMPLE_MS=100;
constexpr uint32_t POWER_OFF_MS=1000;
constexpr uint32_t AUTO_PORT2_AT_MS=10000;
constexpr bool inRange(float v) { return v>=MIN_V && v<=MAX_V; }
static_assert(inRange(4.40f) && inRange(5.27f) && inRange(5.40f) &&
  !inRange(5.401f) && !inRange(4.399f), "Diagnostic voltage boundaries");
constexpr bool elapsed(uint32_t now,uint32_t start,uint32_t duration) {
  return int32_t(now-start)>=0 && uint32_t(now-start)>=duration;
}
static_assert(!elapsed(77950,77997,10000) && elapsed(87997,77997,10000),
  "Host init must not create an immediate wrapped timeout");

enum class State {Stopped,PowerOff,PowerRamp,Enumerating,Enumerated,Port2Active};
enum class Route {Port1,Port2};
Route requestedRoute=Route::Port1;
State state=State::Stopped;
Adafruit_INA219 ina219(INA_ADDRESS);
esp_timer_handle_t sessionTimer=nullptr;
volatile bool faultSeen=false,deadlineExpired=false;
bool i2cReady=false,inaReady=false,interruptReady=false,hostAttempted=false;
uint32_t startAt=0,rampAt=0,dataAt=0,sampleAt=0,configAt=0,statusAt=0;
unsigned stableSamples=0;
float lastVoltage=NAN;
uint32_t voltageAt=0;
String stopReason="Startup: inspection stopped; EN LOW, OE HIGH, S LOW";
char command[40]={};
size_t commandLength=0;
bool discardCommand=false;
bool autoPort2Consumed=false;
uint32_t lastCountdown=UINT32_MAX;

bool running() { return state!=State::Stopped; }
const char *stateName() {
  switch(state) {
    case State::PowerOff:return "port2_power_cycle_off";
    case State::PowerRamp:return "checking_power";
    case State::Enumerating:return "enumerating";
    case State::Enumerated:return "enumerated";
    case State::Port2Active:return "port2_data_enabled_unverified";
    default:return "stopped";
  }
}
void IRAM_ATTR cutOutputs() {
  GPIO.out_w1ts=uint32_t(1)<<OE;           // Data off FIRST.
  GPIO.out1_w1tc.val=uint32_t(1)<<(EN-32); // Then load power off.
}
void IRAM_ATTR faultISR(void *) { cutOutputs();faultSeen=true; }
void deadlineCallback(void *) { cutOutputs();deadlineExpired=true; }
void outputsOff() {
  digitalWrite(OE,HIGH);
  digitalWrite(EN,LOW);
  digitalWrite(S,LOW);
}
void printStatus() {
  Serial.printf("[inspection] %s | EN48=%s OE14=%s S15=%s FLT1=%s | %s | last bus=%s V @%lu ms\n",
    stateName(),digitalRead(EN)?"HIGH":"LOW",digitalRead(OE)?"HIGH":"LOW",
    digitalRead(S)?"HIGH":"LOW",digitalRead(FLT)?"HIGH":"LOW",stopReason.c_str(),
    isfinite(lastVoltage)?String(lastVoltage,3).c_str():"unavailable",(unsigned long)voltageAt);
}
void stopInspection(const String &reason) {
  outputsOff();
  // STOP or an early failure also cancels a pending startup attempt.
  if(!autoPort2Consumed) Serial.println("[auto PORT2] Pending startup test cancelled; no automatic retry");
  autoPort2Consumed=true;
  const String savedReason=reason; // Host deinit may update its callback state.
  state=State::Stopped;
  if(sessionTimer) esp_timer_stop(sessionTimer);
  if(hostAttempted) { InspectionHost::stop();hostAttempted=false; }
  stopReason=savedReason;
  Serial.printf("[inspection STOP] %s | OE HIGH then EN LOW; S LOW (PORT1 parked, data disabled)\n",stopReason.c_str());
  printStatus();
}
bool safety() {
  if(!running()) return false;
  if(faultSeen || digitalRead(FLT)==LOW) {
    stopInspection("FAULT: Current Limit FLT LOW observed (latched)");return false;
  }
  if(deadlineExpired || elapsed(millis(),startAt,SESSION_MS)) {
    stopInspection("TIMEOUT: 30-second manual test deadline");return false;
  }
  return true;
}
bool readPot(uint8_t reg,uint16_t &value) {
  if(reg!=0 && reg!=2 && reg!=4 && reg!=5) return false;
  Wire.beginTransmission(POT_ADDRESS);
  Wire.write(uint8_t((reg<<4)|0x0C)); // READ opcode, including NV reads.
  const uint8_t error=Wire.endTransmission(false);
  if(error) {
    Serial.printf("[limiter] READ reg0x%02X I2C error=%u\n",reg,error);return false;
  }
  const size_t count=Wire.requestFrom(POT_ADDRESS,uint8_t(2));
  if(count!=2) {
    Serial.printf("[limiter] READ reg0x%02X short read: %u/2 bytes\n",reg,unsigned(count));
    while(Wire.available()) Wire.read();
    return false;
  }
  const uint8_t hi=Wire.read(),lo=Wire.read();
  value=((uint16_t(hi)<<8)|lo)&0x1FF;
  return true;
}
bool validPotStatus(uint16_t value) { return (value&0x1F0)==0x1F0 && !(value&0x0A); }
bool configureCurrentLimit() {
  outputsOff();
  uint16_t status,tcon,saved,wiper,afterSaved,afterTcon,afterStatus;
  if(!readPot(5,status) || !readPot(4,tcon) || !readPot(2,saved)) return false;
  Serial.printf("[limiter] BEFORE: STATUS=0x%03X TCON=0x%03X NV wiper=%u\n",status,tcon,saved);
  if(!validPotStatus(status) || (tcon&0x0F)!=0x0F || saved>256) {
    Serial.println("[limiter] Unsuitable STATUS/TCON/NV range; no unlock or TCON override");return false;
  }
  // Only volatile wiper0 register0x00 is written. Never EEPROM/TCON/status.
  Wire.beginTransmission(POT_ADDRESS);
  Wire.write(uint8_t(0x00));
  Wire.write(uint8_t(InspectionBudget::WIPER));
  const uint8_t error=Wire.endTransmission();
  if(error) { Serial.printf("[limiter] Volatile write failed: I2C error=%u\n",error);return false; }
  if(!readPot(0,wiper) || !readPot(2,afterSaved) || !readPot(4,afterTcon) || !readPot(5,afterStatus)) return false;
  if(wiper!=InspectionBudget::WIPER || afterSaved!=saved || afterTcon!=tcon || !validPotStatus(afterStatus)) {
    Serial.printf("[limiter] Readback mismatch: volatile=%u expected=%u NV=%u expected=%u TCON=0x%03X STATUS=0x%03X\n",
      wiper,InspectionBudget::WIPER,afterSaved,saved,afterTcon,afterStatus);return false;
  }
  Serial.printf("[limiter] VERIFIED REGISTER READBACK: volatile=%u (0x%02X), NV=%u unchanged | nominal %u mA | Rlimit model=%.3f ohm; NOT bench verified\n",
    wiper,wiper,afterSaved,InspectionBudget::MILLIAMPS,InspectionBudget::resistance(wiper));
  return true;
}
void probeIna219() {
  outputsOff();
  if(!i2cReady) { inaReady=false;Serial.println("[INA219] unavailable: I2C initialization failed");return; }
  Wire.beginTransmission(INA_ADDRESS);
  const uint8_t error=Wire.endTransmission();
  inaReady=error==0 && ina219.begin(&Wire) && ina219.success();
  Serial.printf("[INA219] %s at0x40 | I2C status=%u | SDA17 SCL18 100kHz\n",
    inaReady?"FOUND / initialization OK":"NOT FOUND / initialization failed",error);
}
bool sampleVoltage(const char *phase) {
  if(!inaReady) { lastVoltage=NAN;return false; }
  lastVoltage=ina219.getBusVoltage_V();
  voltageAt=millis();
  if(!ina219.success() || !isfinite(lastVoltage)) {
    lastVoltage=NAN;inaReady=false;
    Serial.printf("[power] %s: INA219 read FAILED; no zero substituted\n",phase);return false;
  }
  Serial.printf("[power] %s @%lu ms | bus(VIN- to GND)=%.3f V | FLT1=%s EN48=%s OE14=%s\n",
    phase,(unsigned long)voltageAt,lastVoltage,digitalRead(FLT)?"HIGH":"LOW",
    digitalRead(EN)?"HIGH":"LOW",digitalRead(OE)?"HIGH":"LOW");
  return true;
}
bool checkUpper() {
  if(lastVoltage>MAX_V) {
    stopInspection("OVERVOLTAGE: "+String(lastVoltage,3)+" V exceeds 5.40 V diagnostic cutoff");return false;
  }
  return true;
}
void reportVoltageLimits() {
  // Datasheet review of the stated wiring, not physical rail verification.
  // Sources and unresolved whole-board/device ratings: docs/usb-input-voltage-audit.md.
  Serial.println("[voltage audit] Stated wiring only; 5.40 V cutoff is NOT a certified safe supply rating.");
  Serial.println("[voltage audit] Current Limit 5: MIC2099 VIN operating 2.5..5.5 V; MCP4561 VDD max operating 5.5 V (logic supplied 3.3 V).");
  Serial.println("[voltage audit] INA219: sense inputs 0..26 V; VCC operating 3..5.5 V (supplied 3.3 V).");
  Serial.println("[voltage audit] TS3USB30 #5871: schematic AP2127K-3.3 input operating 2.5..6 V; internal TS3USB30 VCC 3.0..4.3 V, BELOW 5.40 V; must stay regulated at 3.3 V.");
  Serial.println("[voltage audit] MAX3421E VCC 3.0..3.6 V, VL 1.4..3.6 V; ESP32-S3 supply max operating 3.6 V: BELOW 5.40 V; never connect these logic rails to VBUS.");
  Serial.println("[voltage audit] MAX FeatherWing 5V pin is boost ENABLE, not a power input. External backfeed into its USB/boost output is NOT verified.");
  Serial.println("[voltage audit] USB reference operating ceiling 5.25 V is BELOW 5.40 V. Attached device and complete breakout/capacitor ratings above 5.25 V are UNVERIFIED.");
  Serial.println("[voltage audit] Only listed inspection boards reviewed; TPS removed. No inference that a 5.27 V adapter is compliant, calibrated, or safe for every USB device.");
}
void startInspection(Route route=Route::Port1) {
  // An explicit manual start consumes the pending auto attempt as well.
  autoPort2Consumed=true;
  if(running()) {
    if(route==Route::Port2 && requestedRoute==Route::Port1)
      stopInspection("Manual TEST_PORT2: ending PORT1 inspection before handover");
    else { Serial.println("[inspection] Already active; deadline NOT extended; STOP first to change route");return; }
  }
  outputsOff();
  // Stop the host before changing S. Never poll the MAX host on PORT2.
  InspectionHost::stop();hostAttempted=false;
  requestedRoute=route;
  reportVoltageLimits(); // Always report the rail limits before any power/data enable.
  if(!interruptReady || !sessionTimer) { stopInspection("BLOCKED: FLT interrupt/session timer unavailable");return; }
  if(Max3421Diagnostic::stage<4) {
    stopInspection("BLOCKED: wait for MAX startup diagnostic to finish");return;
  }
  if(route==Route::Port1 && !Max3421Diagnostic::communicationVerified) {
    stopInspection("BLOCKED: "+Max3421Diagnostic::status);return;
  }
  if(!inaReady) probeIna219();
  if(!sampleVoltage("before power enable")) { stopInspection("BLOCKED: INA219 unavailable/read failed");return; }
  if(!checkUpper()) return; // Even with EN LOW, report unexpected high/backfed VBUS.
  if(digitalRead(FLT)==LOW) { stopInspection("BLOCKED: FLT LOW before Start");return; }
  if(!configureCurrentLimit()) { stopInspection("BLOCKED: physical limiter configuration/readback failed");return; }
  if(digitalRead(FLT)==LOW) { stopInspection("BLOCKED: FLT LOW after limiter configuration");return; }
  faultSeen=false;deadlineExpired=false;
  if(esp_timer_start_once(sessionTimer,uint64_t(SESSION_MS)*1000)!=ESP_OK) {
    stopInspection("BLOCKED: could not arm session shutoff timer");return;
  }
  startAt=millis();rampAt=startAt;sampleAt=startAt-SAMPLE_MS;configAt=startAt;stableSamples=0;
  if(route==Route::Port2) {
    // Break data and power before selecting the other host. Fixed off time is
    // not proof of complete VBUS discharge; log the actual INA219 samples.
    digitalWrite(S,HIGH);
    state=State::PowerOff;
    stopReason="TEST_PORT2: MAX host stopped; S HIGH; OE HIGH, EN LOW for 1000 ms power cycle";
  } else {
    state=State::PowerRamp;stopReason="PORT1: EN enabled; OE remains HIGH during voltage checks";
    digitalWrite(EN,HIGH);
  }
  if(safety()) { Serial.println("[inspection] "+stopReason);printStatus(); }
}
void serviceAutoPort2() {
  if(autoPort2Consumed) return;
  const uint32_t now=millis();
  if(now>=AUTO_PORT2_AT_MS) {
    // Consume BEFORE starting: rejected starts, faults and timeouts never retry.
    autoPort2Consumed=true;
    Serial.printf("[auto PORT2] @%lu ms: one startup attempt; no automatic repeat this boot\n",(unsigned long)now);
    startInspection(Route::Port2);
    return;
  }
  const uint32_t seconds=(AUTO_PORT2_AT_MS-now+999)/1000;
  if(seconds!=lastCountdown) {
    lastCountdown=seconds;
    Serial.printf("[auto PORT2] Starts in %lu s | EN48=%s OE14=%s S15=%s | STOP cancels\n",
      (unsigned long)seconds,digitalRead(EN)?"HIGH":"LOW",
      digitalRead(OE)?"HIGH":"LOW",digitalRead(S)?"HIGH":"LOW");
  }
}
void pollInspection() {
  if(!safety()) return;
  const uint32_t now=millis();
  if(uint32_t(now-sampleAt)>=SAMPLE_MS) {
    sampleAt=now;
    if(!sampleVoltage("inspection")) { stopInspection("FAULT: INA219 bus-voltage read failed");return; }
    if(!safety() || !checkUpper()) return;
    if(state==State::PowerOff) {
      if(elapsed(millis(),startAt,POWER_OFF_MS)) {
        state=State::PowerRamp;rampAt=millis();stableSamples=0;
        digitalWrite(EN,HIGH);
        if(!safety()) return;
        stopReason="PORT2: EN HIGH; OE HIGH while checking voltage before computer data enable";
        Serial.println("[inspection] "+stopReason);printStatus();
      }
    } else if(state==State::PowerRamp) {
      stableSamples=inRange(lastVoltage)?stableSamples+1:0;
      if(stableSamples>=3) {
        if(requestedRoute==Route::Port2) {
          // Computer is now the only host. ESP32 cannot observe its enumeration.
          if(InspectionHost::ready) { stopInspection("FAULT: MAX host unexpectedly active during PORT2 handover");return; }
          digitalWrite(S,HIGH);digitalWrite(OE,LOW);
          if(!safety()) return;
          dataAt=millis();state=State::Port2Active;
          stopReason="PORT2 data enabled: computer must enumerate; success/VID/PID NOT observable here; manual test, NOT authorization";
          Serial.println("[inspection] "+stopReason);printStatus();
          return;
        }
        hostAttempted=true;
        if(!InspectionHost::begin()) { stopInspection("HOST INIT FAILED: "+InspectionHost::failure);return; }
        if(!safety()) return;
        if(!sampleVoltage("after host initialization")) { stopInspection("FAULT: INA219 read failed after host init");return; }
        if(!safety() || !checkUpper()) return;
        if(!inRange(lastVoltage)) {
          stopInspection("UNDERVOLTAGE after host init: "+String(lastVoltage,3)+" V below 4.40 V");return;
        }
        digitalWrite(S,LOW);digitalWrite(OE,LOW);
        if(!safety()) return;
        dataAt=millis();configAt=dataAt;state=State::Enumerating;
        stopReason="PORT1 enumerating; computer PORT2 disconnected";
        Serial.println("[inspection] "+stopReason);
      } else if(elapsed(millis(),rampAt,RAMP_MS)) {
        stopInspection("UNDERVOLTAGE: VBUS failed to stabilize within 1500 ms; last="+String(lastVoltage,3)+" V; required 4.40..5.40 V diagnostic window");return;
      }
    } else if(lastVoltage<MIN_V) {
      stopInspection("UNDERVOLTAGE: "+String(lastVoltage,3)+" V below 4.40 V design cutoff");return;
    }
  }
  if(running()) {
    if(uint32_t(millis()-configAt)>=500) {
      configAt=millis();
      uint16_t wiper,tcon,status;
      if(!readPot(0,wiper) || !readPot(4,tcon) || !readPot(5,status) ||
         wiper!=InspectionBudget::WIPER || (tcon&15)!=15 || !validPotStatus(status)) {
        stopInspection("FAULT: limiter setting/status/terminal readback lost or changed");return;
      }
      if(!safety()) return;
    }
  }
  if(state==State::Enumerating || state==State::Enumerated) {
    InspectionHost::poll();
    if(!safety()) return;
    if(!InspectionHost::failure.isEmpty()) { stopInspection("USB FAILED: "+InspectionHost::failure);return; }
    if(InspectionHost::present && state!=State::Enumerated) {
      state=State::Enumerated;
      stopReason="USB enumerated: VID="+String(InspectionHost::vid,HEX)+" PID="+String(InspectionHost::pid,HEX)+"; PORT1 only";
      Serial.println("[inspection] "+stopReason);
    }
    if(state==State::Enumerating && elapsed(millis(),dataAt,ENUM_MS))
      stopInspection(InspectionHost::timeoutReason());
  }
}
void serviceSerial() {
  unsigned budget=32;
  while(budget-- && Serial.available()) {
    const char c=char(Serial.read());
    if(c=='\r' || c=='\n') {
      if(discardCommand) Serial.println("[Serial] Overlong command discarded");
      else if(commandLength) {
        command[commandLength]='\0';
        if(strcmp(command,"START_INSPECTION")==0) startInspection();
        else if(strcmp(command,"TEST_PORT2")==0) startInspection(Route::Port2);
        else if(strcmp(command,"STOP_INSPECTION")==0 || strcmp(command,"STOP")==0) stopInspection("STOP requested manually");
        else if(strcmp(command,"STATUS")==0) printStatus();
        else Serial.println("[Serial] Use START_INSPECTION, TEST_PORT2, STOP / STOP_INSPECTION or STATUS + newline");
      }
      commandLength=0;discardCommand=false;
    } else if(!discardCommand) {
      if(commandLength<sizeof(command)-1) command[commandLength++]=c;
      else { commandLength=0;discardCommand=true; }
    }
    if(running()) safety();
  }
}
}

void setup() {
  digitalWrite(OE,HIGH);pinMode(OE,OUTPUT);digitalWrite(OE,HIGH);
  digitalWrite(EN,LOW);pinMode(EN,OUTPUT);digitalWrite(EN,LOW);
  digitalWrite(S,LOW);pinMode(S,OUTPUT);digitalWrite(S,LOW);
  pinMode(FLT,INPUT_PULLUP);
  Serial.begin(115200);
  Serial.println("\nZeroTrustUSB ONE-SHOT PORT2 STARTUP TEST | NO TPS2116 | NOT authorization");
  Serial.println("Boot: EN48 LOW; OE14 HIGH; S15 LOW. PORT2 attempts ONCE at 10000 ms since startup; STOP cancels. Each reset arms a new attempt.");
  Serial.printf("[design] Diagnostic voltage cutoffs %.2f..%.2f V; 5.27 V is inside this test window, NOT USB certification. No averaging/calibration claim.\n",MIN_V,MAX_V);
  reportVoltageLimits();
  Serial.printf("[design] Nominal %u mA, volatile MCP4561 wiper%u, model Rlimit %.3f ohm; verified readback required on Start, NOT bench verified\n",
    InspectionBudget::MILLIAMPS,InspectionBudget::WIPER,InspectionBudget::resistance(InspectionBudget::WIPER));
  Serial.println("Commands: START_INSPECTION / TEST_PORT2 / STOP / STOP_INSPECTION / STATUS + newline. Session max30s; PORT1 enumeration max10s.");
  Serial.println("PORT2 requires computer cable VBUS/red disconnected, common GND and external limited device power. No authorization; computer enumeration cannot be verified by ESP32.");
  const esp_err_t install=gpio_install_isr_service(ESP_INTR_FLAG_IRAM);
  if(install==ESP_OK || install==ESP_ERR_INVALID_STATE) {
    const esp_err_t type=gpio_set_intr_type(gpio_num_t(FLT),GPIO_INTR_NEGEDGE);
    const esp_err_t handler=gpio_isr_handler_add(gpio_num_t(FLT),faultISR,nullptr);
    interruptReady=type==ESP_OK && handler==ESP_OK;
  }
  esp_timer_create_args_t timerArgs={};
  timerArgs.callback=deadlineCallback;timerArgs.name="usb_inspection";
  if(esp_timer_create(&timerArgs,&sessionTimer)!=ESP_OK) sessionTimer=nullptr;
  Serial.printf("[safety] FLT interrupt=%s | session timer=%s\n",interruptReady?"READY":"FAILED",sessionTimer?"READY":"FAILED");
  i2cReady=Wire.begin(17,18,100000);
  if(i2cReady) Wire.setTimeOut(25);
  probeIna219();
  uint16_t bootWiper;
  if(i2cReady && readPot(0,bootWiper)) Serial.printf("[limiter] RESPONDING at0x2F, startup volatile wiper=%u (read only; not configured yet)\n",bootWiper);
  else Serial.println("[limiter] NOT RESPONDING at0x2F; Start will remain blocked unless communication recovers");
  if(sampleVoltage("startup (EN disabled)")) {
    if(lastVoltage>MAX_V) Serial.printf("[power] OVERVOLTAGE at startup: %.3f V >5.40 V diagnostic cutoff; EN/OE remain disabled\n",lastVoltage);
  }
  // Existing shared SPI adapter holds unused TFT/RFID CS pins HIGH.
  for(uint8_t cs:{uint8_t(6),uint8_t(8),uint8_t(10)}) { digitalWrite(cs,HIGH);pinMode(cs,OUTPUT); }
  SPI.begin(12,13,11,10);
  Max3421Diagnostic::begin(); // Controller-only reset/revision/OSCOK check, no device power.
  printStatus();
}

void loop() {
  if(running()) safety();
  serviceSerial();
  Max3421Diagnostic::poll();
  serviceAutoPort2();
  pollInspection();
  if(uint32_t(millis()-statusAt)>=2000) { statusAt=millis();printStatus(); }
  delay(1);
}
