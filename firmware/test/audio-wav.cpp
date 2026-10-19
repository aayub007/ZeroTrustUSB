// ZeroTrustUSB: developed with ChatGPT assistance. Existing source credits and licenses remain applicable.
#include "wav_reader.h"
#include <vector>
#include <fstream>
#include <iterator>
#include <cassert>
#include <cstdio>
using Bytes=std::vector<uint8_t>;
struct MemoryReader {
  Bytes bytes; size_t position=0;
  uint64_t size() { return bytes.size(); }
  bool seek(uint64_t at) { if(at>size()) return false; position=size_t(at); return true; }
  size_t read(uint8_t *out,size_t n) {
    if(n>bytes.size()-position) n=bytes.size()-position;
    memcpy(out,bytes.data()+position,n); position+=n; return n;
  }
};
void put32(Bytes &b,uint32_t n) { for(int i=0;i<4;++i) b.push_back(uint8_t(n>>(i*8))); }
void chunk(Bytes &b,const char *id,Bytes payload) {
  b.insert(b.end(),id,id+4); put32(b,uint32_t(payload.size()));
  b.insert(b.end(),payload.begin(),payload.end()); if(payload.size()%2) b.push_back(0);
}
Bytes fmt() { return {1,0,1,0,0x80,0x3e,0,0,0,0x7d,0,0,2,0,16,0}; }
Bytes wrap(Bytes b) {
  Bytes result={'R','I','F','F'}; put32(result,uint32_t(b.size()+4));
  result.insert(result.end(),{'W','A','V','E'}); result.insert(result.end(),b.begin(),b.end()); return result;
}
bool parse(Bytes bytes) { MemoryReader r{bytes}; WavInfo w; const char *error=nullptr; return parseAudioWav(r,w,error); }
int main() {
  Bytes b; chunk(b,"JUNK",{1,2,3}); auto f=fmt(); f.insert(f.end(),{0,0});
  chunk(b,"fmt ",f); chunk(b,"LIST",{0,1}); chunk(b,"data",{0,0,1,0});
  assert(parse(wrap(b)));
  Bytes dataFirst; chunk(dataFirst,"data",{0,0}); chunk(dataFirst,"fmt ",fmt()); assert(parse(wrap(dataFirst)));
  auto truncated=wrap(b); truncated.pop_back(); assert(!parse(truncated));
  auto badHeader=wrap(b); badHeader[0]='X'; assert(!parse(badHeader));
  auto duplicate=b; chunk(duplicate,"data",{0,0}); assert(!parse(wrap(duplicate)));
  duplicate=b; chunk(duplicate,"fmt ",fmt()); assert(!parse(wrap(duplicate)));
  Bytes empty; chunk(empty,"fmt ",fmt()); chunk(empty,"data",{}); assert(!parse(wrap(empty)));
  Bytes noFmt; chunk(noFmt,"data",{0,0}); assert(!parse(wrap(noFmt)));
  for(size_t field: {size_t(0),size_t(2),size_t(4),size_t(8),size_t(12),size_t(14)}) {
    auto invalid=fmt(); ++invalid[field]; Bytes x; chunk(x,"fmt ",invalid); chunk(x,"data",{0,0}); assert(!parse(wrap(x)));
  }
  Bytes odd; chunk(odd,"fmt ",fmt()); chunk(odd,"data",{0,0,0}); assert(!parse(wrap(odd)));
  Bytes huge={'d','a','t','a',255,255,255,255}; assert(!parse(wrap(huge)));
  Bytes many; for(int i=0;i<257;++i) chunk(many,"JUNK",{}); assert(!parse(wrap(many)));
  for(const char *name: {"fah","nope","approved"}) {
    const auto path=std::string("data/audio/")+name+".wav";
    std::ifstream input(path,std::ios::binary); assert(input.good());
    MemoryReader r{Bytes(std::istreambuf_iterator<char>(input),{})}; WavInfo w; const char *error;
    assert(parseAudioWav(r,w,error)); assert(r.position==w.dataOffset); assert(w.dataBytes>0);
  }
  puts("PASS: WAV chunks, padding, malformed formats, truncation, bounds, converted files; event policy compile-time assertions");
}
