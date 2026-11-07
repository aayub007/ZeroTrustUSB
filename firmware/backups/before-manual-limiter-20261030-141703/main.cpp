// ZeroTrustUSB: developed with ChatGPT assistance.
// Standalone INA219 bus-voltage / TPS2116 ST test. GPIO21 stays unconfigured.
#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_INA219.h>
#include <math.h>

namespace {
constexpr uint8_t INA_ADDRESS=0x40;
constexpr uint8_t TPS_ST=47;
constexpr uint32_t CHECK_INTERVAL_MS=2000;
constexpr uint32_t VOLTAGE_INTERVAL_MS=1000;
Adafruit_INA219 ina219(INA_ADDRESS);
bool i2cReady=false;
bool inaReady=false;
uint32_t lastCheck=0,lastVoltage=0;

const char *i2cStatus(uint8_t status) {
  switch(status) {
    case 0:return "OK";
    case 1:return "buffer overflow";
    case 2:return "address NACK";
    case 3:return "data NACK";
    case 4:return "bus/transaction error";
    case 5:return "timeout";
    default:return "unknown error";
  }
}

bool readConfiguration(uint16_t &value) {
  Wire.beginTransmission(INA_ADDRESS);
  Wire.write(uint8_t(0x00)); // Configuration register pointer; not a config write.
  const uint8_t status=Wire.endTransmission(false);
  if(status!=0) {
    Serial.printf("[INA219] Configuration pointer failed: I2C status=%u (%s)\n",status,i2cStatus(status));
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
  uint8_t inaStatus=255;
  for(uint8_t address=1;address<0x7F;++address) {
    Wire.beginTransmission(address);
    const uint8_t status=Wire.endTransmission();
    if(address==INA_ADDRESS) inaStatus=status;
    if(status==0) {
      ++found;
      Serial.printf("[I2C] FOUND 0x%02X\n",address);
      if(address==INA_ADDRESS) inaAck=true;
    } else if(status!=2) {
      Serial.printf("[I2C] 0x%02X error=%u (%s)\n",address,status,i2cStatus(status));
    }
    yield();
  }
  Serial.printf("[I2C] Scan complete: %u responding address(es)\n",found);
  if(!inaAck) {
    Serial.printf("[INA219] NOT FOUND at 0x40 | I2C status=%u (%s) | configuration raw=unavailable\n",inaStatus,i2cStatus(inaStatus));
    return;
  }
  // Adafruit begin applies its normal volatile INA219 configuration/calibration.
  // No other I2C address is written; only ST is configured as an input.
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
  Serial.printf("[TPS2116 ST] @%lu ms | GPIO47=%s | GPIO21 unconfigured; PR1 disconnected\n",
    (unsigned long)millis(),digitalRead(TPS_ST)==LOW?"LOW":"HIGH");
  if(!inaReady) {
    Serial.println("[INA219] Bus voltage unavailable: communication/initialization not ready");
    return;
  }
  const float volts=ina219.getBusVoltage_V();
  if(!ina219.success() || !isfinite(volts)) {
    inaReady=false;
    Serial.println("[INA219] Bus voltage READ FAILED; no zero substituted");
    return;
  }
  Serial.printf("[INA219] @%lu ms | bus voltage (VIN- to GND)=%.3f V | NOT a current test\n",
    (unsigned long)millis(),volts);
}

}

void setup() {
  Serial.begin(115200);
  pinMode(TPS_ST,INPUT_PULLUP);
  // Never wait for a USB/Serial connection.
  Serial.println("\nINA219 BUS VOLTAGE + TPS2116 ST diagnostic | SDA17 SCL18 100000Hz address0x40");
  Serial.println("ST GPIO47 INPUT_PULLUP only. GPIO21 unconfigured; TPS2116 PR1 disconnected.");
  Serial.println("No Wi-Fi, USB, other peripherals or load/power-control outputs initialized. ST is not treated as a fault.");
  i2cReady=Wire.begin(17,18,100000);
  if(i2cReady) Wire.setTimeOut(25);
  else Serial.println("[I2C] Initialization FAILED");
  checkCommunication();
  lastCheck=millis();
  lastVoltage=lastCheck;
}

void loop() {
  const uint32_t now=millis();
  if(uint32_t(now-lastCheck)>=CHECK_INTERVAL_MS) {
    lastCheck=now;
    checkCommunication();
  }
  const uint32_t sampleNow=millis();
  if(uint32_t(sampleNow-lastVoltage)>=VOLTAGE_INTERVAL_MS) {
    lastVoltage=sampleNow;
    printBusVoltage();
  }
  delay(1);
}
