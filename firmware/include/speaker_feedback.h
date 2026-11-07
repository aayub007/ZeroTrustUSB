// ZeroTrustUSB: developed with ChatGPT assistance. Existing source credits and licenses remain applicable.
#pragma once
#include <Arduino.h>
#include "speaker_cues.h"
// One worker owns files/PWM. Main-loop requests use one overwrite slot.
namespace SpeakerAudio {
enum class Command : uint8_t { Stop, Tone, Fah, Nope, Approved };
struct Status {
  bool ready=false, playing=false, busy=false;
  uint32_t carrierHz=0, sequence=0;
  char state[24]="starting", selected[48]="", error[120]="";
  bool available[3]={};
  char fileErrors[3][100]={};
};
void begin(bool filesystemReady);
bool request(Command command);
// PCM gain applied by the sole audio worker; no second LEDC owner.
void setLevel(uint8_t percent,bool muted);
void reportSettings(); // Task-safe request; only audio worker touches driver APIs.
void stopStaleApproval();
Status snapshot();
inline Command commandFor(SpeakerCue cue) {
  return cue==SpeakerCue::Pending?Command::Tone:cue==SpeakerCue::Fah?Command::Fah:cue==SpeakerCue::Nope?Command::Nope:Command::Approved;
}
}
