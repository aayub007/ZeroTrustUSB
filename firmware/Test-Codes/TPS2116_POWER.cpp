// ZeroTrustUSB: developed with ChatGPT assistance. Existing source credits and licenses remain applicable.
#include <Arduino.h>

constexpr int TPS_SELECT = 21;
constexpr int TPS_STATUS = 47;

void showStatus() {
  Serial.print("TPS status: ");
  if (digitalRead(TPS_STATUS) == HIGH) {
    Serial.println("VIN1 / PC_USB_5V selected");
  } else {
    Serial.println("VIN2 / SYS_5V, or output inactive");
  }
}

void setup() {
  Serial.begin(115200);

  // Start with SYS_5V selected.
  digitalWrite(TPS_SELECT, LOW);
  pinMode(TPS_SELECT, OUTPUT);
  pinMode(TPS_STATUS, INPUT_PULLUP);

  delay(1000);
  Serial.println("TPS2116 test");
  Serial.println("Send 1: select PC_USB_5V");
  Serial.println("Send 2: select SYS_5V");
  Serial.println("Send s: read status");
  showStatus();
}

void loop() {
  if (Serial.available()) {
    char command = Serial.read();

    if (command == '1') {
      digitalWrite(TPS_SELECT, HIGH);
      Serial.println("Requested VIN1 / PC_USB_5V");
      delay(20);
      showStatus();
    } else if (command == '2') {
      digitalWrite(TPS_SELECT, LOW);
      Serial.println("Requested VIN2 / SYS_5V");
      delay(20);
      showStatus();
    } else if (command == 's' || command == 'S') {
      showStatus();
    }
  }
}