// ZeroTrustUSB: developed with ChatGPT assistance.
// Isolated UID/type test: no sector authentication, writes or access control.
#include <Arduino.h>
#include <SPI.h>
#include <WiFi.h>
#include <WebServer.h>
#include <MFRC522.h>
#include <ctype.h>
#include <string.h>
#include "secrets.h"

namespace {
constexpr uint8_t SCK_PIN = 17, MISO_PIN = 18, MOSI_PIN = 16;
constexpr uint8_t SS_PIN = 8, RST_PIN = 9;
constexpr uint32_t POLL_MS = 50;
MFRC522 reader(SS_PIN, RST_PIN);
WebServer server(80);
bool polling = true, communicationPossible = false;
uint32_t polledAt = 0;
uint8_t versionReg = 0;
String lastUid = "None scanned";
String lastCardType = "Unavailable";
uint32_t scanCount = 0;
char command[16] = {};
size_t commandLength = 0;
bool discardCommand = false;

const char PAGE[] PROGMEM = R"HTML(<!doctype html><html><head><meta name="viewport" content="width=device-width,initial-scale=1"><title>RFID test</title><style>body{margin:0;background:#101827;color:#e5eefb;font:16px system-ui}main{max-width:700px;margin:30px auto;padding:0 18px}section{background:#192334;border:1px solid #2d405b;border-radius:14px;padding:20px;margin:16px 0}h1{margin:0 0 6px}.muted{color:#a9bbd5}dl{display:grid;grid-template-columns:170px 1fr;gap:12px;margin:0}dt{color:#a9bbd5}dd{margin:0;font-family:ui-monospace,monospace;overflow-wrap:anywhere}.ok{color:#55d6be}.bad{color:#ff8c78}</style></head><body><main><section><h1>RFID-only test</h1><div class="muted">Read-only UID and card-type display — no role assignment or card writes.</div></section><section><dl><dt>Reader status</dt><dd id="status">Loading…</dd><dt>VersionReg</dt><dd id="version">—</dd><dt>Polling</dt><dd id="polling">—</dd><dt>Latest UID</dt><dd id="uid">—</dd><dt>Card type</dt><dd id="type">—</dd><dt>Read count</dt><dd id="count">—</dd></dl></section></main><script>const $=id=>document.getElementById(id);async function update(){try{let d=await (await fetch('/api',{cache:'no-store'})).json();$('status').textContent=d.status;$('status').className=d.reader?'ok':'bad';$('version').textContent=d.version;$('polling').textContent=d.polling?'ACTIVE':'STOPPED';$('uid').textContent=d.uid;$('type').textContent=d.type;$('count').textContent=d.count}catch(e){$('status').textContent='Dashboard connection error';$('status').className='bad'}}update();setInterval(update,1000);</script></body></html>)HTML";

void sendDashboard() { server.send_P(200, "text/html", PAGE); }

void sendApi() {
  const String status = communicationPossible ? "Reader communication available; scan a supported tag." : "Reader communication error: check power and SPI wiring.";
  String json = "{\"reader\":" + String(communicationPossible ? "true" : "false");
  json += ",\"version\":\"0x" + String(versionReg, HEX) + "\"";
  json += ",\"polling\":" + String(polling ? "true" : "false");
  json += ",\"uid\":\"" + lastUid + "\"";
  json += ",\"type\":\"" + lastCardType + "\"";
  json += ",\"count\":" + String(scanCount);
  json += ",\"status\":\"" + status + "\"}";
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

void version() {
  const uint8_t raw = reader.PCD_ReadRegister(MFRC522::VersionReg);
  versionReg = raw;
  communicationPossible = raw != 0x00 && raw != 0xFF;
  Serial.printf("[RFID] VersionReg=0x%02X | ", raw);
  switch (raw) {
    case 0x00:
    case 0xFF:
      Serial.println("communication/power problem: check 3V3, GND, SPI, SS8 and RST9");
      break;
    case 0x90: Serial.println("MFRC522 version 0.0 reported"); break;
    case 0x91: Serial.println("MFRC522 version 1.0 reported"); break;
    case 0x92: Serial.println("MFRC522 version 2.0 reported"); break;
    case 0x88: Serial.println("clone version code reported (library-recognized 0x88)"); break;
    case 0x12: Serial.println("counterfeit version code reported by library mapping; not a functional test"); break;
    default:
      Serial.println("UNKNOWN version; not automatically defective; try a supported card");
      break;
  }
  Serial.println("[RFID] Version readback alone does not verify RF/card operation or authenticity.");
}

void initializeReader() {
  reader.PCD_Init();
  delay(4); // Library example allows additional module settling after init.
  version();
}

void help() {
  Serial.println("Complete-line commands (Enter): version | start | stop | h");
  Serial.println("Polling starts automatically; start resumes (reinitializes if version was 00/FF).");
  Serial.println("Present one supported 13.56 MHz ISO14443A card at a time.");
  Serial.println("After a read, REMOVE the card from the RF field, then tap again to rescan.");
  Serial.println("Held cards are halted, not repeatedly awakened. stop pauses polling; antenna remains on.");
  Serial.println("UID/type only: no sector authentication, card writes, role enrollment or access grants.");
}

void pollCard() {
  if (!reader.PICC_IsNewCardPresent()) return;
  if (!reader.PICC_ReadCardSerial()) {
    reader.PCD_StopCrypto1();
    Serial.println("[RFID] Card response detected but UID selection/read FAILED; remove and retry one card");
    return;
  }
  Serial.print("[RFID] UID=");
  String uid;
  for (uint8_t i = 0; i < reader.uid.size; ++i) {
    if (i) Serial.print(':');
    Serial.printf("%02X", reader.uid.uidByte[i]);
    if (i) uid += ':';
    char byteText[3];
    snprintf(byteText, sizeof(byteText), "%02X", reader.uid.uidByte[i]);
    uid += byteText;
  }
  const MFRC522::PICC_Type type = reader.PICC_GetType(reader.uid.sak);
  lastUid = uid;
  lastCardType = reader.PICC_GetTypeName(type);
  ++scanCount;
  Serial.printf(" | UID length=%u bytes | SAK=0x%02X | PICC type=", unsigned(reader.uid.size), reader.uid.sak);
  Serial.println(reader.PICC_GetTypeName(type));
  const MFRC522::StatusCode halted = reader.PICC_HaltA();
  reader.PCD_StopCrypto1();
  if (halted != MFRC522::STATUS_OK) {
    Serial.print("[RFID] Halt warning: ");
    Serial.println(reader.GetStatusCodeName(halted));
  }
  Serial.println("[RFID] Read complete; remove card before scanning it again. UID is copyable, not authentication.");
}

void runCommand() {
  command[commandLength] = '\0';
  char *start = command;
  while (*start == ' ' || *start == '\t') ++start;
  char *end = start + strlen(start);
  while (end > start && (end[-1] == ' ' || end[-1] == '\t')) *--end = '\0';
  if (!strcmp(start, "version")) version();
  else if (!strcmp(start, "start")) {
    if (!communicationPossible) initializeReader();
    polling = true;
    Serial.println(communicationPossible ? "[RFID] Polling STARTED; tap a card" : "[RFID] Polling requested but reader unavailable; fix wiring then send start");
  } else if (!strcmp(start, "stop")) {
    polling = false;
    reader.PCD_StopCrypto1();
    Serial.println("[RFID] Polling STOPPED; remove any previously read card before resuming");
  } else if (!strcmp(start, "h")) help();
  else if (*start) Serial.println("Unknown command; send h + Enter");
}
}

void setup() {
  Serial.begin(115200);
  Serial.println("\nMFRC522/RC522 ONLY | Serial 115200 | Wi-Fi dashboard; no other modules");
  startDashboard();
  Serial.println("Wiring: 3.3V->3V3, GND->GND, MOSI->GPIO16, SCK->GPIO17, MISO->GPIO18");
  Serial.println("SDA/SS->GPIO8 (SPI select, NOT I2C), RST->GPIO9, IRQ unconnected");
  Serial.printf("[SPI] Clock=%lu Hz | MODE0 MSB first; library manages transactions\n", (unsigned long)MFRC522_SPICLOCK);
  digitalWrite(SS_PIN, HIGH);
  pinMode(SS_PIN, OUTPUT);
  SPI.begin(SCK_PIN, MISO_PIN, MOSI_PIN, SS_PIN);
  initializeReader();
  help();
  Serial.println(communicationPossible ? "[RFID] Automatic polling STARTED; tap a card" : "[RFID] Polling requested but unavailable; fix wiring then send start");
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
  if (polling && communicationPossible && uint32_t(millis() - polledAt) >= POLL_MS) {
    polledAt = millis();
    pollCard();
  }
  delay(1);
}
