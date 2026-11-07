// ZeroTrustUSB: developed with ChatGPT assistance. Existing source credits and licenses remain applicable.
#include <Arduino.h>
#include "../include/usb_switch_pins.h"

constexpr int USB_SELECT  = UsbSwitchPins::S;
constexpr int USB_DISABLE = UsbSwitchPins::OE;

enum class UsbState {
  BLOCKED,
  INSPECTING,
  COMPUTER
};

UsbState state = UsbState::BLOCKED;

void blockUsb() {
  digitalWrite(USB_DISABLE, HIGH);
  state = UsbState::BLOCKED;

  Serial.println("BLOCKED: USB data disconnected from both hosts.");
}

void startInspection() {
  // Disconnect both hosts before selecting MAX3421E.
  digitalWrite(USB_DISABLE, HIGH);
  delay(1000);

  digitalWrite(USB_SELECT, LOW);  // PORT1: MAX3421E
  digitalWrite(USB_DISABLE, LOW);

  state = UsbState::INSPECTING;
  Serial.println("INSPECTION PATH: USB connected to MAX3421E.");
  Serial.println("Sample only: no device information is checked here.");
}

void approveDemo() {
  if (state != UsbState::INSPECTING) {
    Serial.println("Send i first to select the inspection path.");
    return;
  }

  // Disconnect MAX3421E before connecting the computer.
  digitalWrite(USB_DISABLE, HIGH);
  Serial.println("Disconnecting inspection path...");
  delay(1000);

  digitalWrite(USB_SELECT, HIGH); // PORT2: computer
  digitalWrite(USB_DISABLE, LOW);

  state = UsbState::COMPUTER;
  Serial.println("MANUAL DEMO APPROVAL: USB connected to computer.");
}

void printMenu() {
  Serial.println();
  Serial.println("ZeroTrustUSB - TS3USB30 control demonstration");
  Serial.println("i = select MAX3421E inspection path");
  Serial.println("a = simulate approval and select computer");
  Serial.println("b = block / simulate rejection or removal");
  Serial.println("h = show commands");
  Serial.println();
}

void setup() {
  // Start with both data paths disabled.
  digitalWrite(USB_DISABLE, HIGH);
  pinMode(USB_DISABLE, OUTPUT);

  digitalWrite(USB_SELECT, LOW);
  pinMode(USB_SELECT, OUTPUT);

  Serial.begin(115200);
  delay(1500);

  printMenu();
  blockUsb();
}

void loop() {
  if (!Serial.available()) {
    return;
  }

  char command = Serial.read();

  switch (command) {
    case 'i':
    case 'I':
      startInspection();
      break;

    case 'a':
    case 'A':
      approveDemo();
      break;

    case 'b':
    case 'B':
      blockUsb();
      break;

    case 'h':
    case 'H':
      printMenu();
      break;

    default:
      break;
  }
}
