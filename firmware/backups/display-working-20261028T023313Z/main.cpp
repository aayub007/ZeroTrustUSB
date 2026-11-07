// DISPLAY-ONLY TEST. Full integrated main.cpp is preserved in backups/firmware-before-display-only-20261028T022643Z/main.cpp
// ZeroTrustUSB: developed with ChatGPT assistance. Existing source credits and licenses remain applicable.
#include <Arduino.h>
#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_HX8357.h>

constexpr int SPI_MOSI = 11;
constexpr int SPI_MISO = 13;
constexpr int SPI_SCK  = 12;

constexpr int TFT_CS = 6;
constexpr int TFT_DC = 5;

// Other devices sharing SPI
constexpr int RFID_CS = 8;
constexpr int MAX_CS  = 10;

// -1: use the screen's built-in reset circuit
Adafruit_HX8357 tft(&SPI, TFT_CS, TFT_DC, -1);

void deselect(int pin) {
  digitalWrite(pin, HIGH);
  pinMode(pin, OUTPUT);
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
  tft.print("DISPLAY WORKING");

  tft.setTextColor(HX8357_WHITE);
  tft.setTextSize(2);

  tft.setCursor(20, 135);
  tft.print("ABCDEFGHIJKLMNOPQRSTUVWXYZ");

  tft.setCursor(20, 175);
  tft.print("Admin: Aayush");

  tft.setCursor(20, 210);
  tft.print("Employee: Shreya");

  tft.drawFastHLine(20, 250, 440, HX8357_BLUE);

  Serial.println("Display started.");
}

void loop() {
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