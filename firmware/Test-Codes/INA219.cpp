// ZeroTrustUSB: developed with ChatGPT assistance. Existing source credits and licenses remain applicable.
#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_INA219.h>

Adafruit_INA219 ina219(0x40);

void setup() {
  Serial.begin(115200);
  delay(2000);

  Wire.begin(17, 18); // SDA, SCL
  Wire.setClock(100000);

  if (!ina219.begin(&Wire)) {
    Serial.println("INA219 NOT FOUND. Check VCC, GND, SDA and SCL.");
    while (true) {
      delay(1000);
    }
  }

  // For a standard INA219 board with a 0.1-ohm shunt marked R100.
  // This calibration supports up to 16 V and 400 mA.
  ina219.setCalibration_16V_400mA();

  Serial.println("INA219 ready!");
}

void loop() {
  float loadVoltage = ina219.getBusVoltage_V();
  float shuntVoltage = ina219.getShuntVoltage_mV();
  float batteryVoltage = loadVoltage + shuntVoltage / 1000.0f;
  float current = ina219.getCurrent_mA();
  float loadPower = loadVoltage * current;

  Serial.println("----------------------------");
  Serial.printf("Battery voltage: %.3f V\n", batteryVoltage);
  Serial.printf("Load voltage:    %.3f V\n", loadVoltage);
  Serial.printf("Current:         %.3f mA\n", current);
  Serial.printf("Load power:      %.3f mW\n", loadPower);

  delay(1000);
}