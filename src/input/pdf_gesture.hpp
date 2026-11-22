#pragma once
#include "input/touch.hpp"
#include "reader/pdf_viewport.hpp"
#include <cmath>
namespace vr {
struct PdfTouchAction { int turn=0; float pan=0,panX=0; bool zoom=false,release=false; float x=0,y=0; int control=-1; };
class PdfGesture {
public:
  void resumePan(const TouchPoint& p,double now) {
    *this=PdfGesture{}; start_=last_=p; started_=now; active_=panning_=true;
  }
  PdfTouchAction update(const TouchPoint& p,double now,int width,bool zoomed=false,int height=0) {
    PdfTouchAction result; result.x=p.x; result.y=p.y;
    if(p.phase==TouchPhase::Cancel) { *this=PdfGesture{}; return result; }
    if(p.phase==TouchPhase::Down) {
      secondTap_=now-lastTap_<=300&&std::hypot(p.x-tapX_,p.y-tapY_)<32;
      pendingTurn_=0; start_=last_=p; started_=now; active_=true; panning_=false;
      control_=pdfControlAt(p.x,p.y,width,height); controlCanceled_=false;
      if(control_>=0)lastTap_=-1000;
      return result;
    }
    if(!active_) {
      if(pendingTurn_&&now-lastTap_>300) { result.turn=pendingTurn_; pendingTurn_=0; }
      return result;
    }
    if(p.phase==TouchPhase::None)return result;
    if(p.id!=start_.id) { *this=PdfGesture{}; return result; }
    const float dx=p.x-start_.x,dy=p.y-start_.y;
    if(control_>=0) {
      if(std::hypot(dx,dy)>12)controlCanceled_=true;
      if(p.phase==TouchPhase::Up) {
        active_=false;
        if(!controlCanceled_&&now-started_<600&&pdfControlAt(p.x,p.y,width,height)==control_)result.control=control_;
      }
      return result;
    }
    if(p.phase==TouchPhase::Move) {
      const bool begin=!panning_&&((zoomed&&std::hypot(dx,dy)>5)||(std::abs(dy)>8&&std::abs(dy)>std::abs(dx)*1.1f));
      if(begin)panning_=true;
      if(panning_) { result.pan=begin?-dy:last_.y-p.y; result.panX=begin?-dx:last_.x-p.x; lastTap_=-1000; }
      last_=p; return result;
    }
    if(p.phase!=TouchPhase::Up)return result;
    active_=false; result.release=panning_;
    if(panning_)return result;
    if(!zoomed&&std::abs(dx)>=48&&std::abs(dx)>std::abs(dy)*1.2f&&now-started_<900) { result.turn=dx<0?1:-1; lastTap_=-1000; return result; }
    if(std::abs(dx)<=12&&std::abs(dy)<=12&&now-started_<=450) {
      if(secondTap_&&now-lastTap_<=300) { lastTap_=-1000; result.zoom=true; return result; }
      lastTap_=now; tapX_=p.x; tapY_=p.y;
      if(!zoomed)pendingTurn_=p.x<width*0.28f?-1:p.x>width*0.72f?1:0;
    }
    return result;
  }
private:
  double lastTap_=-1000; float tapX_=0,tapY_=0; int pendingTurn_=0,control_=-1; bool secondTap_=false,controlCanceled_=false;
  TouchPoint start_,last_; double started_=0; bool active_=false,panning_=false;
};
}
