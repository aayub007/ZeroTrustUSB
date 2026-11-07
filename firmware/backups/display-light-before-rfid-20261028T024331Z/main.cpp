// DISPLAY + VEML7700 TEST. Full integrated firmware remains in the existing backup.
// ZeroTrustUSB: developed with ChatGPT assistance. Existing source credits and licenses remain applicable.
#include <Arduino.h>
#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_HX8357.h>
#include "enclosure_light.h"

constexpr int SPI_MOSI = 11;
constexpr int SPI_MISO = 13;
constexpr int SPI_SCK  = 12;

constexpr int TFT_CS = 6;
constexpr int TFT_DC = 5;
constexpr int I2C_SDA = 17;
constexpr int I2C_SCL = 18;
EnclosureLight light;
bool i2cReady = false;

// Other devices sharing SPI
constexpr int RFID_CS = 8;
constexpr int MAX_CS  = 10;

// -1: use the screen's built-in reset circuit
Adafruit_HX8357 tft(&SPI, TFT_CS, TFT_DC, -1);

void deselect(int pin) {
  digitalWrite(pin, HIGH);
  pinMode(pin, OUTPUT);
}

void showLight() {
  tft.fillRect(20, 170, 440, 70, HX8357_BLACK);
  tft.setCursor(20, 175);
  tft.setTextColor(light.available ? HX8357_WHITE : HX8357_RED);
  tft.setTextSize(light.available ? 3 : 2);
  if (light.available) {
    tft.print(light.lux, 2);
    tft.print(" lux");
  } else tft.print("Sensor unavailable.");
  tft.setCursor(20, 220);
  tft.setTextSize(2);
  tft.print(light.available ? "VEML7700 connected" : "Check 3V3 / SDA17 / SCL18");
}

void setup() {
  Serial.begin(115200);
  delay(1500);

  deselect(TFT_CS);
  deselect(RFID_CS);
  deselect(MAX_CS);

  SPI.begin(SPI_SCK, SPI_MISO, SPI_MOSI, TFT_CS);

  tft.begin(HX8357D);
  tft.setRotation(1);  // Landscape: 480 x 320
  tft.fillScreen(HX8357_BLACK);
  tft.setTextWrap(false);

  tft.fillRect(0, 0, 480, 55, HX8357_BLUE);
  tft.setTextColor(HX8357_WHITE);
  tft.setTextSize(3);
  tft.setCursor(20, 16);
  tft.print("ZeroTrustUSB");

  tft.setTextColor(HX8357_GREEN);
  tft.setCursor(20, 80);
  tft.print("DISPLAY + VEML7700");

  tft.setTextColor(HX8357_WHITE);
  tft.setTextSize(2);

  tft.setCursor(20, 135);
  tft.print("Enclosure light");
  showLight();

  tft.drawFastHLine(20, 250, 440, HX8357_BLUE);

  Serial.println("Display started.");
  i2cReady = Wire.begin(I2C_SDA, I2C_SCL, 100000);
  Wire.setTimeOut(20);
  Serial.println(i2cReady ? "VEML7700: waiting at 0x10 on SDA17 / SCL18." :
                           "VEML7700: I2C initialization failed.");
}

void loop() {
  const uint32_t now = millis();
  if (i2cReady && light.poll(now, now)) {
    if (light.available) Serial.printf("Enclosure light: %.2f lux | VEML7700 connected\n", light.lux);
    else Serial.println("Enclosure light: Sensor unavailable.");
    showLight();
  }
  static uint32_t previousSecond = UINT32_MAX;
  uint32_t seconds = millis() / 1000;

  if (seconds != previousSecond) {
    previousSecond = seconds;

    tft.fillRect(20, 270, 440, 30, HX8357_BLACK);
    tft.setTextColor(HX8357_YELLOW);
    tft.setTextSize(2);
    tft.setCursor(20, 275);
    tft.print("Running: ");
    tft.print(seconds);
    tft.print(" seconds");
  }

  delay(10);
}
