// ZeroTrustUSB: developed with ChatGPT assistance.
// Pololu #3729 (usb09b), manual control only. No voltage measurements.
#include <Arduino.h>

namespace {
constexpr uint8_t PR1 = 21;
constexpr uint8_t ST = 47;
bool requestVin1 = false; // Defined startup request: VIN2 / PR1 LOW.

void printStatus() {
  const int pr1 = digitalRead(PR1);
  const int st = digitalRead(ST);
  Serial.printf("[TPS2116] Requested=%s | PR1 GPIO21=%s | ST GPIO47=%s\n",
                requestVin1 ? "VIN1" : "VIN2", pr1 == HIGH ? "HIGH" : "LOW",
                st == HIGH ? "HIGH" : "LOW");
  Serial.println(st == HIGH
    ? "ST HIGH: consistent with VIN1 selected, only when TPS input power is present."
    : "ST LOW: can indicate VIN2 selected OR shutdown; not automatically a fault.");
  if (pr1 != (requestVin1 ? HIGH : LOW))
    Serial.println("PR1 readback differs from request; check GPIO21 wiring/contention.");
  Serial.println("VIN1/VIN2/VOUT are NOT measured. With no TPS input power, ST is NOT evidence of switching success.");
}

void printHelp() {
  Serial.println("1: request VIN1 (PR1 HIGH)");
  Serial.println("2: request VIN2 (PR1 LOW)");
  Serial.println("s: print request and raw ST status; h: help");
  Serial.println("MODE is hardwired to 3V3. ST uses the external 10k pull-up to 3V3.");
  Serial.println("No automatic switching. USB powers ESP32 only, not TPS inputs.");
  Serial.println("Pololu #3729 USB-C is VIN2: do not attach independent supplies to USB-C and VIN2 together.");
}
}

void setup() {
  digitalWrite(PR1, LOW);
  pinMode(PR1, OUTPUT);
  digitalWrite(PR1, LOW);
  pinMode(ST, INPUT); // External 10k pull-up already installed; never drive ST.
  Serial.begin(115200);
  Serial.println("\nTPS2116-only serial test | Pololu #3729 usb09b");
  Serial.println("Startup request: VIN2 / PR1 LOW. TPS VIN1/VIN2 initially unpowered; VOUT has no load.");
  printHelp();
  printStatus();
}

void loop() {
  unsigned budget = 16;
  while (budget-- && Serial.available()) {
    const char command = static_cast<char>(Serial.read());
    if (command == '1' || command == '2') {
      requestVin1 = command == '1';
      digitalWrite(PR1, requestVin1 ? HIGH : LOW);
      printStatus(); // Snapshot, not a voltage or switching-success assertion.
    } else if (command == 's' || command == 'S') printStatus();
    else if (command == 'h' || command == 'H') printHelp();
    else if (command != '\r' && command != '\n' && command != ' ' && command != '\t')
      Serial.println("Unknown command. Send h for help.");
  }
  delay(1);
}
