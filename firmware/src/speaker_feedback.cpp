// ZeroTrustUSB: developed with ChatGPT assistance. Existing source credits and licenses remain applicable.
#include "speaker_feedback.h"
#include "wav_reader.h"
#include <LittleFS.h>
#include <math.h>
#include <driver/gpio.h>
#include <pwm_audio.h>
#include <freertos/queue.h>

namespace SpeakerAudio {
static constexpr int PIN=16;
static constexpr uint32_t RATE=16000;
static QueueHandle_t commands=nullptr;
static portMUX_TYPE statusLock=portMUX_INITIALIZER_UNLOCKED;
static Status state;
static bool filesystem=false, initialized=false;
static uint8_t volumePercent=25;
static bool muted=false;
static bool settingsRequested=false;
void reportSettings() {
  portENTER_CRITICAL(&statusLock);settingsRequested=true;portEXIT_CRITICAL(&statusLock);
}
static void printSettings() {
  int rate=0,bits=0,channels=0;int8_t rawGain=0;
  const esp_err_t formatResult=pwm_audio_get_param(&rate,&bits,&channels);
  const esp_err_t gainResult=pwm_audio_get_volume(&rawGain);
  const uint32_t carrier=ledc_get_freq(LEDC_LOW_SPEED_MODE,LEDC_TIMER_0);
  portENTER_CRITICAL(&statusLock);
  const unsigned gain=muted?0:volumePercent;
  portEXIT_CRITICAL(&statusLock);
  if(formatResult!=ESP_OK || gainResult!=ESP_OK || !carrier) {
    Serial.println("[audio settings] READBACK FAILED");return;
  }
  Serial.printf("[audio settings] GPIO16 ONLY | PWM actual=%lu Hz | resolution=10 bits | low-speed LEDC channel0/timer0 | PCM signed little-endian %d-bit, %d channel(s), %d Hz\n",
    (unsigned long)carrier,bits,channels,rate);
  Serial.printf("[audio settings] PCM gain=%u%% (100%%=unity); driver raw gain=%d/16 | buffer=2048 bytes | sample timer TG1:T0 | analog carrier filtering NOT verified\n",gain,int(rawGain));
  timer_config_t timerConfig={};uint64_t ticks=0;
  if(timer_get_config(TIMER_GROUP_1,TIMER_0,&timerConfig)==ESP_OK &&
     timer_get_alarm_value(TIMER_GROUP_1,TIMER_0,&ticks)==ESP_OK && timerConfig.divider && ticks)
    Serial.printf("[audio settings] APB=%lu Hz, sample-divider=%lu, alarm=%llu ticks => configured sample timing %.2f Hz (not scope measured)\n",
      (unsigned long)getApbFrequency(),(unsigned long)timerConfig.divider,(unsigned long long)ticks,
      double(getApbFrequency())/double(timerConfig.divider)/double(ticks));
}
static const char *paths[]={"/audio/fah.wav","/audio/nope.wav","/audio/approved.wav"};
void setLevel(uint8_t percent,bool mute) {
  portENTER_CRITICAL(&statusLock);
  volumePercent=percent>100?100:percent;muted=mute;
  portEXIT_CRITICAL(&statusLock);
}

Status snapshot() {
  portENTER_CRITICAL(&statusLock); const Status result=state; portEXIT_CRITICAL(&statusLock); return result;
}
static void update(const char *phase,const char *selected,const char *error,bool busy,bool playing) {
  portENTER_CRITICAL(&statusLock);
  snprintf(state.state,sizeof(state.state),"%s",phase);
  if(selected) snprintf(state.selected,sizeof(state.selected),"%s",selected);
  snprintf(state.error,sizeof(state.error),"%s",error?error:"");
  state.busy=busy; state.playing=playing; ++state.sequence;
  portEXIT_CRITICAL(&statusLock);
}
static void quiet() {
  pwm_audio_status_t status;
  if(initialized && pwm_audio_get_status(&status)==ESP_OK && status==PWM_AUDIO_STATUS_BUSY)
    pwm_audio_stop(); // also covers a partially failed start; flushes queued PCM
  // Espressif stop() alone leaves the last PWM duty/carrier enabled.
  ledc_stop(LEDC_LOW_SPEED_MODE,LEDC_CHANNEL_0,0);
}
static void failure(const char *path,const char *message) {
  quiet(); update("error",path,message,false,false);
  Serial.printf("[audio] %s: %s\n",path?path:"player",message);
}
struct FileReader {
  File &file;
  uint64_t size() { return file.size(); }
  bool seek(uint64_t offset) { return offset<=UINT32_MAX && file.seek(uint32_t(offset)); }
  size_t read(uint8_t *buffer,size_t count) { return file.read(buffer,count); }
};
static bool inspect(unsigned index,File &file,WavInfo &wav) {
  const char *error="LittleFS unavailable; upload filesystem";
  bool valid=false;
  if(filesystem) {
    file=LittleFS.open(paths[index],"r");
    if(file) { FileReader reader{file}; valid=parseAudioWav(reader,wav,error); }
    else error="File missing; upload updated LittleFS";
  }
  portENTER_CRITICAL(&statusLock);
  state.available[index]=valid;
  snprintf(state.fileErrors[index],sizeof(state.fileErrors[index]),"%s",valid?"":error);
  portEXIT_CRITICAL(&statusLock);
  if(!valid) Serial.printf("[audio] %s: %s\n",paths[index],error);
  else Serial.printf("[audio file] %s | mono signed PCM16LE | %lu Hz | %lu samples | %.3f s\n",
    paths[index],(unsigned long)wav.sampleRate,(unsigned long)(wav.dataBytes/2),double(wav.dataBytes)/32000.0);
  return valid;
}
static bool cancelled() { return uxQueueMessagesWaiting(commands)>0; }
// Writes only small aligned blocks, with finite waits. The main loop never calls this.
static bool writePcm(int16_t *samples,size_t bytes,const char *path) {
  size_t offset=0; uint32_t progress=millis();
  while(offset<bytes) {
    if(cancelled()) return false;
    size_t written=0;
    const esp_err_t result=pwm_audio_write(reinterpret_cast<uint8_t*>(samples)+offset,bytes-offset,&written,pdMS_TO_TICKS(10));
    if(result!=ESP_OK && result!=ESP_FAIL) { failure(path,"PWM buffer write failed"); return false; }
    offset+=written;
    if(written) progress=millis();
    else if(uint32_t(millis()-progress)>1000) { failure(path,"PWM buffer stalled"); return false; }
    vTaskDelay(1);
  }
  return true;
}
static void play(Command command) {
  const bool tone=command==Command::Tone;
  const unsigned index=command==Command::Fah?0:command==Command::Nope?1:2;
  const char *selected=tone?"tone:800Hz/200ms":paths[index];
  update("opening",selected,"",true,false);
  File file; WavInfo wav;
  if(!tone && !inspect(index,file,wav)) {
    const auto s=snapshot(); failure(selected,s.fileErrors[index]); return;
  }
  uint32_t total=tone?3200:wav.dataBytes/2; // tone always stops after nominal 200 ms
  if(pwm_audio_set_param(RATE,static_cast<ledc_timer_bit_t>(16),1)!=ESP_OK ||
     pwm_audio_set_volume(0)!=ESP_OK || pwm_audio_start()!=ESP_OK) {
    failure(selected,"PWM start failed"); return;
  }
  update("playing",selected,"",true,true);
  printSettings();
  Serial.printf("[audio] playing %s | mono PCM16/16000 | dashboard PCM volume | audibility needs confirmation\n",selected);
  alignas(4) int16_t samples[512];
  uint32_t position=0;
  int32_t sourcePeak=0,outputPeak=0;
  while(position<total && !cancelled()) {
    const size_t count=(total-position)>512?512:(total-position);
    if(tone) {
      for(size_t i=0;i<count;++i) samples[i]=int16_t(12000*sin(2*M_PI*800*(position+i)/RATE));
    } else if(file.read(reinterpret_cast<uint8_t*>(samples),count*2)!=count*2) {
      failure(selected,"Truncated WAV while reading samples"); return;
    }
    // 10 ms fades avoid abrupt PCM edges. File parsing has already checked alignment.
    portENTER_CRITICAL(&statusLock);
    const unsigned gain=muted?0:volumePercent;
    portEXIT_CRITICAL(&statusLock);
    for(size_t i=0;i<count;++i) {
      const int32_t source=samples[i];
      const int32_t magnitude=source<0?-source:source;
      if(magnitude>sourcePeak) sourcePeak=magnitude;
      const uint32_t at=position+i;
      const uint32_t fade=at<160?at:total-1-at<160?total-1-at:160;
      const int32_t faded=int32_t(samples[i])*int32_t(fade)/160;
      samples[i]=int16_t(faded*int32_t(gain)/100);
      const int32_t output=samples[i];
      const int32_t outputMagnitude=output<0?-output:output;
      if(outputMagnitude>outputPeak) outputPeak=outputMagnitude;
    }
    size_t bytes=count*2;
    if(bytes%4) { samples[count]=0; bytes+=2; } // driver requires 4-byte writes
    if(!writePcm(samples,bytes,selected)) break;
    position+=count;
  }
  const uint32_t draining=millis();
  while(!cancelled() && snapshot().playing && pwm_audio_buffered_bytes()) {
    if(uint32_t(millis()-draining)>500) { failure(selected,"PWM drain timeout"); return; }
    vTaskDelay(pdMS_TO_TICKS(2));
  }
  quiet();
  if(snapshot().state[0]!='e') update(cancelled()?"interrupted":"idle",selected,"",false,false);
  Serial.printf("[audio] stopped %s; GPIO16 quiet\n",selected);
  Serial.printf("[audio levels] source peak=%ld, output peak=%ld /32768 | %lu/%lu samples queued | static/audibility NOT verified\n",
    (long)sourcePeak,(long)outputPeak,(unsigned long)position,(unsigned long)total);
}
static void worker(void*) {
  pwm_audio_config_t config={};
  config.tg_num=TIMER_GROUP_1; config.timer_num=TIMER_0;
  config.gpio_num_left=PIN; config.gpio_num_right=-1;
  config.ledc_channel_left=LEDC_CHANNEL_0; config.ledc_channel_right=LEDC_CHANNEL_1;
  config.ledc_timer_sel=LEDC_TIMER_0; config.duty_resolution=LEDC_TIMER_10_BIT;
  config.ringbuf_len=2048; // 64 ms of mono PCM16; bounded volume/mute latency.
  initialized=pwm_audio_init(&config)==ESP_OK;
  if(!initialized) {
    gpio_reset_pin(static_cast<gpio_num_t>(PIN)); gpio_set_direction(static_cast<gpio_num_t>(PIN),GPIO_MODE_OUTPUT);
    gpio_set_level(static_cast<gpio_num_t>(PIN),0);
    update("error",nullptr,"PWM initialization failed",false,false);
    Serial.println("[audio] PWM initialization failed; GPIO16 quiet"); vTaskDelete(nullptr); return;
  }
  quiet();
  // Explicit PCM16 even at idle: the driver init defaults to 8-bit stereo.
  if(pwm_audio_set_param(RATE,static_cast<ledc_timer_bit_t>(16),1)!=ESP_OK || pwm_audio_set_volume(0)!=ESP_OK) {
    failure(nullptr,"Initial PCM configuration failed");vTaskDelete(nullptr);return;
  }
  printSettings();
  for(unsigned i=0;i<3;++i) { File file; WavInfo wav; inspect(i,file,wav); }
  portENTER_CRITICAL(&statusLock);
  state.ready=true; state.carrierHz=ledc_get_freq(LEDC_LOW_SPEED_MODE,LEDC_TIMER_0);
  portEXIT_CRITICAL(&statusLock);
  update("idle",nullptr,"",false,false);
  Serial.println("[audio] buffered PWM ready on GPIO16; idle is silent; use Test Tone first");
  Command command;
  for(;;) {
    portENTER_CRITICAL(&statusLock);
    const bool report=settingsRequested;settingsRequested=false;
    portEXIT_CRITICAL(&statusLock);
    if(report) printSettings();
    if(xQueueReceive(commands,&command,pdMS_TO_TICKS(50))!=pdTRUE) continue;
    quiet();
    if(command==Command::Stop) { update("stopped",nullptr,"",false,false); continue; }
    play(command);
  }
}
void begin(bool filesystemReady) {
  filesystem=filesystemReady;
  gpio_set_direction(static_cast<gpio_num_t>(PIN),GPIO_MODE_OUTPUT); gpio_set_level(static_cast<gpio_num_t>(PIN),0);
  commands=xQueueCreate(1,sizeof(Command));
  if(!commands || xTaskCreatePinnedToCore(worker,"speaker",6144,nullptr,1,nullptr,0)!=pdPASS)
    update("error",nullptr,"Could not create audio worker",false,false);
}
bool request(Command command) {
  if(!commands || !snapshot().ready) return false;
  return xQueueOverwrite(commands,&command)==pdPASS;
}
void stopStaleApproval() {
  if(!commands) return;
  Command pending;
  if(xQueuePeek(commands,&pending,0)==pdTRUE) {
    if(pending==Command::Approved) request(Command::Stop);
    return; // another queued command already interrupts the old approval
  }
  const auto s=snapshot();
  if(s.busy && !strcmp(s.selected,"/audio/approved.wav")) request(Command::Stop);
}
}
