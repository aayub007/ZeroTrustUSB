// ZeroTrustUSB: developed with ChatGPT assistance.
// Manual NO-LOAD switching test. USB data and all loads must be disconnected.
#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_INA219.h>
#include <math.h>
#include <esp_timer.h>
#include <esp_intr_alloc.h>
#include <driver/gpio.h>
#include <soc/gpio_struct.h>

namespace {
constexpr uint8_t EN=48, FLT=1, INA_ADDRESS=0x40;
constexpr uint32_t TEST_MS=5000, SAMPLE_MS=250;
Adafruit_INA219 ina219(INA_ADDRESS);
esp_timer_handle_t cutoffTimer=nullptr;
volatile bool faultSeen=false, expired=false;
bool active=false, inaReady=false, i2cReady=false, interruptReady=false;
uint32_t startedAt=0, sampleAt=0, probeAt=0;
char command[32]={};
size_t commandLength=0;
bool discardCommand=false;

void IRAM_ATTR faultISR(void *) {
  // GPIO48 is in the second GPIO bank. Cut EN before notifying the main loop.
  GPIO.out1_w1tc.val=uint32_t(1)<<(EN-32);
  faultSeen=true;
}

void cutoff(void *) {
  // Timer-task cutoff independent of main-loop I2C / Serial work.
  GPIO.out1_w1tc.val=uint32_t(1)<<(EN-32);
  expired=true;
}

void stopTest(const char *reason) {
  digitalWrite(EN,LOW);
  active=false;
  if(cutoffTimer) esp_timer_stop(cutoffTimer);
  Serial.printf("[LIMITER] STOP: %s | EN48=%s FLT1=%s\n",reason,
    digitalRead(EN)==LOW?"LOW":"HIGH",digitalRead(FLT)==LOW?"LOW":"HIGH");
}

void probeIna219() {
  // Only INA219 configuration/calibration is written. No limiter registers.
  if(!i2cReady) {
    i2cReady=Wire.begin(17,18,100000);
    if(!i2cReady) { Serial.println("[I2C] Initialization FAILED"); return; }
    Wire.setTimeOut(25);
  }
  Wire.beginTransmission(INA_ADDRESS);
  const uint8_t status=Wire.endTransmission();
  inaReady=status==0 && ina219.begin(&Wire) && ina219.success();
  Serial.printf("[INA219] %s at 0x40 | I2C status=%u | SDA17 SCL18 100kHz\n",
    inaReady?"FOUND":"NOT FOUND / initialization failed",status);
}

void serviceSafety() {
  if(!active) return;
  if(faultSeen || digitalRead(FLT)==LOW) {
    stopTest("FLT LOW observed (latched); no automatic restart");
  } else if(expired || uint32_t(millis()-startedAt)>=TEST_MS) {
    stopTest("5-second deadline reached");
  }
}

void startTest() {
  if(active) { Serial.println("[LIMITER] Already active; deadline NOT extended"); return; }
  digitalWrite(EN,LOW);
  if(!interruptReady || !cutoffTimer) {
    Serial.println("[LIMITER] Rejected: FLT interrupt or shutoff timer unavailable"); return;
  }
  if(digitalRead(FLT)==LOW) {
    Serial.println("[LIMITER] Rejected: FLT LOW; EN remains LOW"); return;
  }
  if(!inaReady) {
    Serial.println("[LIMITER] Rejected: INA219 unavailable; EN remains LOW"); return;
  }
  faultSeen=false;
  expired=false;
  // Arm before enabling; repeated commands cannot postpone this deadline.
  if(esp_timer_start_once(cutoffTimer,uint64_t(TEST_MS)*1000)!=ESP_OK) {
    Serial.println("[LIMITER] Rejected: cutoff timer could not be armed"); return;
  }
  startedAt=millis();
  sampleAt=startedAt-SAMPLE_MS;
  active=true;
  if(faultSeen || digitalRead(FLT)==LOW) {
    stopTest("FLT asserted before enable"); return;
  }
  digitalWrite(EN,HIGH);
  // Cover an edge between the final pre-enable check and GPIO write.
  serviceSafety();
  if(active) Serial.println("[LIMITER] TEST started manually | EN HIGH | maximum 5 seconds | NO LOAD");
}

void serviceSerial() {
  unsigned budget=32;
  while(budget-- && Serial.available()) {
    const char c=char(Serial.read());
    if(c=='\r' || c=='\n') {
      if(discardCommand) Serial.println("[Serial] Command too long; ignored");
      else if(commandLength) {
        command[commandLength]='\0';
        if(strcmp(command,"TEST_LIMITER")==0) startTest();
        else if(strcmp(command,"STOP_LIMITER")==0) stopTest("manual STOP_LIMITER");
        else Serial.println("[Serial] Use TEST_LIMITER or STOP_LIMITER, followed by newline");
      }
      commandLength=0;discardCommand=false;
    } else if(!discardCommand) {
      if(commandLength<sizeof(command)-1) command[commandLength++]=c;
      else { discardCommand=true;commandLength=0; }
    }
    serviceSafety();
  }
}

void sampleTest() {
  if(!active || uint32_t(millis()-sampleAt)<SAMPLE_MS) return;
  sampleAt=millis();
  const float voltage=ina219.getBusVoltage_V();
  const bool valid=ina219.success() && isfinite(voltage);
  // A fault/timeout during I2C must take priority over reporting the sample.
  serviceSafety();
  if(!active) return;
  if(!valid) {
    inaReady=false;
    stopTest("INA219 bus-voltage read failed; no value substituted");
    return;
  }
  Serial.printf("[LIMITER] elapsed=%lu ms | INA219 bus=%.3f V | FLT1=%s | EN48=%s\n",
    (unsigned long)(millis()-startedAt),voltage,
    digitalRead(FLT)==LOW?"LOW":"HIGH",digitalRead(EN)==LOW?"LOW":"HIGH");
  serviceSafety();
}
}

