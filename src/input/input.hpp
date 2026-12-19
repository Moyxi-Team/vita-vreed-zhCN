#pragma once
#include "input/touch.hpp"
#include "input/pinch.hpp"
namespace vr {
struct Input {
  bool up=false,down=false,previous=false,next=false,open=false,back=false,rescan=false,quit=false,bookmark=false;
  // START opens the reader menu; SQUARE cycles the page margins.
  bool menu=false,square=false;
  TouchPoint touch;
  TouchPoint documentTouch;
  PinchPoint pinch;
  double nowMs=0;
  bool jump=false;
  bool left=false,right=false,triggerPrevious=false,triggerNext=false;
  // D-pad directions straight from the pad, taken before the orientation rotation.
  // Page stepping reads these, so a tilted stick can never scroll the book.
  bool rawUp=false,rawDown=false,rawLeft=false,rawRight=false;
  // Directions a stick produced this frame.
  bool stickUp=false,stickDown=false,stickLeft=false,stickRight=false;
  // Both sticks, -1..1, dead zone applied. Vita has one under each thumb.
  float stickX=0,stickY=0;
};
}
