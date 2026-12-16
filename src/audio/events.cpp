#include "audio/events.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
namespace vr {
bool AudioEvents::push(AudioEvent e) {
  auto w=write_.load(std::memory_order_relaxed); auto next=(w+1)%events_.size();
  if(next==read_.load(std::memory_order_acquire))return false;
  events_[w]=e; write_.store(static_cast<unsigned>(next),std::memory_order_release); return true;
}
bool AudioEvents::pop(AudioEvent& e) {
  auto r=read_.load(std::memory_order_relaxed);
  if(r==write_.load(std::memory_order_acquire))return false;
  e=events_[r]; read_.store(static_cast<unsigned>((r+1)%events_.size()),std::memory_order_release); return true;
}
namespace {
bool isPageTurn(int event) {
  return event==static_cast<int>(AudioEvent::PageForward)||event==static_cast<int>(AudioEvent::PageBackward);
}
} // namespace
PaperSounds::PaperSounds() {
  // Original filtered-noise development placeholders, still used when the packaged
  // recording is missing (host tests, stripped builds).
  for(int event=0;event<4;++event) {
    std::uint32_t seed=0x71a54u+event*103u; float low=0;
    for(int i=0;i<lengths_[event];++i) {
      seed=1664525u*seed+1013904223u;
      const float noise=float(int((seed>>16)&0xffff)-32768)/32768;
      low=low*0.85f+noise*0.15f;
      const float t=float(i)/lengths_[event];
      const float envelope=std::sin(3.14159265f*t)*std::sin(3.14159265f*t);
      const float rustle=event<2?(noise-low)*0.35f+low:low;
      const float seconds=float(i)/audioRate;
      const float confirmation=(std::sin(seconds*6.2831853f*659.25f)+0.5f*std::sin(seconds*6.2831853f*987.77f))*envelope*2000;
      samples_[event][i]=static_cast<std::int16_t>(event==2?confirmation:rustle*envelope*(event<2?1800:950));
    }
  }
  // Recorded page turn, converted to mono 48 kHz PCM by the build.
  if(auto* file=std::fopen("app0:/assets/audio/page-turn.pcm","rb")) {
    std::fseek(file,0,SEEK_END); const long bytes=std::ftell(file); std::fseek(file,0,SEEK_SET);
    if(bytes>0) {
      pageTurn_.resize(std::size_t(bytes)/2);
      if(std::fread(pageTurn_.data(),2,pageTurn_.size(),file)!=pageTurn_.size())pageTurn_.clear();
    }
    std::fclose(file);
    if(!pageTurn_.empty())std::fputs("Vreed: page turn sound loaded\n",stderr);
  }
}
void PaperSounds::play(AudioEvent e) {
  event_=static_cast<int>(e); cursor_=0;
  if(isPageTurn(event_)&&!pageTurn_.empty()) { length_=static_cast<int>(pageTurn_.size()); return; }
  length_=e==AudioEvent::StartupMusic?audioRate*6:e==AudioEvent::StopMusic?0:lengths_[event_];
}
void PaperSounds::render(std::int16_t* output,std::size_t frames,int volume) {
  // 5 steps: 0 %, 25 %, 50 %, 75 %, 100 %.
  volume=std::clamp(volume,0,4);
  // The synthesised page noise is quiet by nature; map the volume steps to gains that stay audible
  // on the handheld speakers (upstream used volume/4, which left even the default step almost silent).
  static constexpr int gains[]={0,3,5,7,9};
  const int gain=gains[volume];
  const bool recorded=isPageTurn(event_)&&!pageTurn_.empty();
  for(std::size_t i=0;i<frames;++i) {
    if(cursor_>=length_) { output[i]=0; continue; }
    if(event_==static_cast<int>(AudioEvent::StartupMusic)) {
      const float t=float(cursor_++)/audioRate;
      const float notes[]={261.63f,329.63f,392.0f,493.88f,293.66f,349.23f,440.0f,523.25f};
      const int beat=int(t/0.75f)%8; const float phase=std::fmod(t,0.75f);
      const float attack=std::min(1.0f,phase/0.025f),fade=std::min(1.0f,(6-t)/0.8f);
      const float bell=std::sin(6.2831853f*notes[beat]*t)+0.22f*std::sin(6.2831853f*notes[beat]*2*t);
      const float pad=std::sin(6.2831853f*130.815f*t)+0.4f*std::sin(6.2831853f*196*t);
      output[i]=static_cast<std::int16_t>(std::clamp(int((bell*std::exp(-phase*4)*attack+pad*0.17f)*fade*1300*gain/4),-32768,32767));
    } else if(recorded) {
      // A recording already fills the range, so the setting maps straight to percentage.
      output[i]=static_cast<std::int16_t>(std::clamp(int(pageTurn_[cursor_++])*volume/4,-32768,32767));
    } else output[i]=static_cast<std::int16_t>(std::clamp(int(samples_[event_][cursor_++])*gain/4,-32768,32767));
  }
}
}
