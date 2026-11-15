// ZeroTrustUSB: developed with ChatGPT assistance.
// Portable integer measurement policy: no calibration offsets or clamping.
#pragma once
#include <stdint.h>

namespace VoltagePolicy {
constexpr uint16_t MIN_MV=4750, MAX_MV=5250;
constexpr uint8_t SAMPLES=10, SUSTAINED=3;
constexpr uint32_t PERIOD_MS=50, STALE_MS=150;
constexpr uint16_t decodeMillivolts(uint16_t reg) { return (reg>>3)*4; }
constexpr bool meanHigh(uint32_t sum,uint8_t count) { return count && sum>uint32_t(MAX_MV)*count; }
constexpr bool meanLow(uint32_t sum,uint8_t count) { return count && sum<uint32_t(MIN_MV)*count; }
enum class Verdict { Invalid, Stale, Waiting, InRange, TransientHigh, TransientLow, SustainedHigh, SustainedLow };
constexpr bool tripsActiveRoute(Verdict v) {
  return v!=Verdict::InRange && v!=Verdict::TransientHigh && v!=Verdict::TransientLow;
}
constexpr Verdict classify(bool valid,uint32_t age,uint8_t count,uint16_t latest,uint32_t sum,uint8_t highRun,uint8_t lowRun) {
  return !valid ? Verdict::Invalid : age>STALE_MS ? Verdict::Stale :
    highRun>=SUSTAINED || (count==SAMPLES && meanHigh(sum,count)) ? Verdict::SustainedHigh :
    lowRun>=SUSTAINED || (count==SAMPLES && meanLow(sum,count)) ? Verdict::SustainedLow :
    latest>MAX_MV ? Verdict::TransientHigh : latest<MIN_MV ? Verdict::TransientLow :
    count==SAMPLES ? Verdict::InRange : Verdict::Waiting;
}
inline const char *name(Verdict v) {
  switch(v) {
    case Verdict::Stale:return "STALE";
    case Verdict::Waiting:return "WINDOW WARMUP";
    case Verdict::InRange:return "IN RANGE";
    case Verdict::TransientHigh:return "TRANSIENT HIGH / HOLD";
    case Verdict::TransientLow:return "TRANSIENT LOW / HOLD";
    case Verdict::SustainedHigh:return "SUSTAINED HIGH";
    case Verdict::SustainedLow:return "SUSTAINED LOW";
    default:return "INVALID";
  }
}
struct Window {
  uint16_t values[SAMPLES]={};
  uint32_t times[SAMPLES]={};
  uint8_t count=0,next=0,highRun=0,lowRun=0;
  uint32_t sum=0,at=0;
  uint16_t raw=0,millivolts=0;
  bool valid=false;
  void reset() { count=next=highRun=lowRun=0; sum=0; valid=false; }
  bool fresh(uint32_t now) const { return valid && uint32_t(now-at)<=STALE_MS; }
  void add(uint16_t word,uint32_t now) {
    if(valid && !fresh(now)) reset();
    millivolts=decodeMillivolts(word);raw=word;at=now;valid=true;
    if(count==SAMPLES) sum-=values[next]; else ++count;
    values[next]=millivolts;times[next]=now;sum+=millivolts;next=(next+1)%SAMPLES;
    highRun=millivolts>MAX_MV ? (highRun<SUSTAINED ? highRun+1 : SUSTAINED) : 0;
    lowRun=millivolts<MIN_MV ? (lowRun<SUSTAINED ? lowRun+1 : SUSTAINED) : 0;
  }
  uint16_t minimum() const { uint16_t result=65535;for(uint8_t i=0;i<count;++i) if(values[i]<result)result=values[i];return result; }
  uint16_t maximum() const { uint16_t result=0;for(uint8_t i=0;i<count;++i) if(values[i]>result)result=values[i];return result; }
  uint32_t span() const { return count ? uint32_t(at-times[count==SAMPLES?next:0]) : 0; }
  uint8_t inRangeCount() const {
    uint8_t result=0;
    for(uint8_t i=0;i<count;++i) if(values[i]>=MIN_MV && values[i]<=MAX_MV) ++result;
    return result;
  }
  // New routes need a full clean window, not merely a currently in-range mean.
  // Startup values remain in values/sum/min/max until they normally roll out.
  bool qualified(uint32_t now) const { return fresh(now) && count==SAMPLES && inRangeCount()==SAMPLES; }
  Verdict verdict(uint32_t now) const {
    return classify(valid,uint32_t(now-at),count,millivolts,sum,highRun,lowRun);
  }
};
// Compile-time checks use the same decode/comparison functions as runtime.
static_assert(decodeMillivolts(0x2922)==5264,"Drop CNVR/OVF before 4mV conversion");
static_assert(decodeMillivolts(0x2923)==5264,"Flags are not voltage bits");
static_assert(!meanHigh(5248,1) && meanHigh(5252,1),"4mV boundary around unchanged 5250mV gate");
static_assert(!meanHigh(9*5240+5264,10),"One high sample does not make the ten-sample mean high");
static_assert(meanHigh(10*5264,10),"A sustained 5.264V mean remains out of range");
static_assert(!meanLow(4750,1) && meanLow(4748,1),"Unchanged lower gate and inclusive boundary");
static_assert(classify(true,0,10,5264,9*5240+5264,1,0)==Verdict::TransientHigh,"Single high sample is held/reported, not hidden or sustained");
static_assert(classify(true,0,10,5264,7*5240+3*5264,3,0)==Verdict::SustainedHigh,"Three high samples trip even with mean below limit");
static_assert(classify(true,151,10,5240,10*5240,0,0)==Verdict::Stale,"Stale evidence never passes an otherwise good gate");
static_assert(classify(false,0,10,5240,10*5240,0,0)==Verdict::Invalid,"Failed evidence never passes a good gate");
static_assert(classify(true,0,9,5240,9*5240,0,0)==Verdict::Waiting,"Incomplete window cannot authorize");
static_assert(classify(true,0,10,5240,10*5240,0,0)==Verdict::InRange,"Valid stable window can qualify, but cannot enable hardware");
static_assert(tripsActiveRoute(Verdict::SustainedLow) && tripsActiveRoute(Verdict::Stale) && tripsActiveRoute(Verdict::Invalid),"Active routes fail closed on sustained/stale/invalid evidence");
static_assert(!tripsActiveRoute(Verdict::TransientHigh),"Single excursion retains documented active-route debounce");
}
