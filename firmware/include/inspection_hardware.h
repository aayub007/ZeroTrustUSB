// ZeroTrustUSB: developed with ChatGPT assistance. Existing source credits and licenses remain applicable.
#pragma once
#include <Arduino.h>
#include <soc/gpio_struct.h>
#include <driver/gpio.h>
#include <esp_intr_alloc.h>
#include "usb_switch_pins.h"
// Assignments/levels from the project's TS3USB30, TPS2116 and Current Limit tests.
// This build NEVER selects computer PORT2 / VIN1. MODE wiring remains unchanged.
namespace InspectionHardware {
constexpr int SELECT=UsbSwitchPins::S, DISABLE=UsbSwitchPins::OE, ENABLE=48, FAULT=1, TPS_SELECT=21, TPS_STATUS=47;
extern volatile bool tripped;
extern bool loadEnabled, dataEnabled, protectionReady;
static void IRAM_ATTR faultISR(void*) {
  GPIO.out_w1ts=1UL<<DISABLE;
  GPIO.out1_w1tc.val=1UL<<(ENABLE-32);
  tripped=true;
}
inline void block() {
  digitalWrite(DISABLE,HIGH); digitalWrite(ENABLE,LOW);
  dataEnabled=loadEnabled=false;
}
inline void begin() {
  digitalWrite(DISABLE,HIGH); pinMode(DISABLE,OUTPUT);
  digitalWrite(ENABLE,LOW); pinMode(ENABLE,OUTPUT);
  digitalWrite(SELECT,LOW); pinMode(SELECT,OUTPUT);
  digitalWrite(TPS_SELECT,LOW); pinMode(TPS_SELECT,OUTPUT);
  pinMode(TPS_STATUS,INPUT_PULLUP); pinMode(FAULT,INPUT_PULLUP);
  // Install the native IRAM service explicitly: Arduino's default service may
  // defer callbacks while NVS disables flash cache. No other active module uses it.
  protectionReady=gpio_install_isr_service(ESP_INTR_FLAG_IRAM)==ESP_OK &&
    gpio_isr_handler_add(static_cast<gpio_num_t>(FAULT),faultISR,nullptr)==ESP_OK &&
    gpio_set_intr_type(static_cast<gpio_num_t>(FAULT),GPIO_INTR_NEGEDGE)==ESP_OK;
}
inline bool currentLimitFault() { return tripped || digitalRead(FAULT)==LOW; }
inline bool fault() { return !protectionReady || currentLimitFault(); }
inline bool clear() {
  if(!protectionReady || digitalRead(FAULT)==LOW) return false;
  tripped=false; return true;
}
inline void apply(bool inspectionAllowed) {
  if(!inspectionAllowed || fault()) { block(); return; }
  // Break-before-make is unnecessary here: SELECT is permanently PORT1.
  digitalWrite(SELECT,LOW); digitalWrite(TPS_SELECT,LOW);
  digitalWrite(ENABLE,HIGH); digitalWrite(DISABLE,LOW);
  // Recheck so a fault interrupt cannot be followed by an enduring re-enable.
  if(fault()) { block(); return; }
  loadEnabled=dataEnabled=true;
}
inline const char *source() { return digitalRead(TPS_STATUS)?"VIN1 selected (unexpected in this test)":"VIN2 selected / output inactive"; }
}
