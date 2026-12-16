#include "platform/vita_audio.hpp"
#include <psp2/audioout.h>
#include <psp2/kernel/threadmgr.h>
#include <cstring>
#include <new>
#include <cstdio>
#include <algorithm>
#include "audio/stereo_mixer.hpp"
#include "audio/wav.hpp"
namespace vr {
namespace { constexpr int outputFrames=2048; }
VitaAudio::VitaAudio() {
  port_=sceAudioOutOpenPort(SCE_AUDIO_OUT_PORT_TYPE_MAIN,outputFrames,audioRate,SCE_AUDIO_OUT_MODE_STEREO);
  if(port_<0)return;
  int volume[2]={SCE_AUDIO_VOLUME_0DB,SCE_AUDIO_VOLUME_0DB};
  if(sceAudioOutSetVolume(port_,static_cast<SceAudioOutChannelFlag>(SCE_AUDIO_VOLUME_FLAG_L_CH|SCE_AUDIO_VOLUME_FLAG_R_CH),volume)<0) {
    sceAudioOutReleasePort(port_); port_=-1; return;
  }
  // Keep the fixed sample bank off the application's main stack.
  sounds_.reset(new(std::nothrow) PaperSounds);
  if(!sounds_) { sceAudioOutReleasePort(port_); port_=-1; return; }
  thread_=sceKernelCreateThread("VitaReader audio",entry,0x100000FF,0x10000,0,0,nullptr);
  if(thread_<0) { sceAudioOutReleasePort(port_); port_=-1; return; }
  running_.store(true); available_.store(true); auto* self=this;
  if(sceKernelStartThread(thread_,sizeof(self),&self)<0) {
    available_.store(false); running_.store(false); sceKernelDeleteThread(thread_); thread_=-1;
    sceAudioOutReleasePort(port_); port_=-1; return;
  }
}
VitaAudio::~VitaAudio() {
  available_.store(false); running_.store(false);
  if(thread_>=0) { sceKernelWaitThreadEnd(thread_,nullptr,nullptr); sceKernelDeleteThread(thread_); }
  if(port_>=0)sceAudioOutReleasePort(port_);
}
int VitaAudio::entry(unsigned args,void* data) {
  if(args!=sizeof(VitaAudio*)||!data)return -1;
  VitaAudio* self=nullptr; std::memcpy(&self,data,sizeof self); self->run(); return 0;
}
void VitaAudio::run() {
  // Do not overwrite a submitted buffer while the device is consuming it.
  alignas(64) std::array<std::array<std::int16_t,outputFrames*2>,2> output{};
  std::array<std::int16_t,outputFrames> effects{};
  std::array<std::int16_t,outputFrames*2> musicBlock{};
  unsigned nextBuffer=0;
  StereoMixer mixer;
  // Stream the converted recording on this worker; never load the whole song into RAM.
  auto* music=std::fopen("app0:/assets/audio/library-stereo.pcm","rb");
  if(music)std::setvbuf(music,nullptr,_IOFBF,65536);
  long musicOffset=0; std::uint32_t musicBytes=0,remaining=0;
  bool custom=false; unsigned revision=0;
  bool playing=false;
  while(running_.load()) {
    std::string requested; bool changed=false;
    { std::lock_guard<std::mutex> lock(musicMutex_); if(revision!=musicRevision_) { revision=musicRevision_; requested=musicPath_; changed=true; } }
    if(changed) {
      if(music)std::fclose(music);
      music=requested.empty()?nullptr:std::fopen(requested.c_str(),"rb");
      custom=music&&wavData(music,musicOffset,musicBytes);
      if(!custom) { if(music)std::fclose(music); music=std::fopen("app0:/assets/audio/library-stereo.pcm","rb"); musicOffset=0; }
      remaining=musicBytes; mixer.restart();
    }
    AudioEvent event;
    while(events_.pop(event)) {
      if(event==AudioEvent::StartupMusic) {
        playing=true; mixer.restart(); if(music)std::fseek(music,musicOffset,SEEK_SET); remaining=musicBytes;
      } else if(event==AudioEvent::StopMusic)playing=false;
      else if(enabled_.load())sounds_->play(event);
    }
    if(!enabled_.load())sounds_->stop();
    sounds_->render(effects.data(),effects.size(),volume_.load());
    std::size_t count=0;
    if(music&&(playing||mixer.audible())) {
      while(count<musicBlock.size()) {
        if(custom&&!remaining) { std::fseek(music,musicOffset,SEEK_SET); remaining=musicBytes; }
        const auto wanted=custom?std::min<std::size_t>(musicBlock.size()-count,remaining/2):musicBlock.size()-count;
        const auto got=std::fread(musicBlock.data()+count,2,wanted,music);
        count+=got; if(custom)remaining-=std::uint32_t(got*2);
        if(got<wanted) {
          if(std::ferror(music)||custom||!got) { playing=false; mixer.restart(); break; }
          std::rewind(music);
        }
      }
    }
    auto& block=output[nextBuffer];
    // The page-sound switch must not silence the library music, so the music ramp is always enabled here.
    mixer.mix(block.data(),musicBlock.data(),count,effects.data(),effects.size(),playing,true,volume_.load());
    if(sceAudioOutOutput(port_,block.data())<0) { available_.store(false); running_.store(false); }
    nextBuffer^=1;
  }
  if(music)std::fclose(music);
  sceAudioOutOutput(port_,nullptr);
}
}
