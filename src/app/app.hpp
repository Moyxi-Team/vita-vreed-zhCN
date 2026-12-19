#pragma once
#include "platform/vita.hpp"
#include "rendering/renderer.hpp"
#include "reader/session.hpp"
#include "reader/turn_transaction.hpp"
#include "platform/vita_audio.hpp"
#include "platform/frame_stats.hpp"
#include "input/pdf_gesture.hpp"
#include "storage/library_settings.hpp"
namespace vr {
class App {
public: void run();
private:
  enum class State { Library,Opening,Reader }; State state_=State::Library;
  double openingStarted_=0;
  Vita platform_; Renderer renderer_; Session session_;
  VitaAudio audio_;
  ReaderTurn turn_;
  SwipeGesture swipe_;
  PdfGesture pdfTouch_;
  RibbonMotion ribbon_;
  EdgeFeedback feedback_;
  FrameStats frameStats_;
  double lastFrame_=0,turnStarted_=0;
  std::vector<Book> books_; std::size_t selected_=0; std::string error_;
  ReadingSettings settings_; Presentation presentation_{};
  Session::VisiblePage second_;
  Session::VisiblePage candidateSecond_;
  bool refreshPages_=true;
  bool overlay_=false;
  bool jumpOpen_=false;
  std::size_t jumpPage_=0,jumpCount_=1;
  // START menu: the only place settings, mode, margins and the chooser are reachable.
  bool readerMenu_=false;
  int readerMenuRow_=0;
  int settingRow_=0;
  double frameSeconds_=1.0/60;
  std::string libraryDirectory_=config::books,browseDirectory_;
  bool libraryOptions_=false,directoryBrowser_=false,musicBrowser_=false;
  std::size_t musicFolders_=0;
  int libraryOption_=0,directoryOption_=0;
  std::vector<std::string> directoryChoices_;
  void browseDirectory(const std::string& path);
  void chooseDirectory(const std::string& path);
  void libraryOptionsInput(const Input& input);
  struct TemporaryBookmark { bool set=false; std::size_t chapter=0,offset=0; } bookmark_;
  bool bookmarked() const;
  void changeSetting(int row,int direction,const Measure& measure);
  void toggleBookmark(double nowMs,const Measure& measure);
  // Page steps come from the D-pad only, mapped by the screen orientation:
  // landscape up/down are ten pages, portrait up/down are one.
  int pageStep(const Input& input) const;
  std::vector<std::string> readerMenuItems() const;
  void readerMenuInput(const Input& input,const Measure& measure);
  void refreshSecond(const Measure& measure);
  // While a page sits untouched, the forward turn's landing page is resolved and
  // painted ahead of time, so tapping "next" only has to start the animation.
  void prepareNextPage(const Measure& measure);
  struct ProbeKey {
    std::size_t chapter=~std::size_t(0),page=~std::size_t(0),count=0,pageCount=0,chapters=0;
    int family=0;
    bool operator==(const ProbeKey& other) const {
      return chapter==other.chapter&&page==other.page&&count==other.count&&pageCount==other.pageCount
             &&chapters==other.chapters&&family==other.family;
    }
  };
  Session nextProbe_;
  Session::VisiblePage nextProbeSecond_;
  ProbeKey probeKey_{};
  bool probeTried_=false,probeReady_=false;
  void requestTurn(int direction,const Measure& measure,const TouchPoint* touch=nullptr);
  void turnEvents(TurnEvents events,double nowMs);
  void finishTurn(double nowMs);
  void checkpoint();
};
}
