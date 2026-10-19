#pragma once
#include "reader/layout.hpp"
#include "reader/session.hpp"
#include "storage/library.hpp"
#include "rendering/page_style.hpp"
#include "rendering/curl.hpp"
#include <vita2d.h>
#include <map>
#include <initializer_list>
#include <algorithm>
#include <cmath>
namespace vr {
class Renderer {
public:
  Renderer(); ~Renderer();
  Renderer(const Renderer&)=delete; Renderer& operator=(const Renderer&)=delete;
  int measure(const std::string& text,float scale) const;
  void prepareLayout();
  void selectFont(int family);
  void togglePdfZoom() { pdfFitWidth_=!pdfFitWidth_; pdfZoom_=1; pdfPan_=0; pdfPanX_=0; pdfOverscroll_=0; }
  void panPdf(int direction);
  void resetPdfPan() { pdfPan_=0; pdfPanX_=0; pdfOverscroll_=0; }
  bool pdfZoomed() const { return pdfZoom_>1.01f; }
  void zoomPdf(float factor) { const float next=std::clamp(pdfZoom_*factor,1.0f,4.0f); const float ratio=next/pdfZoom_; pdfPan_=(pdfPan_+presentation_.content[0].height/2)*ratio-presentation_.content[0].height/2; pdfPanX_*=ratio; pdfZoom_=next; }
  void endPdfScroll() { pdfOverscroll_=0; }
  int scrollPdf(float pixels,float horizontal=0) {
    pdfPanX_=std::clamp(pdfPanX_+horizontal,-pdfMaxPanX_/2,pdfMaxPanX_/2);
    const float next=pdfPan_+pixels; pdfPan_=std::clamp(next,0.0f,pdfMaxPan_);
    if(next>pdfMaxPan_)pdfOverscroll_=std::max(0.0f,pdfOverscroll_)+pixels;
    else if(next<0)pdfOverscroll_=std::min(0.0f,pdfOverscroll_)+pixels;
    else pdfOverscroll_=0;
    if(std::abs(pdfOverscroll_)<48)return 0;
    const int direction=pdfOverscroll_>0?1:-1; pdfOverscroll_=0; return direction;
  }
  void pdfPageBottom() { pdfPan_=1000000; }
  void prepareImages(std::initializer_list<const Page*> pages);
  Presentation readingPresentation(const ReadingSettings& settings,bool pdf=false) const;
  void defaultPdfZoom() { pdfFitWidth_=presentation_.orientation==Orientation::Horizontal; pdfZoom_=1; resetPdfPan(); }
  void panPdfPixels(float pixels) { pdfPan_=std::max(0.0f,std::min(pdfMaxPan_,pdfPan_+pixels)); }
  void configure(const Presentation& presentation);
  void begin(bool reading); void finish();
  void library(const std::vector<Book>& books,std::size_t selected,double nowMs=0);
  void libraryDirectory(const std::string& directory) { libraryDirectory_=directory; }
  void menuPanel(const std::string& title,const std::string& subtitle,const std::vector<std::string>& choices,int selected);
  bool captureOpening(const std::vector<Book>& books,std::size_t selected,Session& session,const Session::VisiblePage& second);
  void opening(float progress,std::size_t selected);
  void reader(const Book& book,const Page& page,Position position,std::size_t pageCount,
              std::size_t chapters,const Session::VisiblePage& second,float ribbon=0);
  bool captureTurn(const Book& book,Session& current,const Session::VisiblePage& currentSecond,
                   Session& next,const Session::VisiblePage& nextSecond);
  void transition(const PageTransition& transition);
  void drawRibbon(float amount);
  bool saveScreenshot(const Book& book,Session& session,const Session::VisiblePage& second,const std::string& directory);
  void boundaryFeedback(int direction,float amount);
  void settings(const ReadingSettings& settings,int selected);
  void pageChooser(std::size_t page,std::size_t count);
  void message(const std::string& message);
private:
  float landscapeProjection_[16]{};
  std::string libraryDirectory_="ux0:/data/VitaReader/books";
  void projection(Orientation orientation);
  void drawScene(vita2d_texture* texture,float offset=0,unsigned color=0xffffffff);
  void clip(const Rect& area);
  bool pdfFitWidth_=false;
  float pdfPan_=0,pdfMaxPan_=0,pdfZoom_=1,pdfPanX_=0,pdfMaxPanX_=0,pdfOverscroll_=0;
  struct ImageTexture { vita2d_texture* texture=nullptr; std::size_t bytes=0; };
  std::map<std::string,ImageTexture> images_;
  void clearImages();
  vita2d_pgf* font_=nullptr;
  vita2d_font* readingFont_=nullptr;
  int fontFamily_=0;
  int rawWidth(const std::string& text,float scale) const;
  int fontHeight(float scale) const;
  vita2d_texture* logo_=nullptr;
  vita2d_texture* mascots_=nullptr;
  double libraryTime_=0;
  Presentation presentation_{};
  bool reading_=false;
  std::vector<PaintRect> paper_,ribbon_;
  vita2d_texture* source_=nullptr;
  vita2d_texture* destination_=nullptr;
  bool surfacesFailed_=false;
  std::string openingTitle_;
  unsigned openingCover_=0xff5f674c;
  bool ensureSurfaces();
  void capture(vita2d_texture* target,const Book& book,Session& session,const Session::VisiblePage& second);
  void paint(const std::vector<PaintRect>& rectangles);
  void drawPage(const Page& page,int index,Position position,std::size_t count,std::size_t chapters);
  void text(int x,int y,const std::string& s,float scale=1,unsigned color=0xffe8e8e8);
  std::string fit(const std::string& s,int width,float scale=1) const;
};
}
