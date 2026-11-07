// ZeroTrustUSB: developed with ChatGPT assistance. Existing source credits and licenses remain applicable.
#pragma once
#include <Arduino.h>
#include <Wire.h>
#include "usb_switch_pins.h"

// Sources and derivation: docs/limiter-readonly.md. No setting-write commands.
namespace LimiterReadonly {
constexpr uint8_t ADDRESS=0x2F;
static bool attempted=false,valid=false;
static uint16_t raw[4]={};
static bool readOk[4]={};
static float nominalResistance=NAN,nominalAmps=NAN;
static String detail="Read-only MCP4561 diagnostics pending";
constexpr uint8_t readCommand(uint8_t reg) { return uint8_t((reg<<4)|0x0C); }
static_assert(readCommand(0)==0x0C && readCommand(2)==0x2C && readCommand(4)==0x4C && readCommand(5)==0x5C,"MCP4561 read opcodes must never be setting-write commands");
inline void holdDisabled() {
  digitalWrite(UsbSwitchPins::OE,HIGH);
  digitalWrite(48,LOW);
  digitalWrite(UsbSwitchPins::S,LOW);
}
inline bool read(uint8_t reg,uint16_t &value) {
  // READ opcode C1:C0=11. Sending this command/address byte is NOT a
  // wiper/TCON/EEPROM write. No following write-data byte is transmitted.
  if(reg!=0 && reg!=2 && reg!=4 && reg!=5) return false;
  holdDisabled();
  Wire.beginTransmission(ADDRESS);
  Wire.write(readCommand(reg));
  if(Wire.endTransmission(false)!=0) return false;
  if(Wire.requestFrom(ADDRESS,uint8_t(2))!=2) return false;
  const uint8_t high=Wire.read(),low=Wire.read();
  value=(uint16_t(high)<<8)|low;
  holdDisabled();return true;
}
inline float estimateResistance(uint16_t n) {
  // v101: A -> ILIMIT via R7=0; W and B -> GND. With connected terminals:
  // Rtop + (Rbottom || Rw), not a 5k/256*wiper RWB calculation.
  const float bottom=5000.0f*n/256.0f,top=5000.0f-bottom;
  return top+bottom*75.0f/(bottom+75.0f);
}
inline float tableEstimate(float resistance) {
  // MIC2099 datasheet Table 2 nominal values. No extrapolation, no setpoint.
  static const float ohms[]={1920,1000,672,508,412,344,298,263,235,213,195};
  if(resistance>ohms[0] || resistance<ohms[10]) return NAN;
  for(unsigned i=0;i<10;++i) if(resistance<=ohms[i] && resistance>=ohms[i+1])
    return 0.1f*(i+1)+0.1f*(ohms[i]-resistance)/(ohms[i]-ohms[i+1]);
  return NAN;
}
inline void poll(bool busReady,bool scanDone) {
  if(attempted || !scanDone) return;
  attempted=true;holdDisabled();
  if(!busReady) { detail="Read-only diagnostics unavailable: I2C bus failed";Serial.println(detail);return; }
  Serial.println("[limiter read-only] MCP4561 candidate 0x2F; EN48 LOW / OE14 HIGH. No voltage range required to read registers.");
  const uint8_t regs[]={0,2,4,5};
  const char *names[]={"volatile wiper0","nonvolatile wiper0 (READ ONLY)","TCON","STATUS"};
  bool all=true;
  for(unsigned i=0;i<4;++i) {
    const bool ok=readOk[i]=read(regs[i],raw[i]);all=all && ok;
    if(ok) Serial.printf("[limiter read-only] reg 0x%02X %s: raw16=0x%04X data9=0x%03X (%u)\n",regs[i],names[i],raw[i],raw[i]&0x1FF,raw[i]&0x1FF);
    else Serial.printf("[limiter read-only] reg 0x%02X %s: READ FAILED; no value substituted\n",regs[i],names[i]);
  }
  holdDisabled();
  if(!all) { detail="MCP4561 read failed; identity, setting and protection remain unverified";Serial.println(detail);return; }
  const uint16_t wiper=raw[0]&0x1FF,saved=raw[1]&0x1FF,tcon=raw[2]&0x1FF,status=raw[3]&0x1FF;
  Serial.printf("[limiter read-only] TCON: GCEN=%u R0HW=%u R0A=%u R0W=%u R0B=%u | STATUS: EEWA=%u WL0=%u WP=%u\n",
    (tcon>>8)&1,(tcon>>3)&1,(tcon>>2)&1,(tcon>>1)&1,tcon&1,(status>>3)&1,(status>>1)&1,status&1);
  valid=wiper<=256 && saved<=256 && (status&0x1F0)==0x1F0 && !(status&8);
  if(!valid || (tcon&0x0F)!=0x0F) {
    detail="Raw values captured; nominal calculation unavailable: range/status/terminal state unsuitable";Serial.println(detail);return;
  }
  nominalResistance=estimateResistance(wiper);nominalAmps=tableEstimate(nominalResistance);
  Serial.printf("[limiter read-only] ASSUMED v101 MCP4561-502: RAB=5000 ohm, Rw=75 ohm typical; N=%u; Rlimit ~= %.1f ohm\n",wiper,nominalResistance);
  Serial.println("[limiter read-only] Documented MIC2099 formula: Ilimit=CLF/Rlimit; CLF depends on current (215 V typical only for the datasheet 1.1 A example).");
  if(isfinite(nominalAmps)) Serial.printf("[limiter read-only] Table 2 interpolation ONLY: nominal Ilimit ~= %.3f A; NOT a measured/verified current limit\n",nominalAmps);
  else Serial.println("[limiter read-only] Resistance outside Table 2 interval 195..1920 ohm: no current estimate extrapolated.");
  detail="Readback captured; setting, protection and VBUS continuity NOT verified";
  Serial.println("[limiter read-only] RAB/wiper tolerances, supply, temperature, board variant and physical wiring unverified. No settings changed.");
}
}
