// ZeroTrustUSB: developed with ChatGPT assistance.
// Isolated VEML7700 test. Official Adafruit driver configures the sensor.
#include <Arduino.h>
#include <Wire.h>
#include <WiFi.h>
#include <WebServer.h>
#include <Adafruit_VEML7700.h>
#include <ctype.h>
#include <string.h>
#include <math.h>
#include "secrets.h"

namespace {
constexpr uint8_t ADDRESS = VEML7700_I2CADDR_DEFAULT;
constexpr uint32_t SAMPLE_MS = 1000, SETTLE_MS = 200;
constexpr size_t HISTORY_SIZE = 60;
Adafruit_VEML7700 sensor;
WebServer server(80);
bool i2cReady = false, driverReady = false, sensorReady = false;
bool reporting = false, oneShot = false;
uint32_t configuredAt = 0, sampledAt = 0;
float lastLux = NAN;
uint16_t lastAls = 0, lastWhite = 0;
bool sampleValid = false;
float tamperThresholdLux = NAN; // Intentionally unconfigured: light levels are installation-specific.
float luxHistory[HISTORY_SIZE] = {};
size_t historyCount = 0, historyNext = 0;
char command[16] = {};
size_t commandLength = 0;
bool discardCommand = false;

const char PAGE[] PROGMEM = R"HTML(<!doctype html><html><head><meta name="viewport" content="width=device-width,initial-scale=1"><title>VEML7700 test</title><style>body{margin:0;background:#101827;color:#e5eefb;font:16px system-ui}main{max-width:780px;margin:30px auto;padding:0 18px}section{background:#192334;border:1px solid #2d405b;border-radius:14px;padding:20px;margin:16px 0}h1{margin:0 0 6px}.muted{color:#a9bbd5}.value{font-size:2rem;font-weight:700}.ok{color:#55d6be}.alert{color:#ff8c78}input,button{font:inherit;padding:8px;border-radius:8px;border:1px solid #546987;background:#101827;color:#e5eefb}button{background:#2879d0;cursor:pointer}canvas{width:100%;height:260px;background:#0e1521;border-radius:10px}</style></head><body><main><section><h1>VEML7700-only test</h1><div class="muted">I2C SDA4 / SCL5 • refreshes once per second</div></section><section><div class="muted">Light level</div><div class="value" id="lux">Loading…</div><p id="state" class="muted"></p><div>Raw ALS: <span id="als">—</span> &nbsp; Raw white: <span id="white">—</span></div></section><section><b>Tamper rule</b><p class="muted">Low lux = NORMAL. Lux at or above your threshold = TAMPER. The threshold is not guessed or saved after reboot.</p><input id="threshold" type="number" min="0" step="0.1" placeholder="Set lux threshold"><button onclick="setThreshold()">Apply</button><p id="thresholdState" class="muted"></p></section><section><b>Lux history (last 60 seconds)</b><canvas id="chart" width="740" height="260"></canvas></section></main><script>const $=id=>document.getElementById(id);function draw(a){let c=$('chart'),x=c.getContext('2d'),w=c.width,h=c.height;x.clearRect(0,0,w,h);x.strokeStyle='#2d405b';for(let y=25;y<h;y+=48){x.beginPath();x.moveTo(0,y);x.lineTo(w,y);x.stroke()}if(!a.length)return;let lo=Math.min(...a),hi=Math.max(...a);if(lo===hi){lo=Math.max(0,lo-1);hi+=1}x.strokeStyle='#55d6be';x.lineWidth=3;x.beginPath();a.forEach((v,i)=>{let px=i*w/Math.max(1,a.length-1),py=h-18-(v-lo)*(h-36)/(hi-lo);i?x.lineTo(px,py):x.moveTo(px,py)});x.stroke();x.fillStyle='#a9bbd5';x.fillText(lo.toFixed(1)+' lux',8,h-4);x.fillText(hi.toFixed(1)+' lux',8,13)}async function setThreshold(){let v=$('threshold').value;await fetch('/threshold?lux='+encodeURIComponent(v));update()}async function update(){try{let d=await (await fetch('/api',{cache:'no-store'})).json();$('lux').textContent=d.valid?d.lux.toFixed(3)+' lux':'Unavailable';$('als').textContent=d.valid?d.als:'—';$('white').textContent=d.valid?d.white:'—';$('state').textContent=d.status;$('state').className=d.tamper?'alert':'ok';$('thresholdState').textContent=d.threshold===null?'Threshold not configured: classification is disabled.':('Configured threshold: '+d.threshold.toFixed(1)+' lux');if(d.threshold!==null&&document.activeElement!==$('threshold'))$('threshold').value=d.threshold;draw(d.history)}catch(e){$('state').textContent='Dashboard connection error'}}update();setInterval(update,1000);</script></body></html>)HTML";

const char *errorName(uint8_t code) {
  switch (code) {
    case 0: return "OK";
    case 1: return "buffer/length error";
    case 2: return "address NACK";
    case 3: return "data NACK";
    case 5: return "timeout";
    default: return "bus error";
  }
}

bool tamperDetected() {
  return sampleValid && isfinite(tamperThresholdLux) && lastLux >= tamperThresholdLux;
}

void addLuxHistory(float lux) {
  luxHistory[historyNext] = lux;
  historyNext = (historyNext + 1) % HISTORY_SIZE;
  if (historyCount < HISTORY_SIZE) ++historyCount;
}

void sendDashboard() {
  server.send_P(200, "text/html", PAGE);
}

void sendApi() {
  const bool valid = sampleValid && isfinite(lastLux);
  String status;
  if (!sensorReady) status = "SENSOR ERROR: initialization or I2C read failed.";
  else if (!valid) status = "Waiting for the first valid lux sample.";
  else if (!isfinite(tamperThresholdLux)) status = "Valid light reading; tamper threshold is not configured.";
  else status = tamperDetected() ? "TAMPER: lux is at or above the configured threshold." : "NORMAL: lux is below the configured threshold.";

  String json = "{\"valid\":" + String(valid ? "true" : "false");
  json += ",\"lux\":" + String(valid ? String(lastLux, 4) : "null");
  json += ",\"als\":" + String(valid ? String(lastAls) : "null");
  json += ",\"white\":" + String(valid ? String(lastWhite) : "null");
  json += ",\"tamper\":" + String(tamperDetected() ? "true" : "false");
  json += ",\"threshold\":" + String(isfinite(tamperThresholdLux) ? String(tamperThresholdLux, 4) : "null");
  json += ",\"status\":\"" + status + "\",\"history\":[";
  for (size_t i = 0; i < historyCount; ++i) {
    const size_t index = (historyNext + HISTORY_SIZE - historyCount + i) % HISTORY_SIZE;
    if (i) json += ',';
    json += String(luxHistory[index], 4);
  }
  json += "]}";
  server.send(200, "application/json", json);
}

void setThreshold() {
  const String value = server.arg("lux");
  if (value.length() == 0) {
    tamperThresholdLux = NAN;
    server.send(200, "text/plain", "Tamper threshold cleared");
    return;
  }
  char *end = nullptr;
  const float threshold = strtof(value.c_str(), &end);
  if (end == value.c_str() || *end != '\0' || !isfinite(threshold) || threshold < 0.0f) {
    server.send(400, "text/plain", "Provide a non-negative lux threshold or leave it empty to clear.");
    return;
  }
  tamperThresholdLux = threshold;
  Serial.printf("[Tamper] Threshold set to %.3f lux | low=NORMAL, >= threshold=TAMPER\n", tamperThresholdLux);
  server.send(200, "text/plain", "Tamper threshold applied");
}

void startDashboard() {
  WiFi.mode(WIFI_AP);
  const bool started = WiFi.softAP(AP_SSID, AP_PASSWORD);
  Serial.printf("[Wi-Fi] AP %s | SSID=%s | IP=%s\n", started ? "STARTED" : "FAILED",
                AP_SSID, WiFi.softAPIP().toString().c_str());
  server.on("/", HTTP_GET, sendDashboard);
  server.on("/api", HTTP_GET, sendApi);
  server.on("/threshold", HTTP_GET, setThreshold);
  server.begin();
  Serial.println("[Dashboard] HTTP server started; open the AP IP address in a browser");
}

bool beginI2c() {
  if (!i2cReady) {
    i2cReady = Wire.begin(4, 5, 100000);
    if (i2cReady) Wire.setTimeOut(25);
    else Serial.println("[I2C] Initialization FAILED");
  }
  return i2cReady;
}

void scan() {
  if (!beginI2c()) return;
  Serial.println("[I2C] Scan 0x08..0x77 | SDA4/SCL5 100 kHz | ACK alone is NOT identification");
  unsigned count = 0;
  for (uint8_t address = 0x08; address <= 0x77; ++address) {
    Wire.beginTransmission(address);
    const uint8_t result = Wire.endTransmission();
    if (!result) {
      ++count;
      Serial.printf("[I2C] ACK 0x%02X%s\n", address, address == ADDRESS ? " (expected VEML7700 address)" : "");
    } else if (result != 2) {
      Serial.printf("[I2C] Scan incomplete at 0x%02X: %u (%s); %u ACK(s)\n", address, result, errorName(result), count);
      return;
    }
  }
  Serial.printf("[I2C] Scan complete: %u responding address(es)\n", count);
}

bool readRegister(uint8_t reg, uint16_t &value) {
  // The public Adafruit raw/lux getters do not expose transaction success.
  // Read checked little-endian registers so failed reads cannot appear as 0 lux.
  Wire.beginTransmission(ADDRESS);
  Wire.write(reg);
  const uint8_t result = Wire.endTransmission(false);
  if (result) {
    Serial.printf("[VEML7700] Register 0x%02X selection ERROR: %u (%s)\n", reg, result, errorName(result));
    return false;
  }
  const size_t received = Wire.requestFrom(uint16_t(ADDRESS), size_t(2), true);
  if (received != 2) {
    Serial.printf("[VEML7700] Register 0x%02X READ ERROR: %u/2 bytes\n", reg, unsigned(received));
    while (Wire.available()) Wire.read();
    return false;
  }
  value = uint8_t(Wire.read());
  value |= uint16_t(Wire.read()) << 8;
  return true;
}

bool validConfig() {
  uint16_t config = 0, powerSave = 0;
  if (!readRegister(VEML7700_ALS_CONFIG, config) ||
      !readRegister(VEML7700_ALS_POWER_SAVE, powerSave)) return false;
  // Gain 1x, integration 100ms, shutdown/interrupt OFF, power saving OFF.
  if ((config & 0x1BC3) != 0 || (powerSave & 1) != 0) {
    Serial.printf("[VEML7700] Unexpected configuration: ALS=0x%04X PSM=0x%04X\n", config, powerSave);
    return false;
  }
  return true;
}

bool initializeSensor() {
  sensorReady = false;
  if (!beginI2c()) return false;
  Wire.beginTransmission(ADDRESS);
  const uint8_t result = Wire.endTransmission();
  if (result) {
    Serial.printf("[VEML7700] Initialization FAILED at 0x10: %u (%s); retry with read/start\n", result, errorName(result));
    return false;
  }
  // Reuse the allocated driver after successful begin; do not repeatedly allocate
  // its private register objects when recovering from a disconnect/read error.
  if (!driverReady) driverReady = sensor.begin(&Wire);
  if (!driverReady) {
    Serial.println("[VEML7700] Library initialization FAILED; retry with read/start");
    return false;
  }
  sensor.setGain(VEML7700_GAIN_1);
  sensor.setIntegrationTime(VEML7700_IT_100MS, false);
  sensor.interruptEnable(false);
  sensor.powerSaveEnable(false);
  sensor.enable(true);
  Wire.setClock(100000);
  if (!validConfig()) {
    Serial.println("[VEML7700] Initialization FAILED: settings readback; retry with read/start");
    return false;
  }
  configuredAt = millis();
  sensorReady = true;
  Serial.println("[VEML7700] Initialization SUCCESS | address=0x10 | gain=1x | integration=100 ms | power saving OFF | settings readback matched");
  Serial.println("[VEML7700] No unique identity check; first sample waits 200 ms for integration.");
  return true;
}

void sample() {
  uint16_t als = 0, white = 0;
  if (!validConfig() || !readRegister(VEML7700_ALS_DATA, als) ||
      !readRegister(VEML7700_WHITE_DATA, white)) {
    sensorReady = false;
    sampleValid = false;
    reporting = false;
    Serial.println("[VEML7700] SENSOR ERROR; no lux substituted; reports stopped; use read/start to retry");
    return;
  }
  // Same linear conversion as Adafruit computeLux/getResolution:
  // 0.0036 * (800 / integration_ms) * (2 / gain), here 0.0576 lux/count.
  // Using one checked ALS sample keeps raw counts and lux consistent.
  const float lux = als * (0.0036f * (800.0f / 100.0f) * (2.0f / 1.0f));
  lastLux = lux;
  lastAls = als;
  lastWhite = white;
  sampleValid = true;
  addLuxHistory(lux);
  Serial.printf("[VEML7700 @%lu ms] Enclosure light=%.3f lux | raw ALS=%u counts | raw white=%u counts | gain=1x IT=100ms%s\n",
                (unsigned long)millis(), lux, unsigned(als), unsigned(white),
                als == 65535 ? " | SATURATED: lux unreliable" : "");
}

void help() {
  Serial.println("Complete-line commands (Enter): scan | read | start | stop | h");
  Serial.println("read: one lux/raw sample; start: once per second; stop: stop reports; h: help");
  Serial.println("read/start retry initialization if needed. Reporting initially STOPPED. No Wi-Fi/other modules.");
}

void runCommand() {
  command[commandLength] = '\0';
  char *start = command;
  while (*start == ' ' || *start == '\t') ++start;
  char *end = start + strlen(start);
  while (end > start && (end[-1] == ' ' || end[-1] == '\t')) *--end = '\0';
  if (!strcmp(start, "scan")) scan();
  else if (!strcmp(start, "read")) {
    if (sensorReady || initializeSensor()) oneShot = true;
  } else if (!strcmp(start, "start")) {
    if (sensorReady || initializeSensor()) {
      reporting = true;
      sampledAt = millis();
      Serial.println("[VEML7700] Periodic reporting STARTED (1 second)");
    }
  } else if (!strcmp(start, "stop")) {
    reporting = false;
    oneShot = false;
    Serial.println("[VEML7700] Reporting STOPPED; sensor remains enabled");
  } else if (!strcmp(start, "h")) help();
  else if (*start) Serial.println("Unknown command; send h + Enter");
}
}

void setup() {
  Serial.begin(115200);
  Serial.println("\nVEML7700 ONLY | SDA4/SCL5 100 kHz | Serial 115200");
  startDashboard();
  help();
  scan();
  initializeSensor();
  if (sensorReady) {
    reporting = true;
    Serial.println("[VEML7700] Periodic reporting STARTED (1 second)");
  }
}

void loop() {
  server.handleClient();
  unsigned budget = 32;
  while (budget-- && Serial.available()) {
    const char c = char(Serial.read());
    if (c == '\r' || c == '\n') {
      if (discardCommand) Serial.println("Command too long; ignored. Send h + Enter");
      else if (commandLength) runCommand();
      commandLength = 0;
      discardCommand = false;
    } else if (!discardCommand) {
      if (commandLength < sizeof(command) - 1)
        command[commandLength++] = char(tolower(static_cast<unsigned char>(c)));
      else discardCommand = true;
    }
  }
  const uint32_t now = millis();
  if (sensorReady && uint32_t(now - configuredAt) >= SETTLE_MS &&
      (oneShot || (reporting && uint32_t(now - sampledAt) >= SAMPLE_MS))) {
    oneShot = false;
    sampledAt = now;
    sample();
  }
  delay(1);
}
