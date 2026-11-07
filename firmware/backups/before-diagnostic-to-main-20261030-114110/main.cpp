// ZeroTrustUSB: developed with ChatGPT assistance.
// INA219 only. Previous integrated firmware is saved in backups/.
#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_INA219.h>
#include <math.h>

Adafruit_INA219 ina219(0x40);
bool busReady=false, sensorReady=false;
uint32_t lastSample=0;

void setup() {
  Serial.begin(115200);
  busReady=Wire.begin(17,18,100000);
  if(busReady) Wire.setTimeOut(25);
  Serial.println("INA219 only | SDA17 SCL18 | 100kHz | Serial115200");
  if(!busReady) Serial.println("I2C initialization FAILED");
}

void loop() {
  if(uint32_t(millis()-lastSample)<1000) { delay(1); return; }
  lastSample=millis();
  if(!busReady) {
    busReady=Wire.begin(17,18,100000);
    if(!busReady) { Serial.println("I2C initialization FAILED"); return; }
    Wire.setTimeOut(25);
  }
  if(!sensorReady) {
    Wire.beginTransmission(0x40);
    const uint8_t error=Wire.endTransmission();
    if(error!=0) {
      Serial.printf("INA219 NOT FOUND at 0x40 | I2C error=%u\n",error);
      return;
    }
    sensorReady=ina219.begin(&Wire) && ina219.success();
    if(!sensorReady) { Serial.println("INA219 initialization FAILED"); return; }
    Serial.println("INA219 FOUND at 0x40");
  }
  const float voltage=ina219.getBusVoltage_V();
  if(!ina219.success() || !isfinite(voltage)) {
    sensorReady=false;
    Serial.println("INA219 bus voltage READ FAILED");
    return;
  }
  Serial.printf("INA219 bus voltage (VIN- to GND): %.3f V\n",voltage);
}
