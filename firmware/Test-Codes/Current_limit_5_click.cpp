// ZeroTrustUSB: developed with ChatGPT assistance. Existing source credits and licenses remain applicable.
#include <Arduino.h>

constexpr int ENABLE_PIN = 48;
constexpr int FAULT_PIN  = 1;

int previousFault = -1;

void setup() {
  Serial.begin(115200);

  pinMode(FAULT_PIN, INPUT_PULLUP);

  digitalWrite(ENABLE_PIN, HIGH);
  pinMode(ENABLE_PIN, OUTPUT);

  delay(1000);
  Serial.println("Current Limit 5 fault test");
}

void loop() {
  int fault = digitalRead(FAULT_PIN);

  if (fault != previousFault) {
    if (fault == HIGH) {
      Serial.println("Normal operation");
    } else {
      Serial.println("FAULT: current limiting or thermal shutdown");
    }

    previousFault = fault;
  }

  delay(20);
}

//reference from ai