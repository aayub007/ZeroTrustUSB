// ZeroTrustUSB: developed with ChatGPT assistance.
// Standalone INA219 + TPS2116 test; main firmware remains in main.cpp.
#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_INA219.h>
#include <math.h>
#include "driver/gpio.h"
#include "soc/gpio_struct.h"
#include "soc/gpio_reg.h"
#include "soc/io_mux_reg.h"
#include "soc/rtc_io_reg.h"
#include "soc/rtc_cntl_reg.h"
#include "soc/gpio_sig_map.h"
#include "esp_rom_gpio.h"

namespace {
constexpr uint8_t INA_ADDRESS=0x40;
constexpr uint8_t TPS_PR1=21,TPS_ST=47;
constexpr uint32_t CHECK_INTERVAL_MS=2000;
constexpr uint32_t VOLTAGE_INTERVAL_MS=1000;
Adafruit_INA219 ina219(INA_ADDRESS);
bool i2cReady=false;
bool inaReady=false;
uint32_t lastCheck=0,lastVoltage=0;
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

bool readConfiguration(uint16_t &value) {
  Wire.beginTransmission(INA_ADDRESS);
  Wire.write(uint8_t(0x00)); // Configuration register pointer; not a config write.
  const uint8_t status=Wire.endTransmission(false);
  if(status!=0) {
    Serial.printf("[INA219] Configuration pointer failed: I2C status=%u\n",status);
    return false;
  }
  const size_t count=Wire.requestFrom(INA_ADDRESS,uint8_t(2));
  if(count!=2) {
    Serial.printf("[INA219] Configuration read failed: received %u/2 bytes\n",unsigned(count));
    while(Wire.available()) Wire.read();
    return false;
  }
  const uint8_t high=Wire.read(),low=Wire.read();
  value=(uint16_t(high)<<8)|low;
  return true;
}

void checkCommunication() {
  inaReady=false;
  if(!i2cReady) {
    Serial.println("[I2C] Initialization failed; retrying SDA17/SCL18 at 100000 Hz");
    i2cReady=Wire.begin(17,18,100000);
    if(!i2cReady) return;
    Wire.setTimeOut(25);
  }
  Serial.printf("\n[I2C] Scan @%lu ms | SDA17 SCL18 100000 Hz\n",(unsigned long)millis());
  unsigned found=0;
  bool inaAck=false;
  for(uint8_t address=1;address<0x7F;++address) {
    Wire.beginTransmission(address);
    const uint8_t status=Wire.endTransmission();
    if(status==0) {
      ++found;
      Serial.printf("[I2C] FOUND 0x%02X\n",address);
      if(address==INA_ADDRESS) inaAck=true;
    } else if(status!=2) {
      Serial.printf("[I2C] 0x%02X error=%u\n",address,status);
    }
    yield();
  }
  Serial.printf("[I2C] Scan complete: %u responding address(es)\n",found);
  if(!inaAck) {
    Serial.println("[INA219] NOT FOUND at 0x40 | configuration raw=unavailable");
    return;
  }
  // Adafruit begin applies its normal volatile INA219 configuration/calibration.
  // No other I2C address is written; load EN and USB OE/S are not initialized.
  const bool initialized=ina219.begin(&Wire) && ina219.success();
  uint16_t config=0;
  const bool configOk=readConfiguration(config);
  inaReady=initialized && configOk;
  Serial.printf("[INA219] %s at 0x40 | address ACK=YES | initialization=%s\n",
    initialized && configOk?"FOUND":"NOT FOUND / communication failed",
    initialized?"OK":"FAILED");
  if(configOk) Serial.printf("[INA219] Configuration register 0x00 raw=0x%04X (after initialization)\n",config);
  else Serial.println("[INA219] Configuration raw=unavailable; no value substituted");
}

void printBusVoltage() {
  logPr1Snapshot("periodic",readPr1Snapshot());
  const bool padHigh=digitalRead(TPS_PR1)==HIGH;
  const bool latchHigh=(GPIO.out&PR1_MASK)!=0;
  const bool outputEnabled=(GPIO.enable&PR1_MASK)!=0;
  Serial.printf("[TPS2116 PR1-MUX v3] @%lu ms | PR1(GPIO21) input readback=%s | output latch=%s | output enabled=%s | direction config=%s | ST(GPIO47)=%s | VIN2 requested (MODE must be tied to 3V3)\n",
    (unsigned long)millis(),padHigh?"HIGH":"LOW",latchHigh?"HIGH":"LOW",
    outputEnabled?"YES":"NO",pr1DirectionResult==ESP_OK?"OK":"FAILED",
    digitalRead(TPS_ST)==LOW?"LOW":"HIGH");
  if(padHigh || latchHigh || !outputEnabled || pr1DirectionResult!=ESP_OK)
    Serial.println("[TPS2116] PR1 LOW NOT VERIFIED: input HIGH is not explained by the latch; keep PR1 disconnected and external 5V OFF; no drive-strength/voltage claim");
  if(!inaReady) {
    Serial.println("[INA219 TPS test] Bus voltage unavailable: communication/initialization not ready");
    return;
  }
  const float volts=ina219.getBusVoltage_V();
  if(!ina219.success() || !isfinite(volts)) {
    inaReady=false;
    Serial.println("[INA219 TPS test] Bus voltage READ FAILED; no zero substituted");
    return;
  }
  Serial.printf("[INA219 TPS test] @%lu ms | bus voltage (VIN- to GND)=%.3f V | measure TPS OUT with VIN-; VIN+ unconnected; NOT a current test\n",
    (unsigned long)millis(),volts);
}
}

void setup() {
  configurePr1Low(false); // Capture previous v2-style setup before explicit routing.
  pinMode(TPS_ST,INPUT_PULLUP);
  Serial.begin(115200);
  logPr1Snapshot("v2-style baseline",readPr1Snapshot());
  configurePr1Low();
  logPr1Snapshot("explicit GPIO routing",readPr1Snapshot());
  // Never wait for a USB/Serial connection to start.
  Serial.println("\nINA219 + TPS2116 standalone diagnostic | PR1-MUX v3 | keep external5V OFF and PR1 disconnected");
  Serial.println("PR1 GPIO21 OUTPUT LOW; ST GPIO47 INPUT_PULLUP. No Wi-Fi, USB or downstream load controls initialized.");
  Serial.println("For TPS output measurement: remove VIN- from GND BEFORE connecting it to TPS OUT; VIN+ unconnected; common GND. NOT a current test.");
  Serial.println("Keep downstream loads disconnected; ST is reported separately from voltage, not used as a fault.");
  i2cReady=Wire.begin(17,18,100000);
  if(i2cReady) Wire.setTimeOut(25);
  else Serial.println("[I2C] Initialization FAILED");
  checkCommunication();
  keepPr1Low();
  lastCheck=millis();
  lastVoltage=lastCheck;
}

void loop() {
  keepPr1Low();
  const uint32_t now=millis();
  if(uint32_t(now-lastCheck)>=CHECK_INTERVAL_MS) {
    lastCheck=now;
    checkCommunication();
    keepPr1Low();
  }
  const uint32_t sampleNow=millis();
  if(uint32_t(sampleNow-lastVoltage)>=VOLTAGE_INTERVAL_MS) {
    lastVoltage=sampleNow;
    printBusVoltage();
  }
  delay(1);
}
