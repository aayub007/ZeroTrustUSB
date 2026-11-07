// ZeroTrustUSB: developed with ChatGPT assistance. Existing source credits and licenses remain applicable.
#pragma once

#include <Adafruit_GFX.h>
#include <Adafruit_HX8357.h>
#include <math.h>

struct DisplaySnapshot {
  String headline, reader, uid, identity, light, voltage, current, power, footer;
  uint16_t accent = HX8357_RED;
  bool powerAvailable = false;
  float currentMa = 0;
  uint32_t powerSampleId = 0;
  uint64_t powerSampledAtMs = 0;
};

// Native status UI for the HX8357D used by Test-Codes/Display.cpp.
// All rendering is on the main loop, between RFID SPI transactions.
class StatusDisplay {
 public:
  StatusDisplay(SPIClass *bus, int8_t cs, int8_t dc)
      : screen_(bus, cs, dc, -1, HX8357D) {}

  bool driverInitialized() const { return initialized_; }
  static constexpr uint32_t SPI_CLOCK_HZ = 4000000;

  void begin() {
    // HX8357D is selected in the constructor. Use an explicit conservative
    // clock with three devices and jumper wires on the shared SPI bus.
    // Completion still does not acknowledge that the physical panel responded.
    screen_.begin(SPI_CLOCK_HZ);
    screen_.setRotation(1); // 480 x 320 landscape; no separate reset pin supplied.
    screen_.setTextWrap(false);
    screen_.fillScreen(BG);
    screen_.fillRoundRect(12, 7, 20, 22, 4, CYAN);
    text(16, 11, "Z", 2, BG);
    text(40, 11, "ZeroTrustUSB", 2, WHITE);
    text(398, 15, "LOCAL LIVE", 1, CYAN);
    screen_.fillRoundRect(12, 86, 456, 62, 5, PANEL);
    const char *labels[] = {"ENCLOSURE LIGHT", "BUS VOLTAGE", "CURRENT"};
    const char *units[] = {"lux", "V", "mA"};
    for (uint8_t i = 0; i < 3; ++i) {
      const int16_t x = 12 + 154 * i;
      screen_.fillRoundRect(x, 156, 148, 62, 5, PANEL);
      text(x + 10, 164, labels[i], 1, MUTED);
      text(x + 10, 205, units[i], 1, MUTED);
    }
    initialized_ = true; // Driver setup completed; SPI offers no presence ACK.
  }

  void update(const DisplaySnapshot &s) {
    if (!initialized_) return;
    if (s.headline != previous_.headline || s.accent != previous_.accent || !painted_) {
      screen_.fillRoundRect(12, 42, 456, 38, 5, s.accent);
      const uint16_t ink = s.accent == HX8357_BLUE ? WHITE : BG;
      text(22, 47, clipped(s.headline, 36), 2, ink);
      text(22, 68, "INSPECTION ONLY: COMPUTER PASSTHROUGH UNAVAILABLE", 1, ink);
    }
    line(s.reader, previous_.reader, 22, 93, 432, 10, 1, MUTED, PANEL);
    line(s.uid, previous_.uid, 22, 108, 432, 18, 1, WHITE, PANEL);
    line(s.identity, previous_.identity, 22, 133, 432, 10, 1, CYAN, PANEL);
    line(s.light, previous_.light, 22, 181, 128, 18, s.light.length()>10?1:2, WHITE, PANEL);
    line(s.voltage, previous_.voltage, 176, 181, 128, 18, s.voltage.length()>10?1:2, WHITE, PANEL);
    line(s.current, previous_.current, 330, 181, 128, 18, s.current.length()>10?1:2, WHITE, PANEL);
    line(s.power, previous_.power, 12, 227, 456, 12, 1, MUTED, BG);
    updateTrend(s);
    line(s.footer, previous_.footer, 12, 304, 456, 12, 1, CYAN, BG);
    previous_ = s;
    painted_ = true;
  }

