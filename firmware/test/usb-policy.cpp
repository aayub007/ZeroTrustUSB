// ZeroTrustUSB: developed with ChatGPT assistance. Existing source credits and licenses remain applicable.
#include "usb_access_policy.h"
static_assert(usbCardDecision(false,true,true,true,true,true,true)==UsbCardDecision::NoDevice,"No stale grants after detach");
static_assert(usbCardDecision(true,false,true,true,false,true,true)==UsbCardDecision::Wait,"Wait for identity even for admin");
static_assert(usbCardDecision(true,true,true,false,true,false,true)==UsbCardDecision::Denied,"Employee cannot enroll new USB");
static_assert(usbCardDecision(true,true,true,true,false,false,true)==UsbCardDecision::Enroll,"Admin enrolls serial-bearing USB");
static_assert(usbCardDecision(true,true,true,true,false,false,false)==UsbCardDecision::AdminSession,"No serial means attachment-only admin session");
static_assert(usbCardDecision(true,true,true,false,true,true,true)==UsbCardDecision::Grant,"Employee can use approved USB");
static_assert(usbCardDecision(true,true,true,false,false,true,true)==UsbCardDecision::Denied,"Unknown card denied even for approved USB");
constexpr bool invariants() {
  for(unsigned bits=0;bits<128;++bits) {
    const bool present=bits&1,identified=bits&2,allowed=bits&4,admin=bits&8,
      employee=bits&16,approved=bits&32,serial=bits&64;
    auto decision=usbCardDecision(present,identified,allowed,admin,employee,approved,serial);
    if(decision==UsbCardDecision::Grant && (!present || !identified || !allowed || !approved || (!admin&&!employee))) return false;
    if(decision==UsbCardDecision::Enroll && (!present || !identified || !allowed || !admin || approved || !serial)) return false;
    if(decision==UsbCardDecision::AdminSession && (!present || !identified || !allowed || !admin || approved || serial)) return false;
  }
  return true;
}
static_assert(invariants(),"All 128 input combinations must enforce enrollment and grant policy");
static_assert(usbLedColour(false,true,UsbCardFeedback::Admin,false)==UsbLedColour::Red,"Removing USB clears old blue card result");
static_assert(usbLedColour(false,true,UsbCardFeedback::Employee,true)==UsbLedColour::Red,"No USB stays red even during another card scan");
static_assert(usbLedColour(true,true,UsbCardFeedback::Waiting,false)==UsbLedColour::Yellow,"New and known USB wait yellow for a card");
static_assert(usbLedColour(true,true,UsbCardFeedback::Denied,true)==UsbLedColour::Red,"Employee enrollment denial is immediately red");
static_assert(usbLedColour(true,true,UsbCardFeedback::Admin,false)==UsbLedColour::Blue,"Admin approval is blue");
static_assert(usbLedColour(true,true,UsbCardFeedback::Employee,false)==UsbLedColour::Green,"Employee session is green");
static_assert(usbLedColour(true,false,UsbCardFeedback::Employee,false)==UsbLedColour::Red,"Fault revokes green session indication");
constexpr bool ledInvariants() {
  for(unsigned bits=0;bits<32;++bits) {
    const bool present=bits&1,allowed=bits&2,scanning=bits&4;
    const auto feedback=static_cast<UsbCardFeedback>((bits>>3)&3);
    const auto colour=usbLedColour(present,allowed,feedback,scanning);
    if((!present || !allowed || feedback==UsbCardFeedback::Denied) && colour!=UsbLedColour::Red) return false;
    if((colour==UsbLedColour::Blue || colour==UsbLedColour::Green) &&
       (!present || !allowed || scanning)) return false;
  }
  return true;
}
static_assert(ledInvariants(),"All 32 ring-input combinations must respect USB presence, faults and denial");
