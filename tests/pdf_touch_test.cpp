#include "input/pdf_gesture.hpp"
#include "input/pinch.hpp"
#include "input/orientation.hpp"
#include <stdexcept>
#include <limits>
using namespace vr;
static void require(bool v,const char* message) { if(!v)throw std::runtime_error(message); }
static bool near(float a,float b) { return std::abs(a-b)<0.01f; }
int main() {
  PdfViewport view; view.defaults(true); view.geometry(100,100,200,400);
  view.zoomAt(2,50,50);
  const float ix=(30-view.x())/view.scale(),iy=(40-view.y())/view.scale();
  view.zoomAt(1.5f,30,40);
  require(near((30-view.x())/view.scale(),ix)&&near((40-view.y())/view.scale(),iy),"pinch keeps the focused image point");
  view.zoomAt(std::numeric_limits<float>::quiet_NaN(),30,40); require(near(view.zoom(),3),"invalid zoom ignored");
  view.zoomAt(100,30,40); require(near(view.zoom(),4),"zoom upper bound");
  view.doubleTap(30,40); require(near(view.zoom(),1),"double tap restores base zoom");
  view.zoomAt(2,50,50); view.tick(100); view.beginDrag(); view.drag(5,10,110); view.drag(5,10,126);
  view.release(130); const float before=view.y(); view.tick(146);
  require(view.y()<before&&view.moving(),"inertia follows release");
  view.beginDrag(); require(!view.moving(),"new touch stops inertia");
  view.pan(100000,100000); require(near(view.x(),-view.maxX())&&near(view.y(),-view.maxY()),"pan clamped to page edges");
  view.drag(30,30,160); view.release(170); view.tick(500); require(!view.moving(),"pause stops motion");
  PinchTracker pinch; Contact contacts[]={{8,100,100},{3,200,100}};
  auto event=pinch.sample(contacts,2); require(event.began&&event.scale==1,"pinch begins without jump");
  Contact swapped[]={{3,220,110},{8,100,110}}; event=pinch.sample(swapped,2);
  require(!event.began&&near(event.scale,1.2f)&&near(event.dx,10)&&near(event.dy,10),"stable IDs survive report reordering");
  require(pinch.sample(swapped,1).ended,"one-finger handoff detected");
  require(pinch.sample(contacts,2).began,"new pinch rebases");
  contacts[0].id=99; event=pinch.sample(contacts,2);
  require(event.began&&event.scale==1,"replacement contact rebases without zoom jump");
  require(pinch.sample(contacts,3).ended,"third contact cancels pinch");
  PdfViewport steady; steady.defaults(true); steady.geometry(100,100,200,400); steady.zoomAt(2,50,50);
  steady.tick(100); steady.beginDrag(); steady.drag(2,3,110); steady.drag(2,3,126); steady.tick(130); steady.release(130);
  auto once=steady,steps=steady; once.tick(210);
  for(int now=146;now<=210;now+=16)steps.tick(now);
  require(near(once.x(),steps.x())&&near(once.y(),steps.y()),"inertia is independent of frame subdivision");
  Input in; in.pinch={true,false,false,1.2f,100,200,4,7}; orientInput(in,Orientation::VerticalRight);
  require(near(in.pinch.x,200)&&near(in.pinch.y,859)&&near(in.pinch.dx,7)&&near(in.pinch.dy,-4),"portrait pinch center and delta rotate");
  PdfGesture gesture;
  gesture.update({TouchPhase::Down,1,800,200},0,960);
  require(!gesture.update({TouchPhase::Up,1,800,200},60,960).turn,"first tap must not turn before double tap");
  gesture.update({TouchPhase::Down,1,800,200},140,960);
  auto action=gesture.update({TouchPhase::Up,1,800,200},200,960);
  require(action.zoom&&!action.turn&&!gesture.update({},600,960).turn,"edge double tap zooms without navigation");
  gesture.update({TouchPhase::Down,1,500,300},700,960,true);
  action=gesture.update({TouchPhase::Move,1,490,290},716,960,true);
  require(near(action.panX,10)&&near(action.pan,10),"first pan includes threshold movement");
  action=gesture.update({TouchPhase::Up,1,400,290},732,960,true);
  require(action.release&&!action.turn,"zoomed drag never turns page");
  gesture.update({TouchPhase::Down,1,600,200},800,960);
  gesture.update({TouchPhase::Move,1,450,200},820,960);
  require(gesture.update({TouchPhase::Up,1,450,200},840,960).turn==1,"unzoomed horizontal swipe navigates");
  gesture.update({TouchPhase::Down,1,480,520},1000,960,false,544);
  require(gesture.update({TouchPhase::Up,1,480,520},1050,960,false,544).control==2,"touch fit control");
  gesture.update({TouchPhase::Down,1,480,520},1100,960,false,544);
  gesture.update({TouchPhase::Move,1,480,460},1120,960,false,544);
  require(gesture.update({TouchPhase::Up,1,480,520},1150,960,false,544).control<0,"toolbar drag cancels button");
  gesture.update({TouchPhase::Down,1,800,200},1200,960);
  gesture.update({TouchPhase::Up,1,800,200},1250,960);
  gesture.update({TouchPhase::Cancel,1,800,200},1260,960);
  require(!gesture.update({},1700,960).turn,"cancel clears delayed navigation");
  gesture.resumePan({TouchPhase::Down,3,480,520},1800);
  action=gesture.update({TouchPhase::Up,3,480,520},1850,960,true,544);
  require(action.control<0&&!action.turn&&!action.zoom,"remaining pinch finger cannot activate toolbar on lift");
  gesture.resumePan({TouchPhase::Down,3,480,300},1900);
  action=gesture.update({TouchPhase::Move,3,479,298},1916,960,true,544);
  require(near(action.panX,1)&&near(action.pan,2),"pinch handoff continues pan without a new threshold");
}