 private:
  static constexpr uint16_t BG = 0x0842, PANEL = 0x10C4, MUTED = 0xA534;
  static constexpr uint16_t CYAN = 0x67BD, WHITE = 0xFFFF, BORDER = 0x2947;
  static constexpr uint8_t HISTORY = 60;
  Adafruit_HX8357 screen_;
  DisplaySnapshot previous_;
  bool initialized_ = false, painted_ = false;
  float currents_[HISTORY] = {};
  uint64_t sampleTimes_[HISTORY] = {};
  uint8_t count_ = 0;
  uint32_t lastPowerSample_ = 0;

  static String clipped(const String &value, size_t limit) {
    String result;
    for (size_t i = 0; i < value.length() && i < limit; ++i) {
      const uint8_t c = value[i];
      result += c >= 32 && c <= 126 ? char(c) : '?';
    }
    return result;
  }
  void text(int16_t x, int16_t y, const String &value, uint8_t size, uint16_t color) {
    screen_.setTextSize(size); screen_.setTextColor(color);
    screen_.setCursor(x, y); screen_.print(value);
  }
  void line(const String &value, const String &old, int16_t x, int16_t y,
            int16_t width, int16_t height, uint8_t size, uint16_t color, uint16_t bg) {
    if (painted_ && value == old) return;
    screen_.fillRect(x, y, width, height, bg);
    text(x, y, clipped(value, width / (6 * size)), size, color);
  }
  void updateTrend(const DisplaySnapshot &s) {
    if (!s.powerAvailable || !isfinite(s.currentMa)) {
      if (count_ || !painted_) {
        screen_.fillRect(12, 244, 456, 56, BG);
        text(22, 264, "INA219: Sensor unavailable.", 1, MUTED);
      }
      count_ = 0; lastPowerSample_ = 0;
      return;
    }
    if (count_ && s.powerSampleId == lastPowerSample_) return;
    if (count_ && (s.powerSampledAtMs <= sampleTimes_[count_ - 1] ||
        s.powerSampledAtMs - sampleTimes_[count_ - 1] > 2500)) count_ = 0;
    if (count_ == HISTORY) {
      for (uint8_t i = 1; i < HISTORY; ++i) {
        currents_[i - 1] = currents_[i]; sampleTimes_[i - 1] = sampleTimes_[i];
      }
      --count_;
    }
    currents_[count_] = s.currentMa; sampleTimes_[count_++] = s.powerSampledAtMs;
    lastPowerSample_ = s.powerSampleId;
    float low = currents_[0], high = currents_[0];
    for (uint8_t i = 1; i < count_; ++i) {
      low = fminf(low, currents_[i]); high = fmaxf(high, currents_[i]);
    }
    screen_.fillRect(12, 244, 456, 56, BG);
    text(12, 244, "CURRENT mA  MIN " + String(low, 1) + "  PEAK " + String(high, 1), 1, MUTED);
    if (count_ < 2) { text(22, 271, "Collecting real INA219 samples...", 1, MUTED); return; }
    low = fminf(0, low); high = fmaxf(1, high);
    const float range = high - low;
    const uint64_t elapsed = sampleTimes_[count_ - 1] - sampleTimes_[0];
    int16_t previousX = 12, previousY = 288 - lroundf((currents_[0] - low) / range * 28);
    screen_.drawFastHLine(12, 288, 456, BORDER);
    for (uint8_t i = 1; i < count_; ++i) {
      const int16_t x = 12 + (sampleTimes_[i] - sampleTimes_[0]) * 455 / elapsed;
      const int16_t y = 288 - lroundf((currents_[i] - low) / range * 28);
      screen_.drawLine(previousX, previousY, x, y, CYAN);
      previousX = x; previousY = y;
    }
    screen_.fillCircle(previousX, previousY, 2, CYAN);
    text(390, 292, String(elapsed / 1000.0f, 1) + "s", 1, MUTED);
  }
};
