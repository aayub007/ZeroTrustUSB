// Temporary MIKROE-4999 Current Limit 5 Click logic-only test.
// JP1 VCC SEL=3V3, JP2 VIN SEL=EXT; VEXT and VOUT remain disconnected.
#include <Arduino.h>
#include <Wire.h>

namespace {
constexpr uint8_t SDA_PIN = 4, SCL_PIN = 5, EN_PIN = 6, FLT_PIN = 7;
constexpr uint8_t MCP4561_ADDRESS = 0x2F;
constexpr uint32_t REPORT_MS = 2000;
bool i2cReady = false;
uint32_t lastReportAt = 0;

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

void report() {
  Wire.beginTransmission(MCP4561_ADDRESS);
  // Address probe only: no register selection, MCP4561 write, wiper change,
  // EEPROM access, or current-limit configuration is performed.
  const uint8_t result = Wire.endTransmission(true);
  Serial.printf("[Current Limit] EN6=%s | FLT7 RAW=%s | MCP4561 0x2F=%s",
                digitalRead(EN_PIN) == LOW ? "LOW (OFF)" : "HIGH (UNEXPECTED)",
                digitalRead(FLT_PIN) == LOW ? "LOW" : "HIGH",
                result == 0 ? "ACK" : "NO ACK");
  if (result != 0) Serial.printf(" (%u: %s)", result, i2cError(result));
  Serial.println();
  Serial.println("[Current Limit] FLT is raw only; with VEXT unpowered it is NOT a health/protection result.");
}

void initialScan() {
  Serial.println("[I2C] Scan SDA4/SCL5 at 100 kHz; ACK does not prove device identity");
  uint8_t found = 0;
  for (uint8_t address = 0x08; address <= 0x77; ++address) {
    Wire.beginTransmission(address);
    const uint8_t result = Wire.endTransmission(true);
    if (result == 0) {
      ++found;
      Serial.printf("[I2C] ACK 0x%02X%s\n", address,
                    address == MCP4561_ADDRESS ? " (expected MCP4561 address)" : "");
    } else if (result != 2) {
      Serial.printf("[I2C] Scan error 0x%02X: %u (%s)\n", address, result, i2cError(result));
    }
  }
  Serial.printf("[I2C] Scan complete: %u responding address(es)\n", found);
}
}

void setup() {
  // Establish disabled state before Serial or I2C initialization.
  digitalWrite(EN_PIN, LOW);
  pinMode(EN_PIN, OUTPUT);
  digitalWrite(EN_PIN, LOW);
  pinMode(FLT_PIN, INPUT);

  Serial.begin(115200);
  Serial.println("\nCurrent Limit 5 Click LOGIC-ONLY TEST | no other modules");
  Serial.println("[Safety] EN6 is fixed LOW; no MCP4561 writes; VEXT/VOUT disconnected.");
  i2cReady = Wire.begin(SDA_PIN, SCL_PIN, 100000);
  Serial.printf("[I2C] Initialization %s | SDA4 SCL5 100 kHz\n", i2cReady ? "SUCCESS" : "FAILED");
  if (i2cReady) {
    Wire.setTimeOut(25);
    initialScan();
    report();
    lastReportAt = millis();
  }
}

void loop() {
  if (i2cReady && uint32_t(millis() - lastReportAt) >= REPORT_MS) {
    lastReportAt = millis();
    report();
  }
}
