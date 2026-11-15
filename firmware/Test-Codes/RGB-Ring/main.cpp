// Temporary Adafruit #1643 NeoPixel ring-only test.
// GPIO42 -> 330 ohm series resistor -> DIN; ring +5 V has common ESP32 GND.
#include <Arduino.h>
#include <Adafruit_NeoPixel.h>

namespace {
constexpr uint8_t DATA_PIN = 42;
constexpr uint16_t PIXEL_COUNT = 12;
constexpr uint8_t BRIGHTNESS = 10;
constexpr uint32_t STATE_MS = 1000;

Adafruit_NeoPixel ring(PIXEL_COUNT, DATA_PIN, NEO_GRB + NEO_KHZ800);

enum class State : uint8_t { Red, Green, Blue, Off };
State state = State::Red;
uint32_t stateStartedAt = 0;

const char *stateName(State value) {
  switch (value) {
    case State::Red: return "RED";
    case State::Green: return "GREEN";
    case State::Blue: return "BLUE";
    default: return "OFF";
  }
}

void showState(State next) {
  state = next;
  ring.clear();
  switch (state) {
    case State::Red: ring.fill(ring.Color(255, 0, 0)); break;
    case State::Green: ring.fill(ring.Color(0, 255, 0)); break;
    case State::Blue: ring.fill(ring.Color(0, 0, 255)); break;
    case State::Off: break;
  }
  ring.show();
  stateStartedAt = millis();
  Serial.printf("[RGB] All %u LEDs: %s | brightness=%u/255\n",
                PIXEL_COUNT, stateName(state), BRIGHTNESS);
}

void advanceState() {
  switch (state) {
    case State::Red: showState(State::Green); break;
    case State::Green: showState(State::Blue); break;
    case State::Blue: showState(State::Off); break;
    case State::Off: showState(State::Red); break;
  }
}
}

void setup() {
  Serial.begin(115200);
  Serial.println("\nAdafruit #1643 12-LED NeoPixel ring ONLY | no other modules");
  Serial.println("[RGB] DATA=GPIO42 through 330 ohm | +5V external rail | common GND");
  Serial.println("[RGB] Format=GRB, 800 kHz | repeating red, green, blue, off every 1 second");
  ring.begin();
  ring.setBrightness(BRIGHTNESS);
  showState(State::Red);
}

void loop() {
  if (uint32_t(millis() - stateStartedAt) >= STATE_MS) advanceState();
}
