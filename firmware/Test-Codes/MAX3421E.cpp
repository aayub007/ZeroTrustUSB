// ZeroTrustUSB: developed with ChatGPT assistance. Existing source credits and licenses remain applicable.
#include <Arduino.h>
#include <SPI.h>
#include <Adafruit_TinyUSB.h>

constexpr int MAX_SCK  = 12;
constexpr int MAX_MISO = 13;
constexpr int MAX_MOSI = 11;
constexpr int MAX_CS   = 10;
constexpr int MAX_IRQ  = 9;
constexpr int MAX_RST = 4;  // Connect FeatherWing RST here

constexpr int TFT_CS  = 6;
constexpr int RFID_CS = 8;

constexpr uint16_t LANGUAGE_ID = 0x0409;

Adafruit_USBH_Host USBHost(
    &SPI, MAX_SCK, MAX_MOSI, MAX_MISO, MAX_CS, MAX_IRQ
);

bool hostStarted = false;

// Print basic ASCII characters from a USB UTF-16 string.
void printUsbString(const uint16_t *buffer, size_t capacity) {
  size_t descriptorBytes = buffer[0] & 0xFF;

  if (descriptorBytes < 2) {
    return;
  }

  size_t characters = (descriptorBytes - 2) / 2;
  if (characters > capacity - 1) {
    characters = capacity - 1;
  }

  for (size_t i = 0; i < characters; i++) {
    uint16_t character = buffer[i + 1];
    Serial.write(character < 128 ? char(character) : '?');
  }
}

void setup() {
  Serial.begin(115200);
  delay(2000);

  // Keep other devices on the shared SPI bus deselected.
  pinMode(TFT_CS, OUTPUT);
  digitalWrite(TFT_CS, HIGH);

  pinMode(RFID_CS, OUTPUT);
  digitalWrite(RFID_CS, HIGH);

  // Internal pull-up holds the FeatherWing out of reset.
  pinMode(MAX_RST, INPUT_PULLUP);
  delay(20);

  Serial.println();
  Serial.println("ZeroTrustUSB - MAX3421E enumeration test");
  Serial.println("About to start MAX3421E host...");
  Serial.flush();

  // USBHost initializes SPI with the pins supplied above.
  hostStarted = USBHost.begin(1);

  if (hostStarted) {
    Serial.println("USB Host started. Waiting for a device...");
    Serial.println("Plug a mouse or USB drive into the FeatherWing.");
  } else {
    Serial.println("FAILED to start USB Host.");
    Serial.println("Check power, reset and SPI wiring.");
  }
}

void loop() {
  if (hostStarted) {
    USBHost.task();
  }
  delay(1);
}

void tuh_mount_cb(uint8_t daddr) {
  Serial.println("------------------------------------");
  Serial.printf("DEVICE CONNECTED (address %u)\n", daddr);

  uint16_t vid = 0;
  uint16_t pid = 0;

  if (tuh_vid_pid_get(daddr, &vid, &pid)) {
    Serial.printf("VID: 0x%04X\n", vid);
    Serial.printf("PID: 0x%04X\n", pid);
  }

  tusb_desc_device_t descriptor = {};

  if (tuh_descriptor_get_device_sync(
          daddr, &descriptor, sizeof(descriptor)
      ) == XFER_RESULT_SUCCESS) {
    Serial.printf("USB version (BCD): 0x%04X\n",
                  descriptor.bcdUSB);
    Serial.printf("Device class: 0x%02X\n",
                  descriptor.bDeviceClass);
    Serial.printf("Subclass: 0x%02X\n",
                  descriptor.bDeviceSubClass);
    Serial.printf("Protocol: 0x%02X\n",
                  descriptor.bDeviceProtocol);
    Serial.printf("Configurations: %u\n",
                  descriptor.bNumConfigurations);
  }

  uint16_t buffer[128] = {};

  if (tuh_descriptor_get_manufacturer_string_sync(
          daddr, LANGUAGE_ID, buffer, sizeof(buffer)
      ) == XFER_RESULT_SUCCESS) {
    Serial.print("Manufacturer: ");
    printUsbString(buffer, 128);
    Serial.println();
  }

  memset(buffer, 0, sizeof(buffer));

  if (tuh_descriptor_get_product_string_sync(
          daddr, LANGUAGE_ID, buffer, sizeof(buffer)
      ) == XFER_RESULT_SUCCESS) {
    Serial.print("Product: ");
    printUsbString(buffer, 128);
    Serial.println();
  }

  memset(buffer, 0, sizeof(buffer));

  if (tuh_descriptor_get_serial_string_sync(
          daddr, LANGUAGE_ID, buffer, sizeof(buffer)
      ) == XFER_RESULT_SUCCESS) {
    Serial.print("Serial: ");
    printUsbString(buffer, 128);
    Serial.println();
  }

  Serial.println("------------------------------------");
}

void tuh_umount_cb(uint8_t daddr) {
  Serial.printf("DEVICE REMOVED (address %u)\n", daddr);
}