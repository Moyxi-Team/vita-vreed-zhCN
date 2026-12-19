#include "i18n/language.hpp"
#include "input/orientation.hpp"
#include "app/app.hpp"
#include "app/config.hpp"
#include "storage/settings.hpp"
#include "storage/file.hpp"
#include "storage/language.hpp"
#include <exception>
#include <cstdio>
#include <algorithm>
#include <stdexcept>
#include <dirent.h>
#include <sys/stat.h>
#include <cctype>
#include "audio/wav.hpp"
namespace vr {
void App::browseDirectory(const std::string& path) {
  std::vector<std::string> choices;
  if(path.empty())choices={"ux0:/","uma0:/","imc0:/","xmc0:/","ur0:/","gro0:/","grw0:/"};
  else {
    choices=directories(path);
    musicFolders_=choices.size();
    if(musicBrowser_) {
      std::vector<std::string> files;
      auto* dir=opendir(path.c_str());
      if(dir) { while(auto* e=readdir(dir)) {
        std::string name=e->d_name,ext=name.size()>=4?name.substr(name.size()-4):"";
        for(auto& c:ext)c=char(std::tolower(static_cast<unsigned char>(c)));
        struct stat st{}; const auto full=joinDirectory(path,name);
        if(ext==".wav"&&stat(full.c_str(),&st)==0&&S_ISREG(st.st_mode))files.push_back(name);
      } closedir(dir); }
      std::sort(files.begin(),files.end()); choices.insert(choices.end(),files.begin(),files.end());
    }
    choices.insert(choices.begin(),{musicBrowser_?tr("Default music","Musique par défaut"):tr("Select this folder","Choisir ce dossier"),tr(".. Parent folder",".. Dossier parent"),tr("Other storage","Autres stockages")});
  }
  browseDirectory_=path; directoryChoices_=std::move(choices); directoryOption_=0; directoryBrowser_=true;
}
void App::chooseDirectory(const std::string& path) {
  const auto normalized=normalizeLibraryDirectory(path);
  if(normalized.empty())throw std::runtime_error(tr("Invalid folder","Dossier invalide"));
  auto books=discover(normalized);
  if(!saveLibraryDirectory(config::librarySettings,normalized))throw std::runtime_error(tr("Folder: ","Dossier : ")+storageFailure);
  books_=std::move(books); selected_=0; libraryDirectory_=normalized; renderer_.libraryDirectory(normalized);
  directoryBrowser_=false; libraryOptions_=false; error_.clear();
}
void App::libraryOptionsInput(const Input& input) {
  if(input.back) { if(directoryBrowser_)directoryBrowser_=false; else libraryOptions_=false; return; }
  auto& selected=directoryBrowser_?directoryOption_:libraryOption_;
  const int count=directoryBrowser_?int(directoryChoices_.size()):5;
  const int step=input.up?-1:input.down?1:input.previous?-8:input.next?8:0;
  selected=std::clamp(selected+step,0,count-1);
  bool activate=input.open;
  if(input.touch.phase==TouchPhase::Down&&input.touch.x>=96&&input.touch.x<=864&&input.touch.y>=150&&input.touch.y<406) {
    const int row=(selected/8)*8+int((input.touch.y-150)/32);
    if(row<count) { activate=row==selected; selected=row; }
  }
  if(!activate)return;
  if(!directoryBrowser_) {
    if(selected==0) { auto books=discover(libraryDirectory_); books_=std::move(books); selected_=0; libraryOptions_=false; error_.clear(); }
    else if(selected==2)chooseDirectory(config::books);
    else if(selected==4) {
      musicBrowser_=true;
      try { browseDirectory(libraryDirectory_); error_.clear(); }
      catch(const std::exception& e) { browseDirectory(""); error_=e.what(); }
    }
    else if(selected==3) {
      const auto next=uiLanguage==Language::English?Language::Chinese:uiLanguage==Language::Chinese?Language::French:Language::English;
      if(!saveLanguage(config::languageSettings,next))throw std::runtime_error(std::string(tr("Language: ","Langue : "))+storageFailure);
      uiLanguage=next; error_.clear();
    }
    else {
      musicBrowser_=false;
      try { browseDirectory(libraryDirectory_); error_.clear(); }
      catch(const std::exception& e) { browseDirectory(""); error_=e.what(); }
    }
  } else if(browseDirectory_.empty()) { browseDirectory(directoryChoices_[selected]); error_.clear(); }
  else if(musicBrowser_&&(selected==0||std::size_t(selected)>=musicFolders_+3)) {
    const auto path=selected==0?std::string{}:joinDirectory(browseDirectory_,directoryChoices_[selected]);
    if(!path.empty()) {
      auto* file=std::fopen(path.c_str(),"rb"); long offset=0; std::uint32_t bytes=0;
      const bool valid=file&&wavData(file,offset,bytes); if(file)std::fclose(file);
      if(!valid)throw std::runtime_error(tr("Use PCM WAV, stereo, 16-bit, 48000 Hz","Utilisez un WAV PCM, stéréo, 16 bits, 48000 Hz"));
    }
    const auto file=std::string(config::data)+"/music.cfg";
    if(!writeFile(file+".tmp",path)||!replaceFile(file+".tmp",file))throw std::runtime_error(storageFailure);
    audio_.musicPath(path); directoryBrowser_=false; libraryOptions_=false; error_.clear();
  }
  else if(selected==0)chooseDirectory(browseDirectory_);
  else if(selected==1)browseDirectory(parentDirectory(browseDirectory_));
  else if(selected==2)browseDirectory("");
  else browseDirectory(joinDirectory(browseDirectory_,directoryChoices_[selected]));
}
bool App::bookmarked() const {
  return bookmark_.set&&session_.currentPageContains(bookmark_.chapter,bookmark_.offset);
}
void App::changeSetting(int row,int direction,const Measure& measure) {
  settingRow_=row;
  auto candidate=settings_;
  if(!adjustSetting(candidate,settingRow_,direction))return;
  const bool reflow=settingRow_<5||settingRow_==8||settingRow_==10;
  if(reflow) {
    renderer_.prepareLayout();
    try {
      renderer_.selectFont(candidate.fontFamily); const auto next=renderer_.readingPresentation(candidate,books_[selected_].format==Book::Format::Pdf);
      auto updated=session_; updated.repaginate(next.layout,measure); renderer_.configure(next); session_=std::move(updated); presentation_=next; refreshPages_=true;
    } catch(...) { renderer_.selectFont(settings_.fontFamily); throw; }
  }
  if(candidate.orientation!=settings_.orientation) { swipe_=SwipeGesture{}; pdfTouch_=PdfGesture{}; renderer_.defaultPdfZoom(); }
  settings_=candidate; audio_.settings(settings_.pageSound,settings_.soundVolume);
  error_.clear(); if(reflow)checkpoint();
  if(!saveSettings(config::settings,settings_))error_=tr("Settings: ","Réglages : ")+storageFailure;
}
void App::toggleBookmark(double nowMs,const Measure& measure) {
  finishTurn(nowMs);
  const bool active=bookmarked();
  auto saved=session_.position; saved.resumePinned=!active;
  if(savePosition(books_[selected_].path,saved)) {
    books_[selected_].position=saved;
    bookmark_={!active,saved.chapter,saved.offset}; ribbon_.setVisible(!active,nowMs);
    audio_.emit(active?AudioEvent::BookmarkRemove:AudioEvent::BookmarkInsert); error_.clear();
    if(!active&&settings_.bookmarkScreenshot) {
      refreshSecond(measure); renderer_.prepareImages({&session_.page(),second_.page.get()});
      if(!renderer_.saveScreenshot(books_[selected_],session_,second_,config::screenshots))
        error_=tr("Bookmark saved, screenshot: ","Signet enregistré, capture : ")+storageFailure;
    }
  } else error_=tr("Bookmark: ","Signet : ")+storageFailure;
}

int App::pageStep(const Input& input) const {
  switch(settings_.orientation) {
    case Orientation::Horizontal:
      if(input.rawUp)return 10; if(input.rawDown)return -10;
      if(input.rawLeft)return -1; if(input.rawRight)return 1; break;
    case Orientation::VerticalRight:
      if(input.rawUp)return -1; if(input.rawDown)return 1;
      if(input.rawLeft)return -10; if(input.rawRight)return 10; break;
    case Orientation::VerticalLeft:
      if(input.rawUp)return 1; if(input.rawDown)return -1;
      if(input.rawLeft)return 10; if(input.rawRight)return -10; break;
  }
  // The shoulder buttons stay one page at a time; a zoomed PDF owns the sticks for panning.
  if(input.triggerPrevious)return -1;
  if(input.triggerNext)return 1;
  const bool panning=books_[selected_].format==Book::Format::Pdf&&renderer_.pdfZoomed();
  if(!panning) { if(input.stickLeft)return -1; if(input.stickRight)return 1; }
  return 0;
}
std::vector<std::string> App::readerMenuItems() const {
  std::vector<std::string> items;
  items.push_back(tr("Go to a page","Aller a une page"));
  items.push_back(std::string(tr("Reading mode","Mode de lecture"))+": "+modeName(settings_.mode));
  items.push_back(std::string(tr("Page margins","Marges"))+": "+settingValue(settings_,4));
  items.push_back(std::string(tr("Orientation","Orientation"))+": "+settingValue(settings_,10));
  items.push_back(tr("Bookmark (L+R)","Signet (L+R)"));
  items.push_back(tr("Settings","Reglages"));
  items.push_back(tr("Back to library","Retour a la bibliotheque"));
  return items;
}
void App::readerMenuInput(const Input& input,const Measure& measure) {
  if(input.back||input.menu) { readerMenu_=false; return; }
  constexpr int rows=7;
  if(input.up)readerMenuRow_=(readerMenuRow_+rows-1)%rows;
  else if(input.down)readerMenuRow_=(readerMenuRow_+1)%rows;
  if(!input.open)return;
  switch(readerMenuRow_) {
    case 0: {
      finishTurn(input.nowMs); readerMenu_=false; overlay_=false;
      renderer_.prepareLayout(); jumpCount_=session_.totalPageCount(measure);
      jumpPage_=session_.globalPageIndex(); jumpOpen_=true; error_.clear();
      break;
    }
    case 1: finishTurn(input.nowMs); changeSetting(0,1,measure); break;
    case 2: finishTurn(input.nowMs); changeSetting(4,1,measure); break;
    case 3: finishTurn(input.nowMs); changeSetting(10,1,measure); break;
    case 4: readerMenu_=false; toggleBookmark(input.nowMs,measure); break;
    case 5: readerMenu_=false; overlay_=true; settingRow_=0; break;
    default:
      readerMenu_=false; finishTurn(input.nowMs); checkpoint();
      state_=State::Library; audio_.emit(AudioEvent::StartupMusic); break;
  }
}
void App::refreshSecond(const Measure& measure) {
  if(!refreshPages_)return;
  second_={}; refreshPages_=false;
  if(presentation_.pageCount==2) {
    try { renderer_.prepareLayout(); second_=session_.secondPage(measure); }
    catch(const std::exception& e) { error_=e.what(); }
  }
}
void App::prepareNextPage(const Measure& measure) {
  const auto& book=books_[selected_];
  // A PDF viewport is respanned on demand, so there is nothing worth caching here.
  if(book.format==Book::Format::Pdf) { probeTried_=false; probeReady_=false; return; }
  ProbeKey key;
  key.chapter=session_.position.chapter; key.page=session_.position.page;
  key.count=session_.pageCount(); key.pageCount=presentation_.pageCount;
  key.chapters=session_.chapterCount(); key.family=settings_.fontFamily;
  if(probeTried_&&key==probeKey_)return;
  probeKey_=key; probeTried_=true; probeReady_=false;
  try {
    nextProbe_=session_; nextProbeSecond_={};
    if(!nextProbe_.turn(1,measure,presentation_.pageCount))return; // Last page: nothing to prepare.
    if(presentation_.pageCount==2)nextProbeSecond_=nextProbe_.secondPage(measure);
    // The visible pages stay in the list: prepareImages evicts textures it is not told
    // about, and dropping the page on screen would blank its pictures on the next frame.
    renderer_.prepareImages({&session_.page(),second_.page.get(),&nextProbe_.page(),nextProbeSecond_.page.get()});
    probeReady_=renderer_.prepareNextScene(book,nextProbe_.page(),nextProbe_.position,nextProbe_.pageCount(),
                                           nextProbe_.chapterCount(),nextProbeSecond_);
  } catch(const std::exception&) { probeReady_=false; }
}
void App::turnEvents(TurnEvents events,double nowMs) {
  if(events.sound)audio_.emit(events.direction>0?AudioEvent::PageForward:AudioEvent::PageBackward);
  if(events.commit) {
    renderer_.resetPdfPan();
    second_=std::move(candidateSecond_); refreshPages_=false;
    frameStats_.lastTurnMs=nowMs-turnStarted_; checkpoint();
  }
  if(events.cancel)candidateSecond_={};
}
void App::finishTurn(double nowMs) { turnEvents(turn_.finish(),nowMs); }
void App::requestTurn(int direction,const Measure& measure,const TouchPoint* touch) {
  finishTurn(platform_.nowMs());
  renderer_.prepareLayout(); refreshSecond(measure);
  // A forward tap reuses the candidate resolved while the page sat idle: its chapter
  // is already parsed, paginated and painted, so the tap no longer stalls on any of it.
  bool prepared=false;
  if(direction>0&&probeReady_&&books_[selected_].format!=Book::Format::Pdf) {
    ProbeKey key;
    key.chapter=session_.position.chapter; key.page=session_.position.page;
    key.count=session_.pageCount(); key.pageCount=presentation_.pageCount;
    key.chapters=session_.chapterCount(); key.family=settings_.fontFamily;
    if(key==probeKey_) {
      prepared=turn_.adopt(session_,direction,std::make_unique<Session>(nextProbe_));
      probeReady_=false; probeTried_=false;
    }
  }
  if(!prepared&&!turn_.prepare(session_,direction,measure,presentation_.pageCount)) {
    feedback_.trigger(direction,platform_.nowMs()); return;
  }
  try {
    candidateSecond_={};
    if(prepared&&presentation_.pageCount==2)candidateSecond_=std::move(nextProbeSecond_);
    else if(presentation_.pageCount==2)candidateSecond_=turn_.candidate()->secondPage(measure);
    renderer_.prepareImages({&session_.page(),second_.page.get(),&turn_.candidate()->page(),candidateSecond_.page.get()});
    auto kind=animationFor(settings_);
    if(kind!=TransitionKind::None&&!renderer_.captureTurn(books_[selected_],session_,second_,*turn_.candidate(),candidateSecond_)) {
      kind=TransitionKind::None; error_=tr("Animation unavailable: instant page turn","Animation indisponible : changement instantané");
    } else error_.clear();
    turnStarted_=platform_.nowMs();
    // Capturing both surfaces happens inside this frame; the cost of that work must
    // not be mistaken for a stalled frame, otherwise the fresh animation is ended
    // by the stall guard on the very next iteration.
    lastFrame_=turnStarted_;
    bool started=false;
    if(touch) {
      const auto page=presentation_.paper[direction>0?presentation_.pageCount-1:0];
      started=turn_.beginDrag(kind,turnStarted_,touch->x,touch->y,float(page.width),float(page.y),float(page.height));
    } else started=turn_.start(kind,turnStarted_,interaction::tapCapMs);
    if(!started) {
      turn_.abort(); candidateSecond_={};
      feedback_.trigger(direction,platform_.nowMs());
    }
  } catch(...) { turn_.abort(); candidateSecond_={}; throw; }
}
void App::checkpoint() {
  if(books_[selected_].position.resumePinned)return;
  books_[selected_].position=session_.position;
  books_[selected_].position.resumePinned=false;
  if(!savePosition(books_[selected_].path,books_[selected_].position))error_=tr("Position: ","Position : ")+storageFailure;
}
void App::run() {
  uiLanguage=loadLanguage(config::languageSettings);
  try {
    prepareStorage();
  } catch(const std::exception& e) { error_=tr("Storage: ","Stockage : ")+std::string(e.what()); }
  try {
    settings_=loadSettings(config::settings); audio_.settings(settings_.pageSound,settings_.soundVolume);
    try { renderer_.selectFont(settings_.fontFamily); }
    catch(const std::exception& e) { settings_.fontFamily=0; error_=e.what(); }
    libraryDirectory_=loadLibraryDirectory(config::librarySettings); renderer_.libraryDirectory(libraryDirectory_);
    std::string music; if(readFile(std::string(config::data)+"/music.cfg",music))audio_.musicPath(music);
    audio_.emit(AudioEvent::StartupMusic); books_=discover(libraryDirectory_);
  } catch(const std::exception& e) { error_=e.what(); }
  auto measure=[&](const std::string& s,float scale){return renderer_.measure(s,scale);};
  bool running=true;
  while(running) {
    auto input=platform_.poll();
    if(state_==State::Reader&&!overlay_&&!jumpOpen_&&!readerMenu_&&books_[selected_].format==Book::Format::Pdf)input.touch=input.documentTouch;
    if(state_!=State::Library)orientInput(input,presentation_.orientation);
    if(state_!=State::Reader||overlay_||jumpOpen_||input.rescan||input.back||input.jump||input.bookmark||input.menu||readerMenu_) { pdfTouch_=PdfGesture{}; renderer_.stopPdfMotion(); }
    if(lastFrame_>0) {
      const auto delta=input.nowMs-lastFrame_; frameStats_.frame(delta);
      frameSeconds_=std::clamp(delta,0.0,double(interaction::pauseGapMs))/1000.0;
      // A slow frame (page rasterised, image decoded, surfaces captured) used to snap
      // the running turn to its end state, which showed up as a missing animation.
      // Only a genuine pause may end the turn; a merely slow frame re-bases the clock.
      if(delta>interaction::pauseGapMs) {
        // Only a drag that is waiting for the finger may be abandoned after a real
        // pause. An automatic animation (Completing/Cancelling) never needs input, so
        // it is always re-based instead of being snapped to its end state.
        const bool waitingForInput=turn_.motion().state()==TurnState::Dragging;
        if(waitingForInput&&delta>interaction::resumeGapMs)finishTurn(input.nowMs);
        else turn_.rebase(input.nowMs);
      }
    }
    lastFrame_=input.nowMs;
    try {
      if(state_==State::Opening) {
        if(input.quit)running=false;
        if(input.back) { state_=State::Library; audio_.emit(AudioEvent::StartupMusic); }
        else if(input.nowMs-openingStarted_>=650)state_=State::Reader;
      } else if(state_==State::Library) {
        if(input.quit)running=false;
        if(input.rescan) { libraryOptions_=!libraryOptions_; directoryBrowser_=false; musicBrowser_=false; error_.clear(); }
        if(libraryOptions_)libraryOptionsInput(input);
        else {
        if((input.up||input.previous)&&selected_>0)--selected_;
        if((input.down||input.next)&&selected_+1<books_.size())++selected_;
        if(input.back)error_.clear();
        if(input.touch.phase==TouchPhase::Down&&input.touch.x>=48&&input.touch.x<918) {
          const int row=input.touch.y>=290?1:0,col=int((input.touch.x-48)/87);
          const auto index=(selected_/20)*20+row*10+col;
          if(col<10&&index<books_.size()&&input.touch.y>=100+row*208&&input.touch.y<=260+row*208) {
            if(index==selected_)input.open=true; else selected_=index;
          }
        }
        if(input.open&&!books_.empty()) {
          renderer_.prepareLayout();
          const auto next=renderer_.readingPresentation(settings_,books_[selected_].format==Book::Format::Pdf);
          session_.open(books_[selected_],measure,next.layout);
          renderer_.resetPdfPan();
          renderer_.configure(next); presentation_=next;
          renderer_.defaultPdfZoom(); pdfTouch_=PdfGesture{}; swipe_=SwipeGesture{};
          state_=State::Reader; overlay_=false; jumpOpen_=false; readerMenu_=false;
          const auto saved=books_[selected_].position;
          bookmark_={saved.resumePinned,saved.chapter,saved.offset}; ribbon_.setVisible(bookmarked(),input.nowMs,true);
          audio_.emit(AudioEvent::StopMusic);
          refreshPages_=true; refreshSecond(measure); renderer_.prepareImages({&session_.page(),second_.page.get()});
          if(renderer_.captureOpening(books_,selected_,session_,second_)) { state_=State::Opening; openingStarted_=platform_.nowMs(); }
          error_.clear();
        }
        }
      } else {
        turnEvents(turn_.tick(input.nowMs),input.nowMs);
        if(input.quit) { finishTurn(input.nowMs); checkpoint(); running=false; }
        else if(readerMenu_) readerMenuInput(input,measure);
        else if(input.menu) {
          finishTurn(input.nowMs); overlay_=false; jumpOpen_=false;
          readerMenu_=true; readerMenuRow_=0; error_.clear();
        }
        else if(input.jump) {
          finishTurn(input.nowMs); overlay_=false;
          if(jumpOpen_)jumpOpen_=false;
          else {
            renderer_.prepareLayout(); jumpCount_=session_.totalPageCount(measure);
            jumpPage_=session_.globalPageIndex(); jumpOpen_=true;
          }
        } else if(jumpOpen_) {
          if(input.back)jumpOpen_=false;
          else if(input.open) {
            if(session_.goToPage(jumpPage_,measure)) {
              jumpOpen_=false; refreshPages_=true; candidateSecond_={}; error_.clear(); renderer_.resetPdfPan(); checkpoint();
            }
          } else {
            const int step=pageStep(input);
            const auto distance=std::size_t(step<0?-step:step);
            if(step<0)jumpPage_=distance>jumpPage_?0:jumpPage_-distance;
            if(step>0)jumpPage_+=std::min(distance,jumpCount_-1-jumpPage_);
            const auto track=pageChooserTrack(presentation_);
            if((input.touch.phase==TouchPhase::Down||input.touch.phase==TouchPhase::Move)&&input.touch.y>=track.y-25&&input.touch.y<=track.y+30)
              jumpPage_=std::size_t(std::clamp(double(input.touch.x-track.x)/track.width,0.0,1.0)*(jumpCount_-1)+0.5);
          }
        } else if(overlay_) {
          if(input.back)overlay_=false;
          else if(input.up)settingRow_=(settingRow_+settingsRowCount-1)%settingsRowCount;
          else if(input.down)settingRow_=(settingRow_+1)%settingsRowCount;
          else if(input.previous||input.next)changeSetting(settingRow_,input.next?1:-1,measure);
        } else if(input.back) { finishTurn(input.nowMs); checkpoint(); state_=State::Library; audio_.emit(AudioEvent::StartupMusic); }
        else if(input.bookmark) { toggleBookmark(input.nowMs,measure); }
        else if(input.rescan) { finishTurn(input.nowMs); changeSetting(0,1,measure); }
        else if(input.square) { finishTurn(input.nowMs); changeSetting(4,1,measure); }
        else if(books_[selected_].format==Book::Format::Pdf&&input.open) {
          pdfTouch_=PdfGesture{}; renderer_.stopPdfMotion();
          finishTurn(input.nowMs); renderer_.togglePdfZoom();
        } else if(pageStep(input)!=0) {
          const int step=pageStep(input);
          pdfTouch_=PdfGesture{}; renderer_.stopPdfMotion(); finishTurn(input.nowMs);
          if(step==1||step==-1)requestTurn(step,measure);
          else {
            const auto total=session_.totalPageCount(measure);
            if(total>0) {
              const long last=long(total)-1;
              const long current=long(session_.globalPageIndex());
              const long target=std::clamp(current+long(step),0L,last);
              if(target!=current&&session_.goToPage(std::size_t(target),measure)) {
                refreshPages_=true; candidateSecond_={}; error_.clear();
                renderer_.resetPdfPan(); checkpoint();
              }
            }
          }
        } else if(books_[selected_].format==Book::Format::Pdf&&renderer_.pdfZoomed()&&(input.stickX!=0||input.stickY!=0)) {
          pdfTouch_=PdfGesture{}; renderer_.stopPdfMotion(); finishTurn(input.nowMs);
          constexpr float panSpeed=720;
          renderer_.panPdfPixels(-input.stickX*panSpeed*frameSeconds_,-input.stickY*panSpeed*frameSeconds_);
        } else if(books_[selected_].format==Book::Format::Pdf) {
          if(input.pinch.active) {
            pdfTouch_=PdfGesture{}; renderer_.stopPdfMotion();
            renderer_.panPdfPixels(-input.pinch.dx,-input.pinch.dy);
            renderer_.zoomPdf(input.pinch.scale,input.pinch.x,input.pinch.y);
          } else {
            const bool continuePan=input.touch.phase==TouchPhase::Down&&(input.pinch.ended||renderer_.pdfMoving());
            if(input.touch.phase==TouchPhase::Down||input.touch.phase==TouchPhase::Cancel)renderer_.stopPdfMotion();
            auto point=input.touch;
            if(continuePan) {
              pdfTouch_.resumePan(point,input.nowMs); point.phase=TouchPhase::None;
            }
            const auto action=pdfTouch_.update(point,input.nowMs,presentation_.width,renderer_.pdfZoomed(),presentation_.height);
            if(action.turn||action.control==0||action.control==4) {
              const int direction=action.control==0?-1:action.control==4?1:action.turn;
              pdfTouch_=PdfGesture{}; renderer_.stopPdfMotion(); requestTurn(direction,measure);
            } else if(action.control==2)renderer_.fitPdfPage();
            else if(action.control==1||action.control==3)renderer_.zoomPdf(action.control==1?0.8f:1.25f,presentation_.width/2,presentation_.height/2);
            else if(action.zoom)renderer_.zoomPdf(1,action.x,action.y,true);
            else if(action.pan||action.panX)renderer_.dragPdf(action.panX,action.pan,input.nowMs);
            if(action.release)renderer_.releasePdf(input.nowMs);
          }
        } else {
          const auto direction=swipe_.update(input.touch);
          if(direction) { requestTurn(direction,measure,&swipe_.start()); turn_.motion().drag(input.touch.x,platform_.nowMs()); }
          else if(input.touch.phase==TouchPhase::Move)turn_.motion().drag(input.touch.x,input.nowMs);
          else if(input.touch.phase==TouchPhase::Up)turn_.motion().release(input.nowMs);
          else if(input.touch.phase==TouchPhase::Cancel&&turn_.motion().state()==TurnState::Dragging)turn_.motion().cancel(input.nowMs);
        }
      }
    } catch(const std::exception& e) { error_=e.what(); }
    const auto renderNow=platform_.nowMs();
    if(state_==State::Reader&&!overlay_&&!jumpOpen_&&!readerMenu_&&books_[selected_].format==Book::Format::Pdf)renderer_.tickPdf(renderNow);
    if(state_==State::Reader) {
      turnEvents(turn_.tick(renderNow),renderNow);
      const bool changed=refreshPages_; refreshSecond(measure);
      if(changed)renderer_.prepareImages({&session_.page(),second_.page.get()});
      ribbon_.setVisible(bookmarked()&&settings_.mode==ReadingMode::Book,renderNow); ribbon_.tick(renderNow);
      // Cache the page outside the frame that draws it: the next input poll then runs
      // immediately, so a tap starts the turn on the frame it was made.
      if(!turn_.motion().active())
        renderer_.prepareReaderScene(books_[selected_],session_.page(),session_.position,session_.pageCount(),session_.chapterCount(),second_);
      // Same idea for the landing page of a forward turn: resolved and painted while
      // the reader is idle, so the tap itself has no page to prepare any more.
      if(!turn_.motion().active()&&!overlay_&&!jumpOpen_&&!readerMenu_)prepareNextPage(measure);
    }
    renderer_.begin(state_!=State::Library);
    if(state_==State::Library) {
      renderer_.library(books_,selected_,renderNow);
      if(libraryOptions_) {
        if(directoryBrowser_)renderer_.menuPanel(musicBrowser_?tr("Choose music (WAV)","Choisir une musique (WAV)"):tr("Choose books folder","Choisir le dossier des livres"),browseDirectory_.empty()?tr("Vita storage","Stockages de la Vita"):browseDirectory_,directoryChoices_,directoryOption_);
        else renderer_.menuPanel(tr("Library options","Options de la bibliothèque"),libraryDirectory_,{tr("Refresh books","Actualiser les livres"),tr("Choose books folder","Choisir le dossier des livres"),tr("Restore default folder","Rétablir le dossier par défaut"),std::string(tr("Language / Langue: ","Langue / Language : "))+languageCode(uiLanguage),tr("Choose background music (WAV)","Choisir la musique de fond (WAV)")},libraryOption_);
      }
    }
    else if(state_==State::Opening)renderer_.opening(float((renderNow-openingStarted_)/650),selected_);
    else {
      if(turn_.motion().active()&&turn_.motion().kind()!=TransitionKind::None) {
        renderer_.transition(turn_.motion()); renderer_.drawRibbon(ribbon_.amount());
      } else renderer_.reader(books_[selected_],session_.page(),session_.position,session_.pageCount(),session_.chapterCount(),second_,ribbon_.amount());
      renderer_.boundaryFeedback(feedback_.direction(),feedback_.amount(renderNow));
      if(overlay_)renderer_.settings(settings_,settingRow_);
      if(jumpOpen_)renderer_.pageChooser(jumpPage_,jumpCount_);
      if(readerMenu_)renderer_.readerMenu(readerMenuItems(),readerMenuRow_);
    }
    if(!error_.empty())renderer_.message(error_);
    renderer_.finish();
#ifndef NDEBUG
    if(frameStats_.frames&&frameStats_.frames%300==0)std::fprintf(stderr,"VitaReader frames=%llu mean=%.2fms max=%.2fms gaps=%llu turn=%.2fms\n",
      static_cast<unsigned long long>(frameStats_.frames),frameStats_.totalMs/frameStats_.frames,frameStats_.maxMs,
      static_cast<unsigned long long>(frameStats_.longGaps),frameStats_.lastTurnMs);
#endif
  }
}
}
