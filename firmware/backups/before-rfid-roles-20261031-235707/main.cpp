// ZeroTrustUSB: developed with ChatGPT assistance.
// PAM8302A buffered WAV/tone playback + local speaker controls.
#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <LittleFS.h>
#include "speaker_feedback.h"
#include "enclosure_light.h"
#include "secrets.h"

namespace {
constexpr uint32_t INTERVAL_MS=3000;
WebServer server(80);
bool muted=false, autoBeep=false; // Voice diagnosis starts quiet; no repeating tones.
uint8_t volume=25;
uint32_t lastBeep=0;
EnclosureLight enclosureLight;
bool i2cReady=false, tamperLatched=false, lightAudioPending=false;
constexpr float TAMPER_LUX=3.0f;
// Sensor errors preserve the latch: error -> dark must not replay the same event.
constexpr bool nextTamperLatch(bool latched,bool valid,float lux) {
  return valid?lux<TAMPER_LUX:latched;
}
constexpr bool newTamperEvent(bool latched,bool valid,float lux) {
  return valid && lux<TAMPER_LUX && !latched;
}
static_assert(newTamperEvent(false,true,2.99f) && !newTamperEvent(false,true,3.0f),"3 lux boundary");
static_assert(!newTamperEvent(nextTamperLatch(false,true,1.0f),true,1.0f),"No repeated dark alert");
static_assert(!newTamperEvent(nextTamperLatch(true,false,0),true,1.0f),"Sensor error must not re-arm");
static_assert(newTamperEvent(nextTamperLatch(true,true,3.0f),true,1.0f),"Normal re-arms next dark event");
static_assert(!newTamperEvent(false,false,0),"Missing reading is not zero lux");
const char *tamperState() {
  return !enclosureLight.available?"SENSOR ERROR":tamperLatched?"TAMPER DETECTED":"NORMAL";
}
void serviceLight() {
  if(i2cReady && enclosureLight.poll(millis(),uint64_t(millis()))) {
    const bool valid=enclosureLight.available && isfinite(enclosureLight.lux) && enclosureLight.lux>=0;
    enclosureLight.available=valid;
    const bool event=newTamperEvent(tamperLatched,valid,enclosureLight.lux);
    const bool recovered=valid && tamperLatched && enclosureLight.lux>=TAMPER_LUX;
    tamperLatched=nextTamperLatch(tamperLatched,valid,enclosureLight.lux);
    if(event) {
      autoBeep=false;lightAudioPending=true;
      Serial.println("[tamper event] TAMPER DETECTED: below3 lux; requesting Fah ONCE");
    }
    if(recovered) {
      lightAudioPending=false;
      Serial.println("[tamper event] NORMAL: >=3 lux; next tamper alert re-armed; no automatic normal sound");
    }
    if(valid) Serial.printf("[light] Enclosure light: %.2f lux | %s | sample=%lu\n",enclosureLight.lux,tamperState(),(unsigned long)enclosureLight.sampleId);
    else Serial.println("[light] SENSOR ERROR: no valid lux reading; alert latch preserved");
  }
  // Defer only until the worker is initialized, never enqueue on every sample.
  if(lightAudioPending && tamperLatched && SpeakerAudio::snapshot().ready && SpeakerAudio::request(SpeakerAudio::Command::Fah)) {
    lightAudioPending=false;
    Serial.println("[light audio] Fah queued once at current volume/mute setting");
  }
}
const char PAGE[] PROGMEM=R"HTML(<!doctype html>
<html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>ZeroTrustUSB speaker</title><style>
body{margin:0;background:#111b1b;color:#edf5f1;font:16px system-ui;display:grid;min-height:100vh;place-items:center}
main{margin:20px;padding:28px;max-width:440px;border:1px solid #52625d;border-radius:20px;background:#25332f}
h1{font-size:26px}p{line-height:1.5;color:#c7d4ce}input{width:100%;accent-color:#e9bc7e;margin:24px 0}button{background:#e9bc7e;color:#18211e;border:0;border-radius:9px;padding:12px 18px;margin:6px 8px 6px 0;font:inherit}output{font-size:28px;font-weight:bold}#status{min-height:48px}button:disabled{opacity:.5}
</style><main><small>ZeroTrustUSB · Physical speaker</small><h1>Speaker test</h1>
<section aria-label="Enclosure light"><h2>Enclosure light</h2><output id="lux">—</output><p id="tamper" role="status" aria-live="polite">SENSOR ERROR</p><small>Below 3 lux triggers a tamper alert. Test threshold; no USB switching.</small></section>
<p>800 Hz beep · 200 ms · every 3 seconds</p><label for="volume">Volume <output id="level">—</output></label>
<input id="volume" type="range" min="0" max="100" value="25" disabled>
<div><button id="mute" disabled>Mute</button><button id="beep" disabled>Beep now</button></div>
<div><button id="fah" disabled>Play Fah</button><button id="nope" disabled>Play Nope</button><button id="approved" disabled>Play Approved</button></div>
<div><button id="voice" disabled>Voice test (25%)</button></div>
<div><button id="stop">Stop</button><button id="repeat">Resume repeating beep</button></div>
<p id="selected"></p><p id="files"></p>
<p id="status" role="status" aria-live="polite">Connecting…</p><p>Controls the device speaker. The amplifier’s volume knob sets maximum loudness.</p></main>
<script>
const slider=document.querySelector('#volume'),level=document.querySelector('#level'),status=document.querySelector('#status'),mute=document.querySelector('#mute'),beep=document.querySelector('#beep');
let editing=false,pending=null,sending=false;
function render(s){const light=document.querySelector('#lux'),tamper=document.querySelector('#tamper');light.textContent=s.lux===null?'Sensor unavailable':s.lux.toFixed(2)+' lux';tamper.textContent=s.tamper;tamper.style.color=s.tamper==='TAMPER DETECTED'?'#ff9292':s.tamper==='NORMAL'?'#a6e6be':'#e9bc7e';document.querySelector("#voice").disabled=!s.ready;if(!editing){slider.value=s.volume;level.textContent=s.volume+'%'}mute.textContent=s.muted?'Unmute':'Mute';status.textContent=s.error||(!s.ready?'Audio starting or unavailable':s.state+(s.muted||s.volume===0?' · muted':''));slider.disabled=mute.disabled=beep.disabled=!s.ready;document.querySelector('#selected').textContent=s.selected?'Selected: '+s.selected:'';document.querySelector('#repeat').textContent=s.autoBeep?'Pause repeating beep':'Resume repeating beep';const names=['fah','nope','approved'];names.forEach((name,i)=>document.querySelector('#'+name).disabled=!s.ready||!s.available[i]);document.querySelector('#files').textContent=names.map((name,i)=>s.available[i]?'':name+': '+s.fileErrors[i]).filter(Boolean).join(' · ');}
async function api(path,body){const r=await fetch(path,{method:body?'POST':'GET',headers:body?{'X-Speaker-Control':'1','Content-Type':'application/x-www-form-urlencoded'}:{},body,cache:'no-store'});if(!r.ok)throw Error((await r.text())||'Request failed ('+r.status+')');return r.json();}
async function refresh(){try{render(await api('/api/speaker'));}catch(e){status.textContent=e.message;}}
async function set(body){try{render(await api('/api/speaker',body));}catch(e){status.textContent=e.message;}}
async function flush(){if(sending)return;sending=true;try{while(pending!==null){const value=pending;pending=null;await set('volume='+value);}}finally{sending=false;if(pending===null){editing=false;await refresh();}}}
slider.oninput=()=>{editing=true;level.textContent=slider.value+'%';pending=slider.value;flush();};
mute.onclick=()=>set('action=toggle_mute');beep.onclick=()=>set('action=beep');refresh();setInterval(refresh,750);
['fah','nope','approved','stop','repeat','voice'].forEach(name=>document.querySelector('#'+name).onclick=()=>set('action='+name));
</script></html>)HTML";

void serviceBeep() {
  if(!autoBeep || uint32_t(millis()-lastBeep)<INTERVAL_MS) return;
  const auto audio=SpeakerAudio::snapshot();
  if(audio.ready && !audio.busy && !muted && volume) {
    lastBeep=millis();SpeakerAudio::request(SpeakerAudio::Command::Tone);
  }
}
bool voiceTest() {
  autoBeep=false;volume=25;muted=false;lastBeep=millis();
  SpeakerAudio::setLevel(volume,muted);
  Serial.println("[voice test] /audio/approved.wav ONCE at25% PCM gain; other clips/repeating beeps interrupted; static must be assessed by listening");
  return SpeakerAudio::request(SpeakerAudio::Command::Approved);
}
void serviceSerial() {
  static char line[32]={};static size_t length=0;static bool discard=false;
  unsigned budget=32;
  while(budget-- && Serial.available()) {
    const char c=char(Serial.read());
    if(c=='\r' || c=='\n') {
      line[length]='\0';
      if(discard) Serial.println("[Serial] Overlong command discarded");
      else if(length) {
        if(!strcmp(line,"VOICE_TEST")) { if(!voiceTest()) Serial.println("[voice test] Audio worker not ready"); }
        else if(!strcmp(line,"AUDIO_STATUS")) SpeakerAudio::reportSettings();
        else if(!strcmp(line,"STOP")) { autoBeep=false;SpeakerAudio::request(SpeakerAudio::Command::Stop); }
        else Serial.println("[Serial] Commands: VOICE_TEST / AUDIO_STATUS / STOP");
      }
      length=0;discard=false;
    } else if(!discard) {
      if(length<sizeof(line)-1) line[length++]=c;else discard=true;
    }
  }
}
bool authenticated() {
  if(server.authenticate(DASHBOARD_USERNAME,DASHBOARD_PASSWORD)) return true;
  server.requestAuthentication(DIGEST_AUTH,"ZeroTrustUSB speaker");return false;
}
void sendState() {
  const auto audio=SpeakerAudio::snapshot();
  server.sendHeader("Cache-Control","no-store");
  auto quote=[](const char *text) {
    String out="\"";
    for(const char *p=text;*p;++p) { if(*p=='"' || *p=='\\') out+='\\';if(uint8_t(*p)>=32) out+=*p; }
    return out+"\"";
  };
  String json=String("{\"ready\":")+(audio.ready?"true":"false")+
    ",\"playing\":"+(audio.playing?"true":"false")+",\"muted\":"+(muted?"true":"false")+
    ",\"volume\":"+String(volume)+",\"autoBeep\":"+(autoBeep?"true":"false")+
    ",\"state\":"+quote(audio.state)+",\"selected\":"+quote(audio.selected)+",\"error\":"+quote(audio.error)+",\"available\":[";
  for(unsigned i=0;i<3;++i) { if(i) json+=',';json+=audio.available[i]?"true":"false"; }
  json+="],\"fileErrors\":[";
  for(unsigned i=0;i<3;++i) { if(i) json+=',';json+=quote(audio.fileErrors[i]); }
  json+="],\"tamper\":"+quote(tamperState())+",\"lux\":"+(enclosureLight.available?String(enclosureLight.lux,3):String("null"))+
    ",\"lightSampleId\":"+String(enclosureLight.sampleId);
  server.send(200,"application/json",json+"}");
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
    volume=uint8_t(requested);SpeakerAudio::setLevel(volume,muted);Serial.printf("[speaker] Volume=%u%%\n",volume);
  } else if(server.arg("action")=="toggle_mute") {
    muted=!muted;SpeakerAudio::setLevel(volume,muted);Serial.printf("[speaker] %s\n",muted?"MUTED":"UNMUTED");
  } else {
    using Command=SpeakerAudio::Command;
    const String action=server.arg("action");
    if(action=="voice") { if(!voiceTest()) { server.send(503,"text/plain","Audio worker unavailable");return; } sendState();return; }
    if(action=="repeat") { autoBeep=!autoBeep;lastBeep=millis();sendState();return; }
    Command command;
    if(action=="beep") command=Command::Tone;
    else if(action=="fah") command=Command::Fah;
    else if(action=="nope") command=Command::Nope;
    else if(action=="approved") command=Command::Approved;
    else if(action=="stop") command=Command::Stop;
    else { server.send(400,"text/plain","Unknown speaker command");return; }
    autoBeep=false;lastBeep=millis(); // File playback must never be interrupted by repeating beeps.
    if(!SpeakerAudio::request(command)) { server.send(503,"text/plain","Audio worker unavailable");return; }
  }
  sendState();
}
}

void setup() {
  Serial.begin(115200);
  Serial.println("\nPAM8302A WAV/tone + local dashboard | GPIO16 | buffered PWM | initial volume25%");
  Serial.println("[light audio] NORMAL has no automatic sound; new tamper plays Fah once. Sensor errors never re-arm. No USB authorization.");
  Serial.println("[voice test] VOICE_TEST or Voice test (25%) on dashboard; AUDIO_STATUS prints actual driver settings. No static-fix claim.");
  i2cReady=Wire.begin(17,18,100000);
  if(i2cReady) Wire.setTimeOut(25);
  Serial.println(i2cReady?"[light] VEML7700 shared I2C SDA17/SCL18; checked readings every500ms; threshold <3lux":"[light] SENSOR ERROR: I2C initialization failed");
  const bool fsReady=LittleFS.begin(false); // NEVER format on mount failure.
  if(fsReady) Serial.printf("[LittleFS] Mounted: used=%u total=%u bytes\n",unsigned(LittleFS.usedBytes()),unsigned(LittleFS.totalBytes()));
  else Serial.println("[LittleFS] Mount FAILED; upload filesystem. No formatting; tone remains available.");
  SpeakerAudio::setLevel(volume,muted);SpeakerAudio::begin(fsReady);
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
  serviceSerial();serviceLight();serviceBeep();server.handleClient();serviceLight();serviceBeep();delay(1);
}


