// ZeroTrustUSB: developed with ChatGPT assistance. Existing source credits and licenses remain applicable.
#pragma once
#include <Adafruit_NeoPixel.h>
#include <Preferences.h>

// Read-only compatibility with the saved integrated firmware's NVS layout.
// No provisioning, enrollment or USB authorization occurs in this component test.
namespace RgbCardTest {
constexpr size_t MAX_CARDS=32;
struct RegisteredCard {
  byte length=0,uid[10]={};
  char name[61]={};
  bool admin=false,enabled=true;
};
struct CardRegistry {
  uint32_t magic=0x5A545501,count=0;
  RegisteredCard cards[MAX_CARDS];
};
static CardRegistry registry;
static uint8_t buffer[4+sizeof(RegisteredCard)*MAX_CARDS];
constexpr uint8_t DATA_PIN=42;
static_assert(DATA_PIN!=48,"GPIO48 is reserved for load EN; never drive an onboard NeoPixel here");
static Adafruit_NeoPixel ring(16,DATA_PIN,NEO_GRB+NEO_KHZ800);
static bool rolesLoaded=false,pending=false,feedback=false;
static uint32_t stageAt=0;
static String colour="RED",reason="Idle; USB authorization not active",role="Unverified",name,result="no_scan";
static const RegisteredCard *selected=nullptr;

inline void show(const char *value,const String &detail) {
  colour=value;reason=detail;
  const uint32_t pixel=colour=="BLUE"?ring.Color(0,0,255):colour=="GREEN"?ring.Color(0,255,0):
    colour=="YELLOW"?ring.Color(255,180,0):ring.Color(255,0,0);
  ring.fill(pixel);ring.show();
  Serial.printf("[RGB] %s | %s\n",value,detail.c_str());
}
inline void loadRoles() {
  Preferences p;
  if(!p.begin("ztusb-rfid",true)) { Serial.println("[RGB] No saved card registry; all cards remain unverified.");return; }
  bool valid=false;
  if(p.isKey("active")) {
    const uint8_t active=p.getUChar("active",0xff);
    valid=active==0xa0 || active==0xa1;
    for(unsigned r=0;r<2 && valid;++r) {
      const String key=String(r?"e":"a")+String(active&1);
      if(!p.isKey(key.c_str())) { valid=false;break; }
      const size_t len=p.getBytesLength(key.c_str());
      if(len<4 || len>sizeof(buffer) || p.getBytes(key.c_str(),buffer,len)!=len) { valid=false;break; }
      uint32_t count;memcpy(&count,buffer,4);
      if(count>MAX_CARDS || len!=4+count*sizeof(RegisteredCard) || registry.count+count>MAX_CARDS) { valid=false;break; }
      for(unsigned i=0;i<count;++i) {
        auto &card=registry.cards[registry.count++];
        memcpy(&card,buffer+4+i*sizeof(RegisteredCard),sizeof(card));card.admin=r==0;
      }
    }
  } else if(p.isKey("registry")) {
    valid=p.getBytesLength("registry")==sizeof(registry) && p.getBytes("registry",&registry,sizeof(registry))==sizeof(registry);
  }
  p.end();
  valid=valid && registry.magic==0x5A545501 && registry.count<=MAX_CARDS;
  for(size_t i=0;valid && i<registry.count;++i) {
    const auto &c=registry.cards[i];
    valid=(c.length==4 || c.length==7 || c.length==10) && memchr(c.name,0,sizeof(c.name));
    for(size_t j=0;valid && j<i;++j)
      if(c.length==registry.cards[j].length && !memcmp(c.uid,registry.cards[j].uid,c.length)) valid=false;
  }
  rolesLoaded=valid;
  if(!valid) registry.count=0;
  Serial.printf("[RGB] Saved roles: %s; %u records; NVS unchanged\n",valid?"loaded":"unavailable/invalid",unsigned(registry.count));
}
inline void begin() {
  ring.begin();ring.setBrightness(20);show("RED","Idle; identification test only, no USB access");loadRoles();
}
inline void card(const byte *uid,byte length) {
  selected=nullptr;role="Unverified";name="";result="uid_read";
  for(unsigned i=0;rolesLoaded && i<registry.count;++i) {
    const auto &c=registry.cards[i];
    if(c.enabled && c.length==length && !memcmp(c.uid,uid,length)) { selected=&c;break; }
  }
  pending=true;feedback=false;stageAt=millis();
  show("YELLOW","Processing card; USB authorization not active");
}
inline bool poll() {
  if(pending && uint32_t(millis()-stageAt)>=300) {
    pending=false;feedback=true;stageAt=millis();
    if(selected) {
      role=selected->admin?"Admin":"Employee";name=selected->name;
      result=selected->admin?"admin_recognized":"employee_recognized";
      show(selected->admin?"BLUE":"GREEN",role+" identified only; no USB permission granted");
    } else { result="unknown_card";show("RED","Unknown/disabled card or unavailable registry; no access"); }
    return true;
  }
  if(feedback && uint32_t(millis()-stageAt)>=2500) {
    feedback=false;show("RED","Idle; identification test only, no USB access");return true;
  }
  return false;
}
}
