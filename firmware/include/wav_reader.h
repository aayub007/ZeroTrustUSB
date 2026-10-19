// ZeroTrustUSB: developed with ChatGPT assistance. Existing source credits and licenses remain applicable.
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>
struct WavInfo { uint32_t dataOffset=0, dataBytes=0, sampleRate=0; uint16_t bits=0, channels=0; };
inline uint16_t wav16(const uint8_t *p) { return uint16_t(p[0]) | uint16_t(p[1])<<8; }
inline uint32_t wav32(const uint8_t *p) { return uint32_t(wav16(p)) | uint32_t(wav16(p+2))<<16; }
// Reader exposes size(), seek(offset), read(buffer, count); shared by host tests.
template<class Reader> bool parseAudioWav(Reader &r, WavInfo &out, const char *&error) {
  out=WavInfo(); uint8_t b[16];
  if(!r.seek(0) || r.read(b,12)!=12 || memcmp(b,"RIFF",4) || memcmp(b+8,"WAVE",4)) { error="Not a RIFF/WAVE file"; return false; }
  const uint64_t end=uint64_t(wav32(b+4))+8;
  if(end<12 || end>r.size()) { error="Truncated RIFF container"; return false; }
  bool fmt=false,data=false; uint16_t format=0,align=0; uint32_t byteRate=0;
  uint64_t pos=12; unsigned chunks=0;
  while(pos<end) {
    if(++chunks>256 || end-pos<8 || !r.seek(pos) || r.read(b,8)!=8) { error="Invalid WAV chunk table"; return false; }
    const uint32_t length=wav32(b+4); const uint64_t payload=pos+8;
    if(uint64_t(length)+(length&1)>end-payload) { error="Truncated WAV chunk or padding"; return false; }
    if(!memcmp(b,"fmt ",4)) {
      if(fmt || length<16 || r.read(b,16)!=16) { error="Invalid or duplicate fmt chunk"; return false; }
      fmt=true; format=wav16(b); out.channels=wav16(b+2); out.sampleRate=wav32(b+4);
      byteRate=wav32(b+8); align=wav16(b+12); out.bits=wav16(b+14);
    } else if(!memcmp(b,"data",4)) {
      if(data) { error="Multiple data chunks unsupported"; return false; }
      data=true; out.dataOffset=uint32_t(payload); out.dataBytes=length;
    }
    pos=payload+length+(length&1);
  }
  if(!fmt || !data || !out.dataBytes) { error="Missing fmt or nonempty data chunk"; return false; }
  if(format!=1 || out.channels!=1 || out.sampleRate!=16000 || out.bits!=16 || align!=2 || byteRate!=32000 || out.dataBytes%2) {
    error="Unsupported WAV: require mono 16000 Hz signed PCM16"; return false;
  }
  if(!r.seek(out.dataOffset)) { error="Cannot seek to WAV samples"; return false; }
  error=""; return true;
}
