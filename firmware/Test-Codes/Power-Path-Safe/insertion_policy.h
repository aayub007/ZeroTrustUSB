#pragma once
#include <stdint.h>

// Pure policy: shared by the live interlock and compile-time regression tests.
namespace InsertionPolicy {
// Keep a latched contact opening distinct from the next sampled level: a quick
// unplug/replug can be LOW again before loop() observes the intervening HIGH.
struct Contact { bool raw, stable, inserted; uint32_t changedAt; };
constexpr Contact opened(bool raw,uint32_t now) { return {raw,false,false,now}; }
constexpr Contact sampleContact(Contact s,bool raw,uint32_t now,uint32_t debounce) {
  return raw!=s.raw ? Contact{raw,s.stable,s.inserted,now} :
    uint32_t(now-s.changedAt)<debounce ? s : Contact{raw,true,raw,s.changedAt};
}
constexpr bool contactChanged(Contact before,Contact after) {
  return after.stable && (!before.stable || before.inserted!=after.inserted);
}
constexpr bool hostCleanupReady(uint32_t now,uint32_t offAt,bool connected,bool address,bool events) {
  return uint32_t(now-offAt)>=100 && !connected && !address && !events;
}
constexpr Contact quickSwap=opened(true,100);
static_assert(!sampleContact(quickSwap,true,129,30).stable,"quick replug must debounce anew");
static_assert(contactChanged(quickSwap,sampleContact(quickSwap,true,130,30)),"quick replug must generate a new insertion even without a sampled HIGH");
static_assert(!sampleContact(opened(false,100),false,130,30).inserted,"real removal remains OFF");
static_assert(!sampleContact(opened(true,120),true,149,30).stable,"contact bounce restarts qualification");
static_assert(sampleContact(opened(true,0xfffffff0),true,0x10,30).inserted,"contact debounce handles timer rollover");
static_assert(!hostCleanupReady(200,0,true,false,false),"connected old controller blocks new scan");
static_assert(!hostCleanupReady(200,0,false,true,false),"old TinyUSB address blocks new scan");
static_assert(!hostCleanupReady(200,0,false,false,true),"queued detach must drain before new scan");
static_assert(!hostCleanupReady(99,0,false,false,false),"minimum disconnect interval required");
static_assert(hostCleanupReady(100,0,false,false,false),"clean host permits new scan without reset");
struct Snapshot {
  bool inserted, stable, tamper, fault, employee, inspected, approved;
  uint32_t session, inspectedSession, approvedSession;
};
constexpr bool canInspect(Snapshot s) {
  return s.inserted && s.stable && !s.tamper && !s.fault;
}
constexpr bool canDecide(Snapshot s) {
  return s.inserted && s.stable && !s.tamper && !s.fault && s.inspected && s.session==s.inspectedSession;
}
constexpr bool canRoutePc(Snapshot s) {
  return canDecide(s) && s.approved && s.approvedSession==s.session;
}
constexpr bool decisionAllowed(Snapshot s,bool admin,uint32_t request,uint32_t pending,bool notExpired) {
  return admin && canDecide(s) && request && request==pending && notExpired;
}
enum class Sound : uint8_t { None, Approved, Denied, WrongTamper };
enum class Event : uint8_t { Identify, Enumerate, Approve, Deny, WrongCard, Tamper, Remove };
constexpr Sound soundFor(Event e) {
  return e==Event::Approve ? Sound::Approved : e==Event::Deny ? Sound::Denied :
         (e==Event::WrongCard || e==Event::Tamper) ? Sound::WrongTamper : Sound::None;
}
constexpr Snapshot good={true,true,false,false,true,true,true,7,7,7};
static_assert(canRoutePc(good),"approved inspected insertion permits PC");
static_assert(!canRoutePc({false,true,false,false,true,true,true,7,7,7}),"removal during PC denies route");
static_assert(!canInspect({false,true,false,false,true,false,false,7,0,0}),"removal during MAX denies inspection");
static_assert(!canRoutePc({true,true,false,false,true,true,true,8,7,7}),"reinsertion invalidates old inspection and approval");
static_assert(!canRoutePc({true,true,false,false,false,false,false,1,0,0}),"reboot with switch pressed never routes");
static_assert(canInspect({true,true,false,false,false,false,false,7,0,0}),"switch inspection does not require a card");
static_assert(!canRoutePc({true,true,false,false,false,false,false,7,0,0}),"automatic inspection never grants PC access");
static_assert(!canRoutePc({true,true,false,true,true,true,true,7,7,7}),"fault rejects approved route");
static_assert(!canRoutePc({true,true,true,false,true,true,true,7,7,7}),"tamper rejects approved route");
static_assert(!decisionAllowed(good,false,7,7,true),"anonymous decision rejected");
static_assert(!decisionAllowed(good,true,6,7,true),"old request rejected");
static_assert(!decisionAllowed(good,true,7,7,false),"expired request rejected");
static_assert(decisionAllowed(good,true,7,7,true),"authenticated current decision allowed");
static_assert(soundFor(Event::Identify)==Sound::None && soundFor(Event::Enumerate)==Sound::None,"card/descriptor success has no approved audio");
static_assert(soundFor(Event::Approve)==Sound::Approved && soundFor(Event::Deny)==Sound::Denied,"decision audio mapping");
static_assert(soundFor(Event::Tamper)==Sound::WrongTamper && soundFor(Event::WrongCard)==Sound::WrongTamper,"security audio mapping");
static_assert(soundFor(Event::Remove)==Sound::None,"normal removal is not tamper");
}
