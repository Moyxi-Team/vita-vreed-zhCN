#pragma once
#include <algorithm>
#include <cmath>
namespace vr {
class PdfViewport {
public:
  void geometry(float width,float height,float imageWidth,float imageHeight) {
    width_=std::max(1.0f,width); height_=std::max(1.0f,height);
    imageWidth_=std::max(1.0f,imageWidth); imageHeight_=std::max(1.0f,imageHeight); clamp();
  }
  float scale() const { return zoom_*(widthFit_?width_/imageWidth_:std::min(width_/imageWidth_,height_/imageHeight_)); }
  float maxX() const { return std::max(0.0f,imageWidth_*scale()-width_); }
  float maxY() const { return std::max(0.0f,imageHeight_*scale()-height_); }
  float x() const { return std::max(0.0f,(width_-imageWidth_*scale())/2)-panX_; }
  float y() const { return std::max(0.0f,(height_-imageHeight_*scale())/2)-panY_; }
  float zoom() const { return zoom_; }
  bool zoomed() const { return zoom_>1.01f; }
  bool moving() const { return inertia_; }
  void stop() { vx_=vy_=0; inertia_=false; }
  void resetPan() { stop(); panX_=panY_=0; }
  void defaults(bool widthFit) { widthFit_=widthFit; zoom_=1; resetPan(); }
  void toggleFit() { defaults(!widthFit_); }
  void bottom() { stop(); panY_=maxY(); }
  void pan(float x,float y) { panX_+=x; panY_+=y; clamp(); }
  void zoomAt(float factor,float focusX,float focusY) {
    if(!std::isfinite(factor)||factor<=0)return;
    stop(); const float oldScale=scale(),ix=(focusX-x())/oldScale,iy=(focusY-y())/oldScale;
    zoom_=std::clamp(zoom_*factor,1.0f,4.0f);
    panX_=ix*scale()-focusX+std::max(0.0f,(width_-imageWidth_*scale())/2);
    panY_=iy*scale()-focusY+std::max(0.0f,(height_-imageHeight_*scale())/2); clamp();
  }
  void doubleTap(float x,float y) { zoomAt(zoomed()?1/zoom_:2,x,y); }
  void drag(float x,float y,double now) {
    const double dt=lastDrag_>0?std::clamp(now-lastDrag_,1.0,50.0):16;
    const float oldX=panX_,oldY=panY_; pan(x,y);
    vx_=0.7f*float((panX_-oldX)/dt)+0.3f*vx_; vy_=0.7f*float((panY_-oldY)/dt)+0.3f*vy_;
    lastDrag_=now; inertia_=false;
  }
  void beginDrag() { stop(); lastDrag_=0; }
  void release(double now) { inertia_=lastDrag_>0&&now-lastDrag_<80&&(std::abs(vx_)>0.03f||std::abs(vy_)>0.03f); }
  void tick(double now) {
    const double dt=lastTick_>0?now-lastTick_:0; lastTick_=now;
    if(!inertia_)return;
    if(dt<=0||dt>150) { stop(); return; }
    const float decay=std::exp(-float(dt)/180),step=180*(1-decay);
    pan(vx_*step,vy_*step); vx_*=decay; vy_*=decay;
    if(panX_<=0||panX_>=maxX())vx_=0;
    if(panY_<=0||panY_>=maxY())vy_=0;
    if(std::abs(vx_)<0.02f&&std::abs(vy_)<0.02f)stop();
  }
private:
  void clamp() { panX_=std::clamp(panX_,0.0f,maxX()); panY_=std::clamp(panY_,0.0f,maxY()); }
  float width_=1,height_=1,imageWidth_=1,imageHeight_=1,zoom_=1,panX_=0,panY_=0,vx_=0,vy_=0;
  bool widthFit_=false,inertia_=false; double lastDrag_=0,lastTick_=0;
};
inline int pdfControlAt(float x,float y,int width,int height) {
  const int w=std::min(480,width-16),left=(width-w)/2;
  return height>0&&y>=height-46&&y<height&&x>=left&&x<left+w?int((x-left)/(w/5.0f)):-1;
}
}
