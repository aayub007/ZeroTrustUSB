// ZeroTrustUSB: developed with ChatGPT assistance. Existing source credits and licenses remain applicable.
#include <Arduino.h>
#include <SPI.h>
#include <MFRC522.h>

constexpr int SPI_MOSI = 11;
constexpr int SPI_MISO = 13;
constexpr int SPI_SCK  = 12;

constexpr int RFID_CS  = 8;
constexpr int RFID_RST = 7;
constexpr int TFT_CS   = 6;
constexpr int USB_CS   = 10;

MFRC522 rfid(RFID_CS, RFID_RST);

struct RegisteredCard {
  byte uid[4];
  const char *name;
  const char *role;
};

const RegisteredCard cards[] = {
  {{0x63, 0xDE, 0x5E, 0xF6}, "admin-Aayush", "Admin"},
  {{0x83, 0x96, 0x62, 0x19}, "Shreya", "Employee"}
};

const RegisteredCard *findCard() {
  if (rfid.uid.size != 4) {
    return nullptr;
  }

  for (const RegisteredCard &card : cards) {
    bool matches = true;

    for (byte i = 0; i < 4; i++) {
      if (rfid.uid.uidByte[i] != card.uid[i]) {
        matches = false;
        break;
      }
    }

    if (matches) {
      return &card;
    }
  }

  return nullptr;
}

void setup() {
  Serial.begin(115200);
  delay(2000);

  // Keep other SPI devices unselected.
  digitalWrite(TFT_CS, HIGH);
  pinMode(TFT_CS, OUTPUT);

  digitalWrite(USB_CS, HIGH);
  pinMode(USB_CS, OUTPUT);

  digitalWrite(RFID_CS, HIGH);
  pinMode(RFID_CS, OUTPUT);

  SPI.begin(SPI_SCK, SPI_MISO, SPI_MOSI, RFID_CS);
  rfid.PCD_Init();
  delay(50);

  Serial.println("\nZeroTrustUSB - RFID role test");
  rfid.PCD_DumpVersionToSerial();

  byte version = rfid.PCD_ReadRegister(MFRC522::VersionReg);
  if (version == 0x00 || version == 0xFF) {
    Serial.println("Reader not responding. Check wiring.");
    while (true) {
      delay(1000);
    }
  }

  Serial.println("Tap Aayush's or Shreya's card.");
}

void loop() {
  if (!rfid.PICC_IsNewCardPresent()) return;
  if (!rfid.PICC_ReadCardSerial()) return;

  Serial.println("----------------------------");
  Serial.print("UID: ");

  for (byte i = 0; i < rfid.uid.size; i++) {
    if (i > 0) Serial.print(' ');
    if (rfid.uid.uidByte[i] < 0x10) Serial.print('0');
    Serial.print(rfid.uid.uidByte[i], HEX);
  }
  Serial.println();

  const RegisteredCard *card = findCard();

  if (card != nullptr) {
    Serial.printf("Name: %s\n", card->name);
    Serial.printf("Role: %s\n", card->role);
    Serial.println("Status: APPROVED");
  } else {
    Serial.println("Name: Unknown");
    Serial.println("Status: DENIED");
  }

  rfid.PICC_HaltA();
  rfid.PCD_StopCrypto1();

  Serial.println("Remove the card, then tap again.");
}