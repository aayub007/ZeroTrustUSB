// ZeroTrustUSB: developed with ChatGPT assistance. Existing source credits and licenses remain applicable.
#pragma once
#include <stdint.h>
#include <stdio.h>
#include <string.h>

enum class AccessState { Idle, Inspecting, PendingAdmin, PendingEmployee, AdminAck, Granted, Denied, Fault };
enum class AccessRole { None, AdminCard, EmployeeCard, DashboardAdmin };
// One main-loop-owned policy. GPIO, UI and audio consume this state; none grant independently.
struct AuthorizationMachine {
  AccessState state=AccessState::Idle;
  AccessRole role=AccessRole::None;
  uint32_t insertion=0, changed=0, deadline=0, sequence=0;
  bool present=false, known=false, persistentIdentity=false, faultActive=false;
  bool rejectedAttempt=false;
  char reason[128]="No USB device", actor[100]="";
  static constexpr uint32_t WAIT_MS=60000, ACK_MS=900;
  bool granted() const { return !faultActive && present && (state==AccessState::AdminAck || state==AccessState::Granted); }
  bool pending() const { return state==AccessState::PendingAdmin || state==AccessState::PendingEmployee; }
  void move(AccessState next,const char *why,uint32_t now) {
    state=next; changed=now; ++sequence; rejectedAttempt=false; snprintf(reason,sizeof(reason),"%s",why);
  }
  void attach(uint32_t now) {
    ++insertion; present=true; known=persistentIdentity=false; role=AccessRole::None; actor[0]=0;
    if(!faultActive) move(AccessState::Inspecting,"Inspecting USB descriptors",now);
  }
  void detach(uint32_t now) {
    ++insertion; present=false; known=persistentIdentity=false; role=AccessRole::None; actor[0]=0;
    if(!faultActive) move(AccessState::Idle,"USB removed; session cleared",now);
  }
  void identify(bool approved,bool usableIdentity,uint32_t now) {
    known=approved; persistentIdentity=usableIdentity;
    if(faultActive || state!=AccessState::Inspecting) return;
    deadline=now+WAIT_MS;
    move(approved?AccessState::PendingEmployee:AccessState::PendingAdmin,
         approved?"EMPLOYEE ID REQUIRED":"ADMIN APPROVAL REQUIRED",now);
  }
  void rejectAttempt(const char *why,uint32_t now) {
    // Reject this tap, not the USB request. Preserve its original deadline.
    if(!pending() || faultActive) return;
    move(state,why,now);rejectedAttempt=true;
  }
  // Call only after successful persistent enrollment for unknown USBs.
  bool authorize(AccessRole who,const char *identifier,uint32_t token,uint32_t now,bool saved=false) {
    tick(now);
    if(token!=insertion || !present || faultActive || !pending()) return false;
    const bool admin=who==AccessRole::AdminCard || who==AccessRole::DashboardAdmin;
    if(state==AccessState::PendingAdmin && !admin) {
      rejectAttempt("Wrong card: ADMIN APPROVAL REQUIRED; request still waiting",now);return false;
    }
    if(state==AccessState::PendingAdmin && (!saved || !persistentIdentity)) {
      deny("Persistent USB approval required",now); return false;
    }
    if(state==AccessState::PendingEmployee && who!=AccessRole::EmployeeCard) {
      rejectAttempt("Wrong card: EMPLOYEE ID REQUIRED; request still waiting",now); return false;
    }
    role=who; snprintf(actor,sizeof(actor),"%s",identifier);
    if(state==AccessState::PendingAdmin) { known=true; move(AccessState::AdminAck,"Admin approved; authorization granted",now); }
    else move(AccessState::Granted,"Employee verified; authorization granted",now);
    return true;
  }
  void deny(const char *why,uint32_t now) {
    if(faultActive) return;
    role=AccessRole::None; actor[0]=0; move(AccessState::Denied,why,now);
  }
  void fault(const char *why,uint32_t now) {
    if(faultActive && !strcmp(reason,why)) return;
    faultActive=true;deadline=0; role=AccessRole::None; actor[0]=0; move(AccessState::Fault,why,now);
  }
  void clearFault(uint32_t now) {
    faultActive=false; role=AccessRole::None; actor[0]=0;
    move(present?AccessState::Denied:AccessState::Idle,
         present?"Fault cleared; unplug and reconnect for fresh verification":"Fault cleared; insert USB",now);
  }
  void tick(uint32_t now) {
    if(pending() && int32_t(now-deadline)>=0) deny("Authorization timed out; unplug and reconnect",now);
    if(state==AccessState::AdminAck && uint32_t(now-changed)>=ACK_MS)
      move(AccessState::Granted,"Authorization granted; computer passthrough unavailable",now);
  }
  const char *name() const {
    switch(state) {
      case AccessState::Idle:return "idle"; case AccessState::Inspecting:return "inspecting";
      case AccessState::PendingAdmin:return "pending_admin"; case AccessState::PendingEmployee:return "pending_employee";
      case AccessState::AdminAck:return "admin_ack"; case AccessState::Granted:return "granted";
      case AccessState::Denied:return "denied"; default:return "fault";
    }
  }
  const char *colour() const {
    return state==AccessState::AdminAck?"BLUE":state==AccessState::Granted?"GREEN":
      state==AccessState::Inspecting || pending()?"YELLOW":"RED";
  }
  const char *roleName() const {
    return role==AccessRole::AdminCard?"Admin RFID":role==AccessRole::EmployeeCard?"Employee RFID":
      role==AccessRole::DashboardAdmin?"Dashboard administrator":"None";
  }
};
