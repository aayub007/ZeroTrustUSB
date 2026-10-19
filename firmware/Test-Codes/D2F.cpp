// ZeroTrustUSB: developed with ChatGPT assistance. Existing source credits and licenses remain applicable.
const int SWITCH_PIN = 2;

void setup() {
  Serial.begin(115200);
  pinMode(SWITCH_PIN, INPUT_PULLUP);
}

void loop() {
  if (digitalRead(SWITCH_PIN) == LOW) {
    Serial.println("PRESSED");
  } else {
    Serial.println("RELEASED");
  }
  delay(200);
}