#pragma once
#include <LittleFS.h>
#include <esp_timer.h>

// Buffered event/manual audio. No RFID, routing, approval, SPI or power API calls.
namespace ManualSpeaker {
constexpr uint8_t PIN=15, CHANNEL=0;
constexpr uint32_t RATE=8000;
// Installed Arduino-ESP32 2.0.17 selects the 40 MHz XTAL LEDC clock.
// 40 MHz / 2^8 = 156250 Hz, an exact supported 8-bit carrier.
constexpr uint32_t CARRIER_HZ=156250;
constexpr size_t SIZE=2048;
int16_t samples[SIZE];
size_t head=0, tail=0, count=0;
portMUX_TYPE mux=portMUX_INITIALIZER_UNLOCKED;
esp_timer_handle_t timer=nullptr;
File file;
bool ready=false, mounted=false, active=false, ended=false;
uint8_t volumePercent=75; // User-tested default: +/-12-count modulation.
uint32_t remaining=0;
enum class Cue : uint8_t { None, Approved, Denied, WrongTamper };
Cue queued=Cue::None;
uint32_t queuedAt=0;
bool play(const String &name);
void queue(Cue cue) {
  // One bounded event slot: security audio takes priority. Never overlap.
  if(cue==Cue::None) return;
  if(queued==Cue::WrongTamper && cue!=Cue::WrongTamper) return;
  queued=cue; queuedAt=millis();
}

void tick(void*) {
  portENTER_CRITICAL(&mux);
  if(active) {
    if(count) {
      const int16_t sample=samples[tail]; tail=(tail+1)%SIZE; --count;
      // Limited to +/-16 of 256 PWM counts at 100%; initial 75% is +/-12.
      const int32_t peak=(16*int32_t(volumePercent)+50)/100;
      ledcWrite(CHANNEL,volumePercent ? 128+int32_t(sample)*peak/32768 : 0);
    } else { active=false; ended=true; ledcWrite(CHANNEL,0); }
  }
  portEXIT_CRITICAL(&mux);
}

void stop() {
  portENTER_CRITICAL(&mux);
  active=false; ended=false; count=head=tail=0;
  if(ready) ledcWrite(CHANNEL,0);
  portEXIT_CRITICAL(&mux);
  if(timer) esp_timer_stop(timer);
  // Remove PWM from the pin entirely during Stop/idle, then drive a defined
  // LOW. No free-running carrier is intentionally connected to A+ at idle.
  if(ready) ledcDetachPin(PIN);
  pinMode(PIN,OUTPUT);
  digitalWrite(PIN,LOW);
  if(file) file.close();
  remaining=0;
}

void service() {
  if(queued!=Cue::None) {
    bool playing;
    portENTER_CRITICAL(&mux); playing=active; portEXIT_CRITICAL(&mux);
    if(!playing || queued==Cue::WrongTamper) {
      const Cue cue=queued; queued=Cue::None;
      play(cue==Cue::Approved?"approved.wav":cue==Cue::Denied?"denied.wav":"wrong_card_tamper.wav");
      return;
    }
    if(uint32_t(millis()-queuedAt)>5000) queued=Cue::None;
  }
  bool done; size_t room;
  portENTER_CRITICAL(&mux); done=ended; room=SIZE-count; portEXIT_CRITICAL(&mux);
  if(done) {
    Serial.printf("[speaker] stopped: %s\n",remaining?"buffer underrun; playback cancelled":"clip complete");
    stop(); return;
  }
  if(!file || !remaining || room<256) return;
  int16_t block[256];
  const size_t wanted=min(size_t(remaining),sizeof(block));
  const size_t got=file.read(reinterpret_cast<uint8_t*>(block),wanted);
  if(got!=wanted || (got&1)) { Serial.println("[speaker] file read failed; stopping"); stop(); return; }
  remaining-=got;
  portENTER_CRITICAL(&mux);
  for(size_t i=0;i<got/2;++i) { samples[head]=block[i]; head=(head+1)%SIZE; ++count; }
  portEXIT_CRITICAL(&mux);
}

bool play(const String &name) {
  stop();
  if(!ready || !mounted) return false;
  file=LittleFS.open(String("/audio/")+name,"r");
  uint8_t h[44];
  // Packaging script emits this canonical WAV header; fail closed otherwise.
  if(!file || file.read(h,44)!=44 || memcmp(h,"RIFF",4) || memcmp(h+8,"WAVEfmt ",8) ||
      h[16]!=16 || h[20]!=1 || h[22]!=1 || h[24]!=0x40 || h[25]!=0x1f || h[34]!=16 || memcmp(h+36,"data",4)) {
    Serial.println("[speaker] missing/unsupported WAV; upload the speaker filesystem image"); stop(); return false;
  }
  remaining=uint32_t(h[40])|(uint32_t(h[41])<<8)|(uint32_t(h[42])<<16)|(uint32_t(h[43])<<24);
  if(!remaining || remaining%2 || remaining>file.size()-44) { stop(); return false; }
  for(unsigned i=0;i<8 && remaining;++i) service();
  ledcAttachPin(PIN,CHANNEL);
  ledcWrite(CHANNEL,0);
  portENTER_CRITICAL(&mux); active=true; portEXIT_CRITICAL(&mux);
  if(esp_timer_start_periodic(timer,125)!=ESP_OK) { stop(); return false; }
  Serial.printf("[speaker] manual %s | PCM16 mono 8000 Hz | GPIO15 | volume=%u%% (limited PWM modulation)\n",name.c_str(),unsigned(volumePercent));
  return true;
}

void begin() {
  mounted=LittleFS.begin(false); // Never format existing storage.
  pinMode(PIN,OUTPUT); digitalWrite(PIN,LOW);
  const double hz=ledcSetup(CHANNEL,CARRIER_HZ,8);
  if(hz<CARRIER_HZ*.99 || hz>CARRIER_HZ*1.01) { Serial.printf("[speaker] PWM failed: requested=%lu actual=%.1f Hz\n",(unsigned long)CARRIER_HZ,hz); return; }
  ledcWrite(CHANNEL,0); // Attach only when explicitly playing.
  esp_timer_create_args_t args={}; args.callback=tick; args.name="manual_wav";
  ready=esp_timer_create(&args,&timer)==ESP_OK;
  Serial.println("[speaker] restored software timer playback; hardware ISR audio disabled");
  Serial.printf("[speaker] carrier requested=%lu actual=%.1f Hz / 8 bits XTAL clock GPIO15 | timer=%s LittleFS=%s | idle pin detached/LOW\n",(unsigned long)CARRIER_HZ,hz,ready?"OK":"FAILED",mounted?"OK":"FAILED (no format)");
}

void routes(WebServer &server, bool (*authorize)()) {
  server.on("/speaker/volume",HTTP_POST,[&server,authorize] {
    if(!authorize()) return;
    const String action=server.arg("action");
    if(action!="up" && action!="down") { server.send(400,"text/plain","Use up or down"); return; }
    portENTER_CRITICAL(&mux);
    const int next=int(volumePercent)+(action=="up" ? 10 : -10);
    volumePercent=uint8_t(constrain(next,0,100));
    if(!volumePercent && ready) ledcWrite(CHANNEL,0);
    const uint8_t current=volumePercent;
    portEXIT_CRITICAL(&mux);
    server.send(200,"text/plain",String("Volume: ")+String(current)+"% (limited output)");
  });
  server.on("/speaker/status",HTTP_GET,[&server] {
    String status=String("Firmware speaker test installed\nGPIO15 PWM: ")+(ready?"READY":"FAILED")+
      "\nCarrier: "+String(ledcReadFreq(CHANNEL))+" Hz / 8 bits; Stop detaches PWM and drives GPIO15 LOW"+
      "\nLittleFS: "+(mounted?"MOUNTED":"NOT MOUNTED - upload filesystem");
    for(const char *name : {"approved.wav","denied.wav","wrong_card_tamper.wav"}) {
      const String path=String("/audio/")+name;
      status+="\n"+String(name)+": "+(mounted && LittleFS.exists(path)?"PRESENT":"MISSING - upload filesystem");
    }
    server.send(200,"text/plain",status);
  });
  server.on("/speaker",HTTP_GET,[&server] {
server.send(200,"text/html",R"HTML(<meta name=viewport content="width=device-width,initial-scale=1"><h1>Manual speaker test</h1><a href='/'>Back to dashboard</a><p>Low volume. Sound buttons only play audio; they do not approve USBs or change routes.</p><button onclick="play('approved')">Play approved</button><button onclick="play('denied')">Play denied</button><button onclick="play('wrong_card_tamper')">Play wrong-card/tamper</button><button onclick="play('stop')">Stop</button><p><button onclick="volume('down')">Volume -</button><span id=volume>Volume: 75%</span><button onclick="volume('up')">Volume +</button></p><pre id=s>Silent at startup</pre><pre id=health>Checking firmware and sound files...</pre><script>async function volume(action){let r=await fetch('/speaker/volume',{method:'POST',body:new URLSearchParams({action})});document.getElementById('volume').textContent=await r.text()}fetch('/speaker/status').then(r=>r.text()).then(t=>document.getElementById('health').textContent=t);async function play(clip){try{let r=await fetch('/speaker/play',{method:'POST',body:new URLSearchParams({clip})});document.getElementById('s').textContent=await r.text()}catch(e){document.getElementById('s').textContent='Connection error'}}</script>)HTML");
  });
  server.on("/speaker/play",HTTP_POST,[&server,authorize] {
    if(!authorize()) return;
    const String clip=server.arg("clip");
    if(clip=="stop") { queued=Cue::None; stop(); server.send(200,"text/plain","Stopped"); return; }
    if(clip!="approved" && clip!="denied" && clip!="wrong_card_tamper") { server.send(400,"text/plain","Unknown clip"); return; }
    const bool ok=play(clip+".wav");
    server.send(ok?200:503,"text/plain",ok?"Playback started; confirm sound by listening":"Playback unavailable: check filesystem/PWM startup log");
  });
}
}
