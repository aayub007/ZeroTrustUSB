// ZeroTrustUSB: developed with ChatGPT assistance. Existing source credits and licenses remain applicable.
#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_VEML7700.h>

Adafruit_VEML7700 sensor;

void setup() {
  Serial.begin(115200);
  delay(2000);

  Wire.begin(17, 18);  // SDA, SCL
  Wire.setClock(100000);

  if (!sensor.begin(&Wire)) {
    Serial.println("VEML7700 not found.");
    while (true) {
      delay(1000);
    }
  }

  sensor.setGain(VEML7700_GAIN_1_8);
  sensor.setIntegrationTime(VEML7700_IT_100MS);

  Serial.println("VEML7700 ready!");
  delay(200);
}

void loop() {
  Serial.print("Light: ");
  Serial.print(sensor.readLux(), 2);
  Serial.println(" lux");

  delay(500);
}