void setup() {
  digitalWrite(EN,LOW);
  pinMode(EN,OUTPUT);
  digitalWrite(EN,LOW);
  pinMode(FLT,INPUT_PULLUP);
  Serial.begin(115200);
  Serial.println("\nMANUAL NO-LOAD limiter test | EN48 starts LOW");
  Serial.println("Disconnect USB data and ALL loads. TPS2116 is removed; GPIO21/47 are untouched.");
  Serial.println("Current-limit settings are unchanged. This tests switching only, NOT current-limit protection.");
  Serial.println("Send TEST_LIMITER + newline for up to 5 seconds; STOP_LIMITER ends early.");

  const esp_err_t install=gpio_install_isr_service(ESP_INTR_FLAG_IRAM);
  if(install==ESP_OK || install==ESP_ERR_INVALID_STATE) {
    const esp_err_t type=gpio_set_intr_type(gpio_num_t(FLT),GPIO_INTR_NEGEDGE);
    const esp_err_t handler=gpio_isr_handler_add(gpio_num_t(FLT),faultISR,nullptr);
    interruptReady=type==ESP_OK && handler==ESP_OK;
  }
  esp_timer_create_args_t timerArgs={};
  timerArgs.callback=cutoff;
  timerArgs.name="limiter_no_load";
  const esp_err_t timerResult=esp_timer_create(&timerArgs,&cutoffTimer);
  if(timerResult!=ESP_OK) cutoffTimer=nullptr;
  Serial.printf("[LIMITER] FLT interrupt=%s | cutoff timer=%s | FLT1=%s\n",
    interruptReady?"READY":"FAILED",cutoffTimer?"READY":"FAILED",
    digitalRead(FLT)==LOW?"LOW":"HIGH");
  probeIna219();
  probeAt=millis();
  // No automatic test, no limiter-pot writes, no USB or TPS initialization.
}

void loop() {
  serviceSafety();
  serviceSerial();
  serviceSafety();
  sampleTest();
  if(!active && !inaReady && uint32_t(millis()-probeAt)>=2000) {
    probeAt=millis();
    probeIna219();
  }
  delay(1);
}
