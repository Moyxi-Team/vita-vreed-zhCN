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
#include "reader/pdf_viewport.hpp"
namespace vr {
class Renderer {
public:
  Renderer(); ~Renderer();
  Renderer(const Renderer&)=delete; Renderer& operator=(const Renderer&)=delete;
  int measure(const std::string& text,float scale) const;
  void prepareLayout();
  void selectFont(int family);
  void togglePdfZoom() { pdfView_.toggleFit(); }
  void fitPdfPage() { pdfView_.defaults(false); }
  void panPdf(int direction);
  void resetPdfPan() { pdfView_.resetPan(); }
  bool pdfZoomed() const { return pdfView_.zoomed(); }
  bool pdfMoving() const { return pdfView_.moving(); }
  void zoomPdf(float factor,float x,float y,bool doubleTap=false);
  void stopPdfMotion() { pdfView_.beginDrag(); }
  void dragPdf(float x,float y,double now) { pdfView_.drag(x,y,now); }
  void panPdfPixels(float x,float y) { pdfView_.stop(); pdfView_.pan(x,y); }
  void releasePdf(double now) { pdfView_.release(now); }
  void tickPdf(double now) { pdfView_.tick(now); }
  void prepareImages(std::initializer_list<const Page*> pages);
  Presentation readingPresentation(const ReadingSettings& settings,bool pdf=false) const;
  void defaultPdfZoom() { pdfView_.defaults(presentation_.orientation==Orientation::Horizontal); }
  void configure(const Presentation& presentation);
  void begin(bool reading); void finish();
  void library(const std::vector<Book>& books,std::size_t selected,double nowMs=0);
  void libraryDirectory(const std::string& directory) { libraryDirectory_=directory; }
  void menuPanel(const std::string& title,const std::string& subtitle,const std::vector<std::string>& choices,int selected);
  bool captureOpening(const std::vector<Book>& books,std::size_t selected,Session& session,const Session::VisiblePage& second);
  void opening(float progress,std::size_t selected);
  void reader(const Book& book,const Page& page,Position position,std::size_t pageCount,
              std::size_t chapters,const Session::VisiblePage& second,float ribbon=0);
  // Rebuilds the cached reading scene outside the drawing pass. Drawing a page used
  // to cost one glyph quad per character every single frame, which kept the input
  // poll from running often enough for a tap to feel immediate. With the scene cached
  // a frame is a single textured quad, so the turn starts on the frame of the touch.
  void prepareReaderScene(const Book& book,const Page& page,Position position,std::size_t pageCount,
                          std::size_t chapters,const Session::VisiblePage& second);
  void invalidateReaderScene() { readerSceneValid_=false; }
  // The page a forward turn will land on is painted into the turn's target surface
  // while the reader is idle. A tap then only has to start the animation, instead of
  // rasterising a whole page first and only afterwards moving anything on screen.
  bool prepareNextScene(const Book& book,const Page& page,Position position,std::size_t pageCount,
                        std::size_t chapters,const Session::VisiblePage& second);
  void invalidateNextScene() { nextSceneValid_=false; }
  bool nextSceneReady(const Book& book,Session& next,const Session::VisiblePage& nextSecond) const;
  bool captureTurn(const Book& book,Session& current,const Session::VisiblePage& currentSecond,
                   Session& next,const Session::VisiblePage& nextSecond);
  void transition(const PageTransition& transition);
  void drawRibbon(float amount);
  bool saveScreenshot(const Book& book,Session& session,const Session::VisiblePage& second,const std::string& directory);
  void boundaryFeedback(int direction,float amount);
  void settings(const ReadingSettings& settings,int selected);
  void pageChooser(std::size_t page,std::size_t count);
  void readerMenu(const std::vector<std::string>& items,int selected);
  void message(const std::string& message);
private:
  float landscapeProjection_[16]{};
  std::string libraryDirectory_="ux0:/data/VitaReader/books";
  void projection(Orientation orientation);
  void drawScene(vita2d_texture* texture,float offset=0,unsigned color=0xffffffff);
  void drawSceneFolded(vita2d_texture* texture,float scaleX,unsigned color=0xffffffff);
  void drawFlip(float progress,int direction);
  void clip(const Rect& area);
  PdfViewport pdfView_;
  struct ImageTexture { vita2d_texture* texture=nullptr; std::size_t bytes=0; };
  std::map<std::string,ImageTexture> images_;
  void clearImages();
  vita2d_pgf* font_=nullptr;
  vita2d_font* uiFont_=nullptr;
  unsigned uiSize(float scale) const;
  vita2d_font* readingFont_=nullptr;
  int fontFamily_=0;
  int rawWidth(const std::string& text,float scale) const;
  int rawWidthUncached(const std::string& text,float scale) const;
  // Glyph advances never change for a given size, so both measurement paths memoise.
  // Without this the same line was re-measured glyph by glyph on every frame.
  struct WidthCache { std::map<std::string,int> raw,advance; };
  mutable std::map<float,WidthCache> widths_;
  void clearWidths() { widths_.clear(); }
  int cachedWidth(const std::string& text,float scale,bool advance) const;
  int fontHeight(float scale) const;
  vita2d_texture* logo_=nullptr;
  vita2d_texture* mascots_=nullptr;
  double libraryTime_=0;
  Presentation presentation_{};
  bool reading_=false;
  bool capturing_=false;
  std::vector<PaintRect> paper_,ribbon_;
  vita2d_texture* source_=nullptr;
  vita2d_texture* destination_=nullptr;
  bool surfacesFailed_=false;
  std::string openingTitle_;
  unsigned openingCover_=0xff5f674c;
  bool ensureSurfaces();
  bool ensureReaderScene();
  struct ReaderSceneKey {
    std::size_t chapter=0,page=0,secondChapter=0,secondPage=0,pageCount=0,count=0,chapters=0;
    int width=0,height=0,family=0;
    bool operator==(const ReaderSceneKey& o) const {
      return chapter==o.chapter&&page==o.page&&secondChapter==o.secondChapter&&secondPage==o.secondPage
        &&pageCount==o.pageCount&&count==o.count&&chapters==o.chapters&&width==o.width
        &&height==o.height&&family==o.family;
    }
  };
  vita2d_texture* readerScene_=nullptr;
  bool readerSceneValid_=false,readerSceneFailed_=false;
  ReaderSceneKey readerSceneKey_{};
  bool nextSceneValid_=false;
  ReaderSceneKey nextSceneKey_{};
  ReaderSceneKey sceneKey(const Book& book,const Page& page,Position position,std::size_t count,
                          std::size_t chapters,const Session::VisiblePage& second) const;
  void drawReaderScene(const Book& book,const Page& page,Position position,std::size_t count,
                       std::size_t chapters,const Session::VisiblePage& second,float ribbon);
  void capture(vita2d_texture* target,const Book& book,Session& session,const Session::VisiblePage& second);
  void paint(const std::vector<PaintRect>& rectangles);
  void drawPage(const Page& page,int index,Position position,std::size_t count,std::size_t chapters);
  void text(int x,int y,const std::string& s,float scale=1,unsigned color=0xffe8e8e8);
  std::string fit(const std::string& s,int width,float scale=1) const;
};
}
