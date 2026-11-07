// ZeroTrustUSB: developed with ChatGPT assistance. Existing source credits and licenses remain applicable.
#pragma once
#include <stdint.h>
#include "authorization_machine.h"
enum class SpeakerCue { None, Fah, Nope, Approved, Pending };
inline SpeakerCue authorizationSpeakerCue(bool changed,bool wasGranted,const AuthorizationMachine &now,bool wrongCard) {
  if(!changed) return SpeakerCue::None;
  if(now.pending()) return now.rejectedAttempt?SpeakerCue::Nope:SpeakerCue::Pending;
  if(now.granted() && !wasGranted) return SpeakerCue::Approved;
  if(now.state==AccessState::Denied || now.state==AccessState::Fault)
    return now.state==AccessState::Denied && wrongCard?SpeakerCue::Nope:SpeakerCue::Fah;
  return SpeakerCue::None;
}
struct SpeakerState { bool access, unauthorizedTap; uint32_t faults, scan; };
constexpr SpeakerCue speakerCueFor(const SpeakerState &old, const SpeakerState &now) {
  return now.scan!=old.scan && now.unauthorizedTap ? SpeakerCue::Nope :
    (now.faults & ~old.faults) ? SpeakerCue::Fah :
    !old.access && now.access ? SpeakerCue::Approved : SpeakerCue::None;
}
constexpr const char *speakerPath(SpeakerCue cue) {
  return cue==SpeakerCue::Fah?"/audio/fah.wav":cue==SpeakerCue::Nope?"/audio/nope.wav":
    cue==SpeakerCue::Approved?"/audio/approved.wav":"";
}
