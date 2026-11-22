#pragma once
#include "input/touch.hpp"
#include <algorithm>
#include <cmath>
namespace vr {
struct PinchPoint { bool active=false,began=false,ended=false; float scale=1,x=0,y=0,dx=0,dy=0; };
class PinchTracker {
public:
  PinchPoint sample(const Contact* contacts,int count,bool valid=true) {
    if(!valid||count!=2) { PinchPoint result; result.ended=active_; active_=false; return result; }
    auto a=contacts[0],b=contacts[1]; if(a.id>b.id)std::swap(a,b);
    const float distance=std::hypot(a.x-b.x,a.y-b.y),x=(a.x+b.x)/2,y=(a.y+b.y)/2;
    const bool same=active_&&a.id==a_&&b.id==b_;
    PinchPoint result; result.active=true; result.began=!same; result.x=x; result.y=y;
    if(same) { result.dx=x-x_; result.dy=y-y_; if(distance_>=20&&distance>=20)result.scale=std::clamp(distance/distance_,0.5f,2.0f); }
    active_=true; a_=a.id; b_=b.id; distance_=distance; x_=x; y_=y; return result;
  }
private:
  bool active_=false; int a_=-1,b_=-1; float distance_=0,x_=0,y_=0;
};
}
