#include <Arduino.h>

void setup() {
    Serial.begin(115200);
    delay(1000);
    Serial.println("ZeroTrustUSB ESP32-S3 started");
}

void loop() {
    Serial.println("System status: READY");
    delay(1000);
}