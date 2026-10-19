// ZeroTrustUSB: developed with ChatGPT assistance. Existing source credits and licenses remain applicable.
#pragma once

#include <Adafruit_INA219.h>
#include <Wire.h>
#include <math.h>

// Standard INA219 breakout with a 0.1 ohm (R100) shunt, address 0x40.
// Uses the existing shared Wire bus; does not change its pins or restart it.
class PowerMonitor {
 public:
  bool available = false;
  float volts = NAN, milliamps = NAN, milliwatts = NAN;
  uint32_t sampleId = 0;
  uint64_t sampledAtMs = 0;

  bool poll(uint32_t now, uint64_t uptime) {
    if (now - lastPoll_ < 500) return false;
    lastPoll_ = now;
    available = false;
    volts = milliamps = milliwatts = NAN;
    sampledAtMs = 0;
    if (!configured_) {
      configured_ = sensor_.begin(&Wire) && sensor_.success();
      return true; // Continuous conversions settle before the next poll.
    }

    uint16_t config, calibration, bus;
    if (!readRegister(INA219_REG_CONFIG, config) || config != CONFIG ||
        !readRegister(INA219_REG_CALIBRATION, calibration) || calibration != 4096 ||
        !readRegister(INA219_REG_BUSVOLTAGE, bus)) return fail();
    if (!(bus & 2) || (bus & 1)) return true; // Not ready or math overflow.

    const float v = sensor_.getBusVoltage_V();
    if (!sensor_.success()) return fail();
    const float ma = sensor_.getCurrent_mA();
    if (!sensor_.success()) return fail();
    const float mw = sensor_.getPower_mW();
    if (!sensor_.success()) return fail();
    // Detect calibration/configuration loss during a sample, including resets.
    if (!readRegister(INA219_REG_CALIBRATION, calibration) || calibration != 4096 ||
        !readRegister(INA219_REG_CONFIG, config) || config != CONFIG) return fail();
    if (!isfinite(v) || !isfinite(ma) || !isfinite(mw) || v < 0 || v > 26 || mw < 0)
      return true;
    volts = v; milliamps = ma; milliwatts = mw;
    available = true;
    ++sampleId;
    sampledAtMs = uptime;
    return true;
  }

 private:
  Adafruit_INA219 sensor_;
  bool configured_ = false;
  uint32_t lastPoll_ = 0;
  static constexpr uint16_t CONFIG = INA219_CONFIG_BVOLTAGERANGE_32V |
      INA219_CONFIG_GAIN_8_320MV | INA219_CONFIG_BADCRES_12BIT |
      INA219_CONFIG_SADCRES_12BIT_1S_532US | INA219_CONFIG_MODE_SANDBVOLT_CONTINUOUS;

  bool fail() { configured_ = false; return true; }
  bool readRegister(uint8_t reg, uint16_t &value) {
    Wire.beginTransmission(INA219_ADDRESS);
    Wire.write(reg);
    if (Wire.endTransmission(false) != 0) return false;
    if (Wire.requestFrom(uint8_t(INA219_ADDRESS), uint8_t(2)) != 2) return false;
    const uint8_t high = Wire.read(), low = Wire.read();
    value = (uint16_t(high) << 8) | low;
    return true;
  }
};
