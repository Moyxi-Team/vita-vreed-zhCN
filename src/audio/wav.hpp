#pragma once
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <climits>
namespace vr {
// Streaming PCM WAV: stereo, signed 16-bit, 48 kHz, matching the output port.
inline bool wavData(FILE* file,long& offset,std::uint32_t& bytes) {
  unsigned char h[12];
  if(std::fread(h,1,12,file)!=12||std::memcmp(h,"RIFF",4)||std::memcmp(h+8,"WAVE",4))return false;
  auto u16=[](const unsigned char* p){return unsigned(p[0])|(unsigned(p[1])<<8);};
  auto u32=[](const unsigned char* p){return std::uint32_t(p[0])|(std::uint32_t(p[1])<<8)|(std::uint32_t(p[2])<<16)|(std::uint32_t(p[3])<<24);};
  bool format=false; offset=0; bytes=0;
  while(std::fread(h,1,8,file)==8) {
    const auto size=u32(h+4); const long start=std::ftell(file);
    if(size>0x7ffffffeu||start<0||size>static_cast<unsigned long>(LONG_MAX-start-1))return false;
    if(!std::memcmp(h,"fmt ",4)) {
      unsigned char f[16]; if(size<16||std::fread(f,1,16,file)!=16)return false;
      format=u16(f)==1&&u16(f+2)==2&&u32(f+4)==48000&&u32(f+8)==192000&&u16(f+12)==4&&u16(f+14)==16;
    } else if(!std::memcmp(h,"data",4)) { offset=start; bytes=size; }
    if(format&&offset&&bytes>=4&&bytes%4==0) {
      if(std::fseek(file,0,SEEK_END)!=0||std::ftell(file)-offset<long(bytes))return false;
      return std::fseek(file,offset,SEEK_SET)==0;
    }
    if(std::fseek(file,start+long(size)+(size&1),SEEK_SET)!=0)return false;
  }
  return false;
}
}
