// DISPLAY + VEML7700 + RFID TEST. Full integrated firmware remains in the existing backup.
// ZeroTrustUSB: developed with ChatGPT assistance. Existing source credits and licenses remain applicable.
#include <Arduino.h>
#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_HX8357.h>
#include <MFRC522.h>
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
constexpr int RFID_RST = 7;
constexpr int MAX_CS  = 10;
MFRC522 rfid(RFID_CS, RFID_RST);
bool readerAvailable = false, cardHeld = false;
uint8_t absentPolls = 0;
String lastUid;
uint32_t scanCount = 0;
String rfidDetail = "Waiting for a card response";

bool knownReaderVersion(byte version) {
  return version == 0x90 || version == 0x91 || version == 0x92 || version == 0x88 || version == 0x12;
}

void initializeRfid() {
  digitalWrite(TFT_CS, HIGH); digitalWrite(MAX_CS, HIGH);
  rfid.PCD_Init();
  rfid.PCD_AntennaOn();
}

// -1: use the screen's built-in reset circuit
Adafruit_HX8357 tft(&SPI, TFT_CS, TFT_DC, -1);

void deselect(int pin) {
  digitalWrite(pin, HIGH);
  pinMode(pin, OUTPUT);
}

void showLight() {
  digitalWrite(RFID_CS, HIGH); digitalWrite(MAX_CS, HIGH);
  tft.fillRect(20, 120, 440, 58, HX8357_BLACK);
  tft.setCursor(20, 125);
  tft.setTextColor(light.available ? HX8357_WHITE : HX8357_RED);
  tft.setTextSize(light.available ? 3 : 2);
  if (light.available) {
    tft.print(light.lux, 2);
    tft.print(" lux");
  } else tft.print("Sensor unavailable.");
  tft.setCursor(20, 163);
  tft.setTextSize(1);
  tft.print(light.available ? "VEML7700 connected" : "Check 3V3 / SDA17 / SCL18");
}

void showRfid() {
  digitalWrite(RFID_CS, HIGH); digitalWrite(MAX_CS, HIGH);
  tft.fillRect(20, 190, 440, 55, HX8357_BLACK);
  tft.setTextSize(2);
  tft.setTextColor(readerAvailable ? HX8357_CYAN : HX8357_RED);
  tft.setCursor(20, 192);
  tft.print(readerAvailable ? "RFID: scan test" : "RFID: reader unavailable");
  tft.setCursor(20, 217);
  tft.setTextColor(HX8357_WHITE);
  tft.print(lastUid.isEmpty() ? "No card scanned" : "UID: " + lastUid);
  tft.setTextSize(1);
  tft.setTextColor(HX8357_YELLOW);
  tft.setCursor(20, 237);
  tft.print(rfidDetail);
}

void reportCardStatus(const char *phase, MFRC522::StatusCode result) {
  static uint32_t lastReport = 0;
  static int lastResult = -1;
  if (int(result) == lastResult && millis() - lastReport < 2000) return;
  lastResult = int(result); lastReport = millis();
  digitalWrite(TFT_CS, HIGH); digitalWrite(MAX_CS, HIGH);
  const byte antenna = rfid.PCD_ReadRegister(MFRC522::TxControlReg);
  Serial.printf("[RFID] %s: ", phase);
  Serial.print(MFRC522::GetStatusCodeName(result));
  Serial.printf(" | TxControl=0x%02X | antenna-enable=%s\n", antenna, (antenna & 3) == 3 ? "ON" : "OFF");
  rfidDetail = result == MFRC522::STATUS_TIMEOUT ? "No card reply (timeout); antenna/registers in Serial" :
               String(phase) + ": " + String(MFRC522::GetStatusCodeName(result));
  showRfid();
}

