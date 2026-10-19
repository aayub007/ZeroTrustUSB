// ZeroTrustUSB: developed with ChatGPT assistance. Existing source credits and licenses remain applicable.
#pragma once

#include <Adafruit_VEML7700.h>
#include <Wire.h>
#include <math.h>

// Wire is shared with other I2C peripherals. Only setup() initializes the bus.
// Adafruit's readLux() does not expose I2C errors. Read the same ALS register
// with checked transfers so a failed read cannot masquerade as 0 lux.
class EnclosureLight {
 public:
  static constexpr uint32_t PERIOD_MS = 500;
  bool available = false;
  float lux = NAN;
  uint32_t sampleId = 0;
  uint64_t sampledAtMs = 0;

  bool poll(uint32_t now, uint64_t uptime) {
    if (now - lastPoll_ < PERIOD_MS) return false;
    lastPoll_ = now;
    available = false;
    lux = NAN;
    sampledAtMs = 0;

    if (!configured_) {
      Wire.beginTransmission(VEML7700_I2CADDR_DEFAULT);
      if (Wire.endTransmission() != 0) return true;
      // begin() allocates register helpers with no destructor in the installed
      // library. Call it at most once, rather than leaking on every reconnect.
      if (!libraryBeginAttempted_) {
        libraryBeginAttempted_ = true;
        if (!sensor_.begin(&Wire)) return true;
      }
      // Reapply Adafruit defaults after power loss without begin() allocation
      // or integration-time delays: gain 1/8, 100 ms, continuous conversions.
      if (!writeRegister(VEML7700_ALS_CONFIG, CONFIG) ||
          !writeRegister(VEML7700_ALS_POWER_SAVE, 0)) return true;
      configured_ = true;
      return true; // Let integration finish while loop() serves other tasks.
    }

    uint16_t config, powerSave, raw;
    if (!readRegister(VEML7700_ALS_CONFIG, config) || config != CONFIG ||
        !readRegister(VEML7700_ALS_POWER_SAVE, powerSave) || powerSave != 0 ||
        !readRegister(VEML7700_ALS_DATA, raw)) {
      configured_ = false;
      return true;
    }
    if (raw == 0xffff) return true; // Saturated, not a usable lux reading.
    // Same resolution and high-light correction as Adafruit computeLux():
    // 0.0036 * (800 / 100) * (2 / 0.125) = 0.4608 lux/count.
    float value = raw * 0.4608f;
    if (raw > 100) {
      value = (((6.0135e-13f * value - 9.3924e-9f) * value +
                8.1488e-5f) * value + 1.0023f) * value;
    }
    if (!isfinite(value) || value < 0) return true;
    lux = value;
    available = true;
    ++sampleId;
    sampledAtMs = uptime;
    return true;
  }

 private:
  static constexpr uint16_t CONFIG = uint16_t(VEML7700_GAIN_1_8) << 11;
  Adafruit_VEML7700 sensor_;
  bool configured_ = false, libraryBeginAttempted_ = false;
  uint32_t lastPoll_ = 0;

  bool writeRegister(uint8_t reg, uint16_t value) {
    Wire.beginTransmission(VEML7700_I2CADDR_DEFAULT);
    Wire.write(reg);
    Wire.write(uint8_t(value));
    Wire.write(uint8_t(value >> 8));
    return Wire.endTransmission() == 0;
  }
  bool readRegister(uint8_t reg, uint16_t &value) {
    Wire.beginTransmission(VEML7700_I2CADDR_DEFAULT);
    Wire.write(reg);
    if (Wire.endTransmission(false) != 0) return false;
    if (Wire.requestFrom(uint8_t(VEML7700_I2CADDR_DEFAULT), uint8_t(2)) != 2)
      return false;
    const uint8_t low = Wire.read(), high = Wire.read();
    value = uint16_t(low) | (uint16_t(high) << 8);
    return true;
  }
};
