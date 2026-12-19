#include "platform/vita.hpp"
#include <psp2/ctrl.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/touch.h>
#include <algorithm>
#include <cmath>
namespace vr {
Vita::Vita() {
  sceCtrlSetSamplingMode(SCE_CTRL_MODE_ANALOG);
  SceTouchPanelInfo panel{};
  if(sceTouchGetPanelInfo(SCE_TOUCH_PORT_FRONT,&panel)>=0&&panel.maxDispX>panel.minDispX&&panel.maxDispY>panel.minDispY&&
     sceTouchSetSamplingState(SCE_TOUCH_PORT_FRONT,SCE_TOUCH_SAMPLING_STATE_START)>=0) {
    minX_=panel.minDispX; minY_=panel.minDispY;
    rangeX_=panel.maxDispX-panel.minDispX; rangeY_=panel.maxDispY-panel.minDispY; touchReady_=true;
  }
}
double Vita::nowMs() const { return double(sceKernelGetProcessTimeWide())/1000; }
Input Vita::poll() {
  SceCtrlData pad{}; const bool controller=sceCtrlPeekBufferPositive(0,&pad,1)>0;
  const std::uint32_t padMask=SCE_CTRL_UP|SCE_CTRL_DOWN|SCE_CTRL_LEFT|SCE_CTRL_RIGHT;
  const std::uint32_t padDirections=pad.buttons&padMask;
  std::uint32_t stick=0;
  if(controller) {
    if(pad.ly<64)stick|=SCE_CTRL_UP; if(pad.ly>192)stick|=SCE_CTRL_DOWN;
    if(pad.lx<64)stick|=SCE_CTRL_LEFT; if(pad.lx>192)stick|=SCE_CTRL_RIGHT;
    // The right stick shares the navigation duty, so menus and lists scroll with either thumb.
    if(pad.ry<64)stick|=SCE_CTRL_UP; if(pad.ry>192)stick|=SCE_CTRL_DOWN;
    if(pad.rx<64)stick|=SCE_CTRL_LEFT; if(pad.rx>192)stick|=SCE_CTRL_RIGHT;
  }
  auto bits=pad.buttons|stick;
  auto edge=bits&~previous_; previous_=bits;
  auto now=sceKernelGetProcessTimeWide();
  if(padDirections!=held_) { held_=padDirections; repeatAt_=now+350000; }
  else if(padDirections&&now>=repeatAt_) { edge|=padDirections; repeatAt_=now+110000; }
  if(stick!=stickHeld_) { stickHeld_=stick; stickRepeatAt_=now+400000; }
  else if(stick&&now>=stickRepeatAt_) { edge|=stick; stickRepeatAt_=now+110000; }
  Input in;
  in.nowMs=double(now)/1000;
  if(touchReady_) {
    SceTouchData data{}; const int received=sceTouchPeek(SCE_TOUCH_PORT_FRONT,&data,1); const bool valid=received>0;
    std::array<Contact,SCE_TOUCH_MAX_REPORT> contacts{};
    const int count=valid?std::min(int(data.reportNum),SCE_TOUCH_MAX_REPORT):0;
    for(int i=0;i<count;++i)contacts[i]={data.report[i].id,
      std::clamp((data.report[i].x-minX_)*959/rangeX_,0.0f,959.0f),
      std::clamp((data.report[i].y-minY_)*543/rangeY_,0.0f,543.0f)};
    if(received!=0) {
      in.pinch=pinch_.sample(contacts.data(),count,valid); in.touch=touch_.sample(contacts.data(),count,valid);
      if(in.pinch.ended&&valid&&count==1)documentTouch_=TouchTracker{};
      in.documentTouch=documentTouch_.sample(contacts.data(),count,valid);
    }
  }
  in.up=edge&SCE_CTRL_UP; in.down=edge&SCE_CTRL_DOWN;
  const auto triggers=triggers_.update(bits&SCE_CTRL_LTRIGGER,bits&SCE_CTRL_RTRIGGER,in.nowMs);
  // SELECT owns the page chooser now that the L+R chord became the bookmark toggle.
  in.jump=edge&SCE_CTRL_SELECT;
  in.bookmark=triggers.bookmark;
  in.square=edge&SCE_CTRL_SQUARE;
  in.left=edge&SCE_CTRL_LEFT; in.right=edge&SCE_CTRL_RIGHT;
  in.triggerPrevious=triggers.previous; in.triggerNext=triggers.next;
  in.previous=(edge&SCE_CTRL_LEFT)||triggers.previous; in.next=(edge&SCE_CTRL_RIGHT)||triggers.next;
  in.open=edge&SCE_CTRL_CIRCLE; in.back=edge&SCE_CTRL_CROSS; in.rescan=edge&SCE_CTRL_TRIANGLE;
  // The D-pad alone drives page steps; a stick tilt is never mistaken for a page turn.
  in.rawUp=bool(edge&padDirections&SCE_CTRL_UP); in.rawDown=bool(edge&padDirections&SCE_CTRL_DOWN);
  in.rawLeft=bool(edge&padDirections&SCE_CTRL_LEFT); in.rawRight=bool(edge&padDirections&SCE_CTRL_RIGHT);
  in.stickUp=bool(edge&stick&SCE_CTRL_UP); in.stickDown=bool(edge&stick&SCE_CTRL_DOWN);
  in.stickLeft=bool(edge&stick&SCE_CTRL_LEFT); in.stickRight=bool(edge&stick&SCE_CTRL_RIGHT);
  if(controller) {
    const auto axis=[](unsigned a,unsigned b) {
      const float first=(float(a)-128.0f)/96.0f,second=(float(b)-128.0f)/96.0f;
      const float value=std::abs(first)>=std::abs(second)?first:second;
      const float limited=std::clamp(value,-1.0f,1.0f);
      return std::abs(limited)<0.18f?0.0f:limited;
    };
    in.stickX=axis(pad.lx,pad.rx); in.stickY=axis(pad.ly,pad.ry);
  }
  // START only opens the menu now: quitting moved off it so the PS+START screenshot stays safe.
  in.menu=edge&SCE_CTRL_START;
  in.quit=false;
  return in;
}
}