void pollRfid() {
  static uint32_t lastCheck = 0, lastPoll = 0, lastStatus = 0;
  const uint32_t now = millis();
  digitalWrite(TFT_CS, HIGH); digitalWrite(MAX_CS, HIGH);
  if (now - lastCheck >= 1000) {
    lastCheck = now;
    byte version = rfid.PCD_ReadRegister(MFRC522::VersionReg);
    bool responding = version != 0x00 && version != 0xFF;
    if (responding && !readerAvailable) {
      initializeRfid();
      version = rfid.PCD_ReadRegister(MFRC522::VersionReg);
      responding = version != 0x00 && version != 0xFF;
    }
    const bool changed = responding != readerAvailable;
    if (changed) {
      readerAvailable = responding; cardHeld = false; absentPolls = 0;
      showRfid();
    }
    if (changed || now - lastStatus >= 5000) {
      lastStatus = now;
      Serial.printf("[RFID] version=0x%02X | %s\n", version,
                    !readerAvailable ? "Reader unavailable; check 3V3 and SPI wires" :
                    knownReaderVersion(version) ? "Known version; scan test active" : "UNRECOGNIZED version; SPI/card operation unverified");
      if (readerAvailable) {
        const byte mode = rfid.PCD_ReadRegister(MFRC522::ModeReg);
        const byte ask = rfid.PCD_ReadRegister(MFRC522::TxASKReg);
        Serial.printf("[RFID] config read-back: Mode=0x%02X (expect 0x3D), TxASK=0x%02X (expect 0x40) | SPI=%lu Hz\n",
                      mode, ask, (unsigned long)MFRC522_SPICLOCK);
      }
    }
  }
  if (!readerAvailable || now - lastPoll < 120) return;
  lastPoll = now;
  byte atqa[2], length = sizeof(atqa);
  // Match the library's fresh-card REQA sequence; WUPA checks a halted held card.
  rfid.PCD_WriteRegister(MFRC522::TxModeReg, 0x00);
  rfid.PCD_WriteRegister(MFRC522::RxModeReg, 0x00);
  rfid.PCD_WriteRegister(MFRC522::ModWidthReg, 0x26);
  const auto result = cardHeld ? rfid.PICC_WakeupA(atqa, &length) : rfid.PICC_RequestA(atqa, &length);
  if (result == MFRC522::STATUS_TIMEOUT) {
    if (absentPolls < 4) ++absentPolls;
    if (absentPolls >= 4) cardHeld = false;
    reportCardStatus("Card request", result);
    return;
  }
  absentPolls = 0;
  if (result != MFRC522::STATUS_OK && result != MFRC522::STATUS_COLLISION) { reportCardStatus("Card request", result); return; }
  const auto selected = rfid.PICC_Select(&rfid.uid);
  if (selected != MFRC522::STATUS_OK) { reportCardStatus("UID selection", selected); return; }
  String uid;
  for (byte i = 0; i < rfid.uid.size && i < sizeof(rfid.uid.uidByte); ++i) {
    if (i) uid += ' ';
    if (rfid.uid.uidByte[i] < 0x10) uid += '0';
    uid += String(rfid.uid.uidByte[i], HEX);
  }
  uid.toUpperCase();
  const bool fresh = !cardHeld || uid != lastUid;
  cardHeld = true;
  if (fresh) {
    lastUid = uid; ++scanCount;
    rfidDetail = "UID received; remove card before next tap";
    Serial.printf("[RFID] scan %lu | UID: %s | identification only\n", (unsigned long)scanCount, lastUid.c_str());
  }
  rfid.PICC_HaltA(); rfid.PCD_StopCrypto1();
  if (fresh) showRfid();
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
  tft.setTextSize(2);
  tft.setCursor(20, 80);
  tft.print("DISPLAY + LIGHT + RFID");

  tft.setTextColor(HX8357_WHITE);
  tft.setTextSize(2);

  tft.setCursor(20, 100);
  tft.print("Enclosure light");
  showLight();

  tft.drawFastHLine(20, 250, 440, HX8357_BLUE);

  Serial.println("Display started.");
  i2cReady = Wire.begin(I2C_SDA, I2C_SCL, 100000);
  Wire.setTimeOut(20);
  Serial.println(i2cReady ? "VEML7700: waiting at 0x10 on SDA17 / SCL18." :
                           "VEML7700: I2C initialization failed.");
  digitalWrite(TFT_CS, HIGH); digitalWrite(MAX_CS, HIGH);
  initializeRfid();
  const byte version = rfid.PCD_ReadRegister(MFRC522::VersionReg);
  readerAvailable = version != 0x00 && version != 0xFF;
  Serial.printf("[RFID] CS8 RST7 SCK12 MOSI11 MISO13 | version=0x%02X | %s\n", version,
                !readerAvailable ? "Reader unavailable; check wiring" :
                knownReaderVersion(version) ? "Known version; scan test active" : "UNRECOGNIZED version; card reading unverified");
  showRfid();
}

void loop() {
  pollRfid();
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

    digitalWrite(RFID_CS, HIGH); digitalWrite(MAX_CS, HIGH);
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
