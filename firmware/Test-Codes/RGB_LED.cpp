// ZeroTrustUSB: developed with ChatGPT assistance. Existing source credits and licenses remain applicable.
#include <Arduino.h>
#include <Adafruit_NeoPixel.h>

constexpr int RGB_PIN = 42;
constexpr int LED_COUNT = 16; // Change to your ring's actual LED count

Adafruit_NeoPixel ring(
  LED_COUNT, RGB_PIN, NEO_GRB + NEO_KHZ800
);

void showColor(uint8_t red, uint8_t green, uint8_t blue) {
  ring.fill(ring.Color(red, green, blue));
  ring.show();
}

void setup() {
  Serial.begin(115200);

  ring.begin();
  ring.setBrightness(20); // Low brightness for testing
  ring.clear();
  ring.show();

  Serial.println("NeoPixel RGB ring test");
}

void loop() {
  Serial.println("RED");
  showColor(255, 0, 0);
  delay(1000);

  Serial.println("GREEN");
  showColor(0, 255, 0);
  delay(1000);

  Serial.println("BLUE");
  showColor(0, 0, 255);
  delay(1000);

  Serial.println("OFF");
  showColor(0, 0, 0);
  delay(1000);
}