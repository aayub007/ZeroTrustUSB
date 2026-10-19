// ZeroTrustUSB: developed with ChatGPT assistance. Existing source credits and licenses remain applicable.
#include "speaker_cues.h"
constexpr SpeakerState idle={false,false,0,0};
constexpr SpeakerState waiting={false,false,0,1};
constexpr SpeakerState wrong={false,true,8,2};
constexpr SpeakerState again={false,true,8,3};
constexpr SpeakerState approved={true,false,0,4};
constexpr SpeakerState fault={false,false,2,4};
constexpr SpeakerState anotherFault={false,false,3,4};
static_assert(speakerCueFor(idle,idle)==SpeakerCue::None,"No idle sound");
static_assert(speakerCueFor(idle,waiting)==SpeakerCue::None,"Waiting/recognition alone is silent");
static_assert(speakerCueFor(waiting,wrong)==SpeakerCue::Nope,"Wrong card wins over new red fault");
static_assert(speakerCueFor(wrong,wrong)==SpeakerCue::None,"Held card cannot retrigger");
static_assert(speakerCueFor(wrong,again)==SpeakerCue::Nope,"A deliberate new tap can retrigger");
static_assert(speakerCueFor(waiting,approved)==SpeakerCue::Approved,"Actual access transition approves");
static_assert(speakerCueFor(approved,approved)==SpeakerCue::None,"No repeated approval");
static_assert(speakerCueFor(approved,fault)==SpeakerCue::Fah,"New fault revokes approval");
static_assert(speakerCueFor(fault,fault)==SpeakerCue::None,"Persistent red is silent");
static_assert(speakerCueFor(fault,anotherFault)==SpeakerCue::Fah,"A distinct new fault while red alerts once");
static_assert(speakerCueFor(approved,idle)==SpeakerCue::None,"Unplug alone is silent");
static_assert(speakerCueFor(fault,idle)==SpeakerCue::None,"Recovery alone is silent");

