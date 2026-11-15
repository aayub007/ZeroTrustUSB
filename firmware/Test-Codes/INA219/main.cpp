// Temporary INA219-only measurement test.
// ESP32 5V -> VIN+ -> VIN- -> 10 kOhm -> ESP32 GND.
#include <Arduino.h>
#include <Wire.h>
#include <WiFi.h>
#include <WebServer.h>
#include <Adafruit_INA219.h>
#include "secrets.h"

namespace {
constexpr uint8_t SDA_PIN = 4;
constexpr uint8_t SCL_PIN = 5;
constexpr uint8_t INA_ADDRESS = 0x40;
constexpr size_t HISTORY_SIZE = 60;
Adafruit_INA219 ina219(INA_ADDRESS);
WebServer server(80);
bool inaReady = false;
uint32_t lastSampleAt = 0;
float busVoltageV = NAN;
float shuntVoltageMv = NAN;
float currentMa = NAN;
float busHistory[HISTORY_SIZE] = {};
size_t historyCount = 0;
size_t historyNext = 0;

const char PAGE[] PROGMEM = R"HTML(<!doctype html><html><head><meta name="viewport" content="width=device-width,initial-scale=1"><title>INA219 test</title><style>body{margin:0;background:#101827;color:#e5eefb;font:16px system-ui}main{max-width:760px;margin:30px auto;padding:0 18px}section{background:#192334;border:1px solid #2d405b;border-radius:14px;padding:20px;margin:16px 0}h1{margin:0 0 6px}.muted{color:#a9bbd5}.row{display:flex;gap:12px;flex-wrap:wrap}.value{font-size:1.7rem;font-weight:700}canvas{width:100%;height:260px;background:#0e1521;border-radius:10px}</style></head><body><main><section><h1>INA219-only test</h1><div class="muted">I2C SDA4 / SCL5 • 10 kΩ load • updates once per second</div></section><section><div class="row"><div><div class="muted">Bus voltage</div><div class="value" id="bus">Loading…</div></div><div><div class="muted">Shunt voltage</div><div class="value" id="shunt">Loading…</div></div><div><div class="muted">Current</div><div class="value" id="current">Loading…</div></div></div><p class="muted" id="state"></p></section><section><b>Bus voltage history (last 60 seconds)</b><canvas id="chart" width="720" height="260"></canvas></section></main><script>const $=id=>document.getElementById(id);function chart(a){let c=$('chart'),x=c.getContext('2d'),w=c.width,h=c.height;x.clearRect(0,0,w,h);x.strokeStyle='#2d405b';for(let y=30;y<h;y+=50){x.beginPath();x.moveTo(0,y);x.lineTo(w,y);x.stroke()}if(!a.length)return;let lo=Math.min(...a),hi=Math.max(...a);if(lo===hi){lo-=.05;hi+=.05}x.strokeStyle='#55d6be';x.lineWidth=3;x.beginPath();a.forEach((v,i)=>{let px=i*w/Math.max(1,a.length-1),py=h-18-(v-lo)*(h-36)/(hi-lo);i?x.lineTo(px,py):x.moveTo(px,py)});x.stroke();x.fillStyle='#a9bbd5';x.fillText(lo.toFixed(3)+' V',8,h-5);x.fillText(hi.toFixed(3)+' V',8,14)}async function update(){try{let d=await (await fetch('/api',{cache:'no-store'})).json();$('bus').textContent=d.valid?d.bus.toFixed(3)+' V':'Unavailable';$('shunt').textContent=d.valid?d.shunt.toFixed(3)+' mV':'Unavailable';$('current').textContent=d.valid?d.current.toFixed(3)+' mA':'Unavailable';$('state').textContent=d.status;chart(d.history)}catch(e){$('state').textContent='Dashboard connection error'}}update();setInterval(update,1000);</script></body></html>)HTML";

const char* i2cError(uint8_t code) {
  switch (code) {
    case 0: return "OK";
    case 1: return "buffer/length error";
    case 2: return "address NACK";
    case 3: return "data NACK";
    case 5: return "timeout";
    default: return "bus error";
  }
}

void scanI2c() {
  uint8_t found = 0;
  Serial.println("[I2C] Scan SDA4/SCL5 at 100 kHz; an ACK is not device identity");
  for (uint8_t address = 0x08; address <= 0x77; ++address) {
    Wire.beginTransmission(address);
    const uint8_t result = Wire.endTransmission();
    if (result == 0) {
      ++found;
      Serial.printf("[I2C] ACK 0x%02X%s\n", address, address == INA_ADDRESS ? " (expected INA219 address)" : "");
    } else if (result != 2) {
      Serial.printf("[I2C] Scan error at 0x%02X: %u (%s)\n", address, result, i2cError(result));
    }
  }
  Serial.printf("[I2C] Scan complete: %u responding address(es)\n", found);
}

void initializeIna219() {
  Wire.beginTransmission(INA_ADDRESS);
  const uint8_t ack = Wire.endTransmission();
  Serial.printf("[INA219] Address 0x40 %s", ack == 0 ? "ACKNOWLEDGED" : "NOT ACKNOWLEDGED");
  if (ack != 0) {
    Serial.printf(": %u (%s)\n", ack, i2cError(ack));
    return;
  }
  Serial.println("; attempting library initialization");
  if (ina219.begin(&Wire) && ina219.success()) {
    // Explicit standard Adafruit 0.1-ohm shunt / 32 V / 2 A calibration.
    ina219.setCalibration_32V_2A();
    inaReady = ina219.success();
    Serial.printf("[INA219] Initialization %s | calibration: 32 V / 2 A, 0.1 ohm shunt\n",
                  inaReady ? "SUCCESS" : "FAILED while setting calibration");
  } else {
    Serial.println("[INA219] Initialization FAILED after address ACK");
  }
}

void addHistory(float sample) {
  busHistory[historyNext] = sample;
  historyNext = (historyNext + 1) % HISTORY_SIZE;
  if (historyCount < HISTORY_SIZE) ++historyCount;
}

void sendDashboard() {
  server.send_P(200, "text/html", PAGE);
}

void sendApi() {
  const bool valid = inaReady && isfinite(busVoltageV) && isfinite(shuntVoltageMv) && isfinite(currentMa);
  String json = "{\"valid\":" + String(valid ? "true" : "false");
  json += ",\"bus\":" + String(valid ? String(busVoltageV, 4) : "null");
  json += ",\"shunt\":" + String(valid ? String(shuntVoltageMv, 4) : "null");
  json += ",\"current\":" + String(valid ? String(currentMa, 4) : "null");
  json += ",\"status\":\"" + String(inaReady ? "INA219 initialized; measurements are from the wired 10 kOhm test load." : "INA219 is unavailable.") + "\"";
  json += ",\"history\":[";
  for (size_t i = 0; i < historyCount; ++i) {
    const size_t index = (historyNext + HISTORY_SIZE - historyCount + i) % HISTORY_SIZE;
    if (i) json += ',';
    json += String(busHistory[index], 4);
  }
  json += "]}";
  server.send(200, "application/json", json);
}

void startDashboard() {
  WiFi.mode(WIFI_AP);
  const bool started = WiFi.softAP(AP_SSID, AP_PASSWORD);
  Serial.printf("[Wi-Fi] AP %s | SSID=%s | IP=%s\n", started ? "STARTED" : "FAILED",
                AP_SSID, WiFi.softAPIP().toString().c_str());
  server.on("/", HTTP_GET, sendDashboard);
  server.on("/api", HTTP_GET, sendApi);
  server.begin();
  Serial.println("[Dashboard] HTTP server started; open the AP IP address in a browser");
}

void printMeasurement() {
  const float freshBusVoltageV = ina219.getBusVoltage_V();
  const bool busOk = ina219.success();
  const float freshShuntVoltageMv = ina219.getShuntVoltage_mV();
  const bool shuntOk = ina219.success();
  const float freshCurrentMa = ina219.getCurrent_mA();
  const bool currentOk = ina219.success();

  if (!busOk || !shuntOk || !currentOk) {
    Serial.printf("[INA219] READ FAILED | bus=%s shunt=%s current=%s; no stale value reported\n",
                  busOk ? "OK" : "FAILED", shuntOk ? "OK" : "FAILED",
                  currentOk ? "OK" : "FAILED");
    return;
  }
  busVoltageV = freshBusVoltageV;
  shuntVoltageMv = freshShuntVoltageMv;
  currentMa = freshCurrentMa;
  addHistory(busVoltageV);
  Serial.printf("[INA219] Bus: %.3f V | Shunt: %.3f mV | Current: %.3f mA\n",
                busVoltageV, shuntVoltageMv, currentMa);
}
}

void setup() {
  Serial.begin(115200);
  delay(50);
  Serial.println("\nINA219 ONLY TEST | no USB, MAX, TS3, or power-switch control");
  startDashboard();
  const bool i2c = Wire.begin(SDA_PIN, SCL_PIN, 100000);
  Serial.printf("[I2C] Initialization %s | SDA4 SCL5 100 kHz\n", i2c ? "SUCCESS" : "FAILED");
  if (!i2c) return;
  Wire.setTimeOut(25);
  scanI2c();
  initializeIna219();
}

void loop() {
  server.handleClient();
  if (inaReady && uint32_t(millis() - lastSampleAt) >= 1000) {
    lastSampleAt = millis();
    printMeasurement();
  }
}
