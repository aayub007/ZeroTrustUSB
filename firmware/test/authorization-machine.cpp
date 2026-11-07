// ZeroTrustUSB: developed with ChatGPT assistance. Existing source credits and licenses remain applicable.
#include "authorization_machine.h"
#include "speaker_cues.h"
#include <cassert>
#include <cstdio>
static AuthorizationMachine pending(bool known,uint32_t now=10) {
  AuthorizationMachine m; m.attach(now); m.identify(known,true,now+1); return m;
}
int main() {
  AuthorizationMachine m;
  assert(!m.granted() && !strcmp(m.colour(),"RED"));
  m=pending(false); auto token=m.insertion;
  assert(authorizationSpeakerCue(true,false,m,false)==SpeakerCue::Pending);
  assert(authorizationSpeakerCue(false,false,m,false)==SpeakerCue::None);
  assert(!strcmp(m.colour(),"YELLOW") && m.state==AccessState::PendingAdmin);
  assert(!m.authorize(AccessRole::EmployeeCard,"employee",token,12));
  assert(m.state==AccessState::PendingAdmin && !m.known && !m.granted() && m.rejectedAttempt);
  assert(authorizationSpeakerCue(true,false,m,true)==SpeakerCue::Nope);
  const auto originalDeadline=m.deadline;
  assert(!m.authorize(AccessRole::None,"unknown",token,20));
  assert(m.pending() && m.deadline==originalDeadline && m.actor[0]==0 && !strcmp(m.colour(),"YELLOW"));
  m.detach(13); m.attach(14); m.identify(false,true,15);
  assert(!m.authorize(AccessRole::DashboardAdmin,"admin",token,16,true)); // old insertion
  assert(m.state==AccessState::PendingAdmin);
  assert(m.authorize(AccessRole::DashboardAdmin,"admin",m.insertion,17,true));
  assert(m.known && m.granted() && !strcmp(m.colour(),"BLUE"));
  assert(authorizationSpeakerCue(true,false,m,false)==SpeakerCue::Approved);
  m.tick(916); assert(!strcmp(m.colour(),"BLUE"));
  m.tick(917); assert(!strcmp(m.colour(),"GREEN"));
  assert(authorizationSpeakerCue(true,true,m,false)==SpeakerCue::None);
  m.detach(918); assert(!m.granted() && m.actor[0]==0);
  m.attach(919); m.identify(true,true,920);
  assert(m.state==AccessState::PendingEmployee && !m.granted());
  assert(!m.authorize(AccessRole::AdminCard,"admin",m.insertion,921));
  assert(m.state==AccessState::PendingEmployee && !m.granted() && m.rejectedAttempt);
  assert(m.authorize(AccessRole::EmployeeCard,"correct employee",m.insertion,922));
  assert(m.granted() && !m.rejectedAttempt);
  m=pending(true); assert(!m.authorize(AccessRole::DashboardAdmin,"admin",m.insertion,12));
  m=pending(true); assert(m.authorize(AccessRole::EmployeeCard,"employee UID",m.insertion,12));
  assert(m.role==AccessRole::EmployeeCard && !strcmp(m.actor,"employee UID"));
  m.fault("Current Limit FLT",13); assert(!m.granted() && !strcmp(m.colour(),"RED"));
  assert(authorizationSpeakerCue(true,true,m,true)==SpeakerCue::Fah);
  assert(!m.authorize(AccessRole::DashboardAdmin,"admin",m.insertion,14,true));
  m.detach(15); assert(m.state==AccessState::Fault); // power cutoff/detach cannot clear fault
  m.clearFault(16); assert(!m.granted() && m.state==AccessState::Idle);
  m.attach(17); m.identify(true,true,18); assert(!m.granted());
  m=pending(false); m.tick(60011); assert(m.state==AccessState::Denied && !m.known);
  m=pending(true); assert(!m.authorize(AccessRole::EmployeeCard,"late",m.insertion,60011));
  m=pending(false,0xfffffff0u); m.tick(uint32_t(0xfffffff1u+60000u)); assert(m.state==AccessState::Denied);
  m=AuthorizationMachine();m.attach(1);m.identify(false,false,2);
  assert(!m.authorize(AccessRole::AdminCard,"admin",m.insertion,3,true) && !m.granted());
  m=pending(false);const auto cancelled=m.insertion;m.fault("TAMPER DETECTED",12);
  assert(!m.pending() && m.deadline==0 && !m.rejectedAttempt);
  assert(!m.authorize(AccessRole::AdminCard,"admin",cancelled,13,true));
  m.clearFault(14);assert(!m.pending() && !m.granted());
  assert(!m.authorize(AccessRole::AdminCard,"admin",cancelled,15,true));
  m.detach(16);m.attach(17);m.identify(false,true,18);
  assert(!m.authorize(AccessRole::AdminCard,"stale",cancelled,19,true));
  assert(m.authorize(AccessRole::AdminCard,"fresh",m.insertion,20,true));
  m=pending(false);const auto waitDeadline=m.deadline;
  assert(!m.authorize(AccessRole::None,"wrong",m.insertion,waitDeadline-1));
  assert(m.pending() && m.deadline==waitDeadline);
  m.tick(waitDeadline);assert(m.state==AccessState::Denied); // Wrong taps never prolong the wait.
  // All role/classification combinations; faults always override grants.
  for(unsigned known=0;known<2;++known) for(unsigned role=0;role<4;++role) for(unsigned fault=0;fault<2;++fault) {
    auto x=pending(known); if(fault) x.fault("tamper",12);
    const bool granted=x.authorize(static_cast<AccessRole>(role),"test",x.insertion,13,true);
    const bool expected=!fault && (known?role==2:role==1 || role==3);
    assert(granted==expected && x.granted()==expected);
  }
  puts("PASS: unknown/admin enrollment, employee-only reuse, rejection, no-serial denial, blue-to-green, fresh insertion tokens, timeout/wraparound, fault override/latch/reset, all role combinations");
}
