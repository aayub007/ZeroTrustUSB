// ZeroTrustUSB: developed with ChatGPT assistance.
// PAM8302A tone test + local speaker controls. Arduino-ESP32 2.0.17.
#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <math.h>
#include "secrets.h"

namespace {
constexpr uint8_t AUDIO_PIN=16, AUDIO_CHANNEL=0, RESOLUTION=10;
constexpr uint32_t FREQUENCY_HZ=800, BEEP_MS=200, INTERVAL_MS=3000;
WebServer server(80);
bool ready=false, playing=false, muted=false;
uint8_t volume=25;
uint32_t lastBeep=0, beepStarted=0, attempt=0;
const char PAGE[] PROGMEM=R"HTML(<!doctype html>
<html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>ZeroTrustUSB speaker</title><style>
body{margin:0;background:#111b1b;color:#edf5f1;font:16px system-ui;display:grid;min-height:100vh;place-items:center}
main{margin:20px;padding:28px;max-width:440px;border:1px solid #52625d;border-radius:20px;background:#25332f}
h1{font-size:26px}p{line-height:1.5;color:#c7d4ce}input{width:100%;accent-color:#e9bc7e;margin:24px 0}button{background:#e9bc7e;color:#18211e;border:0;border-radius:9px;padding:12px 18px;margin:6px 8px 6px 0;font:inherit}output{font-size:28px;font-weight:bold}#status{min-height:48px}button:disabled{opacity:.5}
</style><main><small>ZeroTrustUSB · Physical speaker</small><h1>Speaker test</h1>
<p>800 Hz beep · 200 ms · every 3 seconds</p><label for="volume">Volume <output id="level">—</output></label>
<input id="volume" type="range" min="0" max="100" value="25" disabled>
<div><button id="mute" disabled>Mute</button><button id="beep" disabled>Beep now</button></div>
<p id="status" role="status" aria-live="polite">Connecting…</p><p>Controls the device speaker. The amplifier’s volume knob sets maximum loudness.</p></main>
<script>
const slider=document.querySelector('#volume'),level=document.querySelector('#level'),status=document.querySelector('#status'),mute=document.querySelector('#mute'),beep=document.querySelector('#beep');
let editing=false,pending=null,sending=false;
function render(s){if(!editing){slider.value=s.volume;level.textContent=s.volume+'%'}mute.textContent=s.muted?'Unmute':'Mute';status.textContent=s.ready?(s.muted||s.volume===0?'Muted':s.playing?'Playing beep':'Ready · next beep automatically'):'Speaker initialization failed';slider.disabled=mute.disabled=beep.disabled=!s.ready;}
async function api(path,body){const r=await fetch(path,{method:body?'POST':'GET',headers:body?{'X-Speaker-Control':'1','Content-Type':'application/x-www-form-urlencoded'}:{},body,cache:'no-store'});if(!r.ok)throw Error('Request failed ('+r.status+')');return r.json();}
async function refresh(){try{render(await api('/api/speaker'));}catch(e){status.textContent=e.message;}}
async function set(body){try{render(await api('/api/speaker',body));}catch(e){status.textContent=e.message;}}
async function flush(){if(sending)return;sending=true;try{while(pending!==null){const value=pending;pending=null;await set('volume='+value);}}finally{sending=false;if(pending===null){editing=false;await refresh();}}}
slider.oninput=()=>{editing=true;level.textContent=slider.value+'%';pending=slider.value;flush();};
mute.onclick=()=>set('action=toggle_mute');beep.onclick=()=>set('action=beep');refresh();setInterval(refresh,750);
</script></html>)HTML";

void silence() { ledcWrite(AUDIO_CHANNEL,0);playing=false; }
void applyVolume() {
  if(!ready || !playing) return;
  // Pulse-width control of an 800Hz tone, not PCM gain. Map the fundamental's
  // relative amplitude to duty (0..50%). Sound character/loudness is approximate.
  const uint32_t duty=(muted || !volume)?0:lroundf(asinf(volume/100.0f)*1024.0f/PI);
  ledcWrite(AUDIO_CHANNEL,duty);
}
void beepNow() {
  lastBeep=millis();
  if(!ready || muted || !volume) return;
  Serial.printf("[speaker] Beep attempt %lu: 800 Hz / 200 ms | volume=%u%%\n",(unsigned long)++attempt,volume);
  if(ledcWriteTone(AUDIO_CHANNEL,FREQUENCY_HZ)==0) {
    silence();ready=false;Serial.println("[speaker] PLAY FAILED; output silenced");return;
  }
  beepStarted=millis();playing=true;applyVolume();
}
void serviceBeep() {
  if(playing && uint32_t(millis()-beepStarted)>=BEEP_MS) { silence();Serial.println("[speaker] OFF"); }
  if(ready && !playing && uint32_t(millis()-lastBeep)>=INTERVAL_MS) beepNow();
}
bool authenticated() {
  if(server.authenticate(DASHBOARD_USERNAME,DASHBOARD_PASSWORD)) return true;
  server.requestAuthentication(DIGEST_AUTH,"ZeroTrustUSB speaker");return false;
}
void sendState() {
  server.sendHeader("Cache-Control","no-store");
  server.send(200,"application/json",String("{\"ready\":")+(ready?"true":"false")+
    ",\"playing\":"+(playing?"true":"false")+",\"muted\":"+(muted?"true":"false")+
    ",\"volume\":"+String(volume)+"}");
}
void updateSpeaker() {
  if(!authenticated()) return;
  // Custom header prevents cross-origin HTML forms from changing speaker state.
  if(server.header("X-Speaker-Control")!="1") { server.send(403,"text/plain","Missing speaker-control header");return; }
  if(server.hasArg("volume")) {
    const String value=server.arg("volume");
    if(value.length()==0 || value.length()>3) { server.send(400,"text/plain","Volume must be 0..100");return; }
    for(unsigned i=0;i<value.length();++i) if(value[i]<'0' || value[i]>'9') { server.send(400,"text/plain","Volume must be 0..100");return; }
    const int requested=value.toInt();
    if(requested>100) { server.send(400,"text/plain","Volume must be 0..100");return; }
    volume=uint8_t(requested);applyVolume();Serial.printf("[speaker] Volume=%u%%\n",volume);
  } else if(server.arg("action")=="toggle_mute") {
    muted=!muted;applyVolume();Serial.printf("[speaker] %s\n",muted?"MUTED":"UNMUTED");
  } else if(server.arg("action")=="beep") {
    if(!playing) beepNow(); // Repeated clicks cannot extend an active burst.
  } else { server.send(400,"text/plain","Unknown speaker command");return; }
  sendState();
}
}

void setup() {
  pinMode(AUDIO_PIN,OUTPUT);digitalWrite(AUDIO_PIN,LOW);
  Serial.begin(115200);
  Serial.println("\nPAM8302A speaker test + local dashboard | GPIO16 | Arduino-ESP32 2.0.17 LEDC");
  const double actual=ledcSetup(AUDIO_CHANNEL,FREQUENCY_HZ,RESOLUTION);
  if(actual>0) {
    ledcAttachPin(AUDIO_PIN,AUDIO_CHANNEL);silence();ready=true;
    Serial.printf("[speaker] READY %.1f Hz | 200 ms every 3000 ms | initial volume25%%\n",actual);
  } else Serial.println("[speaker] INIT FAILED; GPIO16 remains LOW");
  lastBeep=millis();
  WiFi.mode(WIFI_AP);
  if(WiFi.softAP(AP_SSID,AP_PASSWORD)) {
    Serial.printf("[Wi-Fi] AP started: %s | dashboard http://%s | existing dashboard login required\n",AP_SSID,WiFi.softAPIP().toString().c_str());
    const char *headers[]={"X-Speaker-Control"};server.collectHeaders(headers,1);
    server.on("/",HTTP_GET,[]{if(authenticated()) { server.sendHeader("Cache-Control","no-store");server.send_P(200,"text/html; charset=utf-8",PAGE); }});
    server.on("/api/speaker",HTTP_GET,[]{if(authenticated()) sendState();});
    server.on("/api/speaker",HTTP_POST,updateSpeaker);
    server.onNotFound([]{server.send(404,"text/plain","Not found");});
    server.begin();
  } else Serial.println("[Wi-Fi] AP FAILED; automatic speaker beeps remain active");
}

void loop() {
  serviceBeep();server.handleClient();serviceBeep();delay(1);
}

