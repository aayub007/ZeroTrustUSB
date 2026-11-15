// ZeroTrustUSB: developed with ChatGPT assistance.
// Adafruit #5871 / TI TS3USB30: OE HIGH disconnects; S LOW=PORT1, HIGH=PORT2.
#include <Arduino.h>
#include <ctype.h>
#include <string.h>

namespace {
constexpr uint8_t OE_PIN = 41, SELECT_PIN = 40;
// Conservative GPIO sequencing gap, not a USB detach/re-enumeration guarantee.
constexpr uint32_t SETTLE_US = 10;
enum class State { Off, Host, Pc };
State requested = State::Off;
bool sequenceCompleted = false;
char command[16] = {};
size_t commandLength = 0;
bool discardCommand = false;

const char *stateName(State state) {
  switch (state) {
    case State::Host: return "HOST / PORT1";
    case State::Pc: return "PC / PORT2";
    default: return "OFF / both data paths disconnected";
  }
}

void status() {
  const int oe = digitalRead(OE_PIN), select = digitalRead(SELECT_PIN);
  const int expectedOe = requested == State::Off ? HIGH : LOW;
  const int expectedSelect = requested == State::Pc ? HIGH : LOW;
  Serial.printf("[USB switch] Requested=%s | expected OE=%s S=%s | GPIO sequence=%s\n",
                stateName(requested), expectedOe == HIGH ? "HIGH" : "LOW",
                expectedSelect == HIGH ? "HIGH" : "LOW", sequenceCompleted ? "completed" : "not completed");
  Serial.printf("[GPIO readback] OE41=%s | S40=%s | matches request=%s\n",
                oe == HIGH ? "HIGH" : "LOW", select == HIGH ? "HIGH" : "LOW",
                oe == expectedOe && select == expectedSelect ? "YES" : "NO");
  Serial.println("GPIO readback does NOT verify the internal switch/data path or successful USB traffic. No USB device/host is initialized.");
}

void selectState(State next) {
  requested = next;
  sequenceCompleted = false;
  // Always disable before changing S, including when returning to OFF.
  digitalWrite(OE_PIN, HIGH);
  delayMicroseconds(SETTLE_US);
  if (digitalRead(OE_PIN) != HIGH) {
    Serial.println("[USB switch] OE HIGH readback FAILED; S unchanged, enable step skipped. Check wiring/contention.");
    status();
    return;
  }
  const int select = next == State::Pc ? HIGH : LOW;
  digitalWrite(SELECT_PIN, select);
  delayMicroseconds(SETTLE_US);
  if (digitalRead(SELECT_PIN) != select) {
    Serial.println("[USB switch] S readback differs from request; OE remains requested HIGH, enable step skipped.");
    status();
    return;
  }
  if (next != State::Off) digitalWrite(OE_PIN, LOW);
  sequenceCompleted = true;
  status();
}

void help() {
  Serial.println("Complete-line commands (press Enter): off | host | pc | s | h");
  Serial.println("off: OE HIGH, S LOW; request both DATA paths disconnected");
  Serial.println("host: disable, S LOW (PORT1), then OE LOW");
  Serial.println("pc: disable, S HIGH (PORT2), then OE LOW");
  Serial.println("s: requested state + actual GPIO readbacks; h: help. No automatic cycling.");
  Serial.println("This switches USB DATA only, not 5V power. USB-C and all data pins are currently disconnected.");
}

void runCommand() {
  command[commandLength] = '\0';
  char *start = command;
  while (*start == ' ' || *start == '\t') ++start;
  char *end = start + strlen(start);
  while (end > start && (end[-1] == ' ' || end[-1] == '\t')) *--end = '\0';
  if (!strcmp(start, "off")) selectState(State::Off);
  else if (!strcmp(start, "host")) selectState(State::Host);
  else if (!strcmp(start, "pc")) selectState(State::Pc);
  else if (!strcmp(start, "s")) status();
  else if (!strcmp(start, "h")) help();
  else if (*start) Serial.println("Unknown command; no state change. Send h + Enter.");
}
}

void setup() {
  // External 10k OE->ESP32 3V3 pull-up is required as wired by the user.
  // Establish disabled control before Serial or SELECT output initialization.
  digitalWrite(OE_PIN, HIGH);
  pinMode(OE_PIN, OUTPUT);
  digitalWrite(OE_PIN, HIGH);
  digitalWrite(SELECT_PIN, LOW);
  pinMode(SELECT_PIN, OUTPUT);
  digitalWrite(SELECT_PIN, LOW);
  Serial.begin(115200);
  Serial.println("\nAdafruit TS3USB30 #5871 ONLY | GPIO control test | Serial 115200");
  Serial.println("5V->external regulated 5V; GND->common supply/ESP32 GND; OE->GPIO41; S->GPIO40");
  Serial.println("External 10k pull-up: OE->ESP32 3V3. USB-C/data pins and other modules disconnected.");
  Serial.println("TI truth table: OE HIGH -> disconnect; OE LOW/S LOW -> PORT1; OE LOW/S HIGH -> PORT2.");
  Serial.println("No Wi-Fi, USB host, filesystem or other hardware initialized. Control state does not prove USB routing.");
  selectState(State::Off);
  help();
}

void loop() {
  unsigned budget = 32;
  while (budget-- && Serial.available()) {
    const char c = char(Serial.read());
    if (c == '\r' || c == '\n') {
      if (discardCommand) Serial.println("Command too long; ignored, no state change. Send h + Enter.");
      else if (commandLength) runCommand();
      commandLength = 0;
      discardCommand = false;
    } else if (!discardCommand) {
      if (commandLength < sizeof(command) - 1)
        command[commandLength++] = char(tolower(static_cast<unsigned char>(c)));
      else discardCommand = true;
    }
  }
  delay(1);
}
