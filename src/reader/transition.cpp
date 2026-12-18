#include "reader/transition.hpp"
#include <algorithm>
#include <cmath>
namespace vr {
float smoothStep(float t) { t=std::clamp(t,0.0f,1.0f); return t*t*(3-2*t); }
static float turnDuration(TransitionKind kind) {
  switch(kind) {
    case TransitionKind::Curl:return interaction::curlMs;
    case TransitionKind::Flip:return interaction::flipMs;
    case TransitionKind::None:return 0;
    default:return interaction::slideMs;
  }
}
bool PageTransition::start(int direction,TransitionKind kind,double nowMs,float capMs) {
  if(active()||(direction!=1&&direction!=-1))return false;
  state_=TurnState::Completing; kind_=kind; direction_=direction; progress_=from_=0; target_=1;
  started_=nowMs; sounded_=false; corner_=0.5f;
  lastSample_=clock_=nowMs;
  baseMs_=turnDuration(kind);
  if(capMs>0&&baseMs_>capMs)baseMs_=capMs;
  duration_=baseMs_;
  return true;
}
bool PageTransition::beginDrag(int direction,TransitionKind kind,double nowMs,float x,float y,float width,float top,float height) {
  if(width<=0||height<=0||!start(direction,kind,nowMs))return false;
  state_=TurnState::Dragging; startX_=lastX_=x; width_=width; lastSample_=nowMs; velocity_=0;
  corner_=std::clamp((y-top)/height,0.0f,1.0f); return true;
}
void PageTransition::drag(float x,double nowMs) {
  if(state_!=TurnState::Dragging)return;
  const auto dt=nowMs-lastSample_;
  if(dt>0) {
    const float speed=float((lastX_-x)*direction_/width_*1000/dt);
    velocity_=0.45f*velocity_+0.55f*speed;
  }
  progress_=std::clamp((startX_-x)*direction_/width_,0.0f,1.0f);
  lastX_=x; lastSample_=clock_=nowMs;
}
void PageTransition::settle(bool accept,double nowMs) {
  from_=progress_; target_=accept?1:0; state_=accept?TurnState::Completing:TurnState::Cancelling; started_=nowMs;
  clock_=lastSample_=nowMs;
  const float total=baseMs_>0?baseMs_:turnDuration(kind_);
  duration_=kind_==TransitionKind::None?0:std::max(interaction::settleMinMs,total*std::abs(target_-from_));
}
void PageTransition::release(double nowMs) {
  if(state_!=TurnState::Dragging)return;
  const bool flick=nowMs-lastSample_<=interaction::velocityFreshMs&&velocity_>=interaction::flickPagesPerSecond&&progress_>=interaction::minFlickProgress;
  settle(progress_>=interaction::releaseThreshold||flick,nowMs);
}
void PageTransition::cancel(double nowMs) { if(active())settle(false,nowMs); }
TurnEvents PageTransition::tick(double nowMs) {
  TurnEvents event; event.direction=direction_;
  clock_=nowMs;
  if(state_==TurnState::Idle)return event;
  if(state_==TurnState::Dragging) {
    // A touch-up that never arrives must not leave the page frozen half turned,
    // and a stuck drag must not block every following turn.
    if(nowMs-lastSample_<interaction::dragStallMs)return event;
    settle(progress_>=0.5f,nowMs);
  }
  const float t=duration_<=0?1:std::clamp(float((nowMs-started_)/duration_),0.0f,1.0f);
  progress_=from_+(target_-from_)*smoothStep(t);
  if(state_==TurnState::Completing&&!sounded_&&progress_>=interaction::soundProgress) { event.sound=true; sounded_=true; }
  if(t>=1) { event.commit=state_==TurnState::Completing; event.cancel=!event.commit; state_=TurnState::Idle; }
  return event;
}
void PageTransition::rebase(double nowMs) {
  // Keep the time already played and push the start time forward, so a slow frame
  // does not snap the running animation to its end state.
  if(!active()) { clock_=nowMs; return; }
  const double played=std::max(0.0,clock_-started_);
  started_=nowMs-played; clock_=nowMs;
  if(state_==TurnState::Dragging)lastSample_=nowMs;
}
TurnEvents PageTransition::finish() {
  TurnEvents event; event.direction=direction_;
  if(!active())return event;
  event.commit=state_==TurnState::Completing; event.cancel=!event.commit;
  event.sound=event.commit&&!sounded_; progress_=event.commit?1:0; state_=TurnState::Idle; sounded_=sounded_||event.sound;
  return event;
}
void RibbonMotion::setVisible(bool visible,double nowMs,bool immediate) {
  tick(nowMs); const float target=visible?1:0;
  if(immediate) { value_=from_=target_=target; started_=nowMs; return; }
  if(target==target_)return;
  from_=value_; target_=target; started_=nowMs;
}
void RibbonMotion::tick(double nowMs) {
  const float t=smoothStep(float((nowMs-started_)/interaction::ribbonMs));
  value_=from_+(target_-from_)*t;
}
float EdgeFeedback::amount(double nowMs) const {
  if(!direction_||nowMs<started_)return 0;
  return 1-smoothStep(float((nowMs-started_)/interaction::boundaryMs));
}
}
