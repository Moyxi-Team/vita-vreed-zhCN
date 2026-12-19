#include "i18n/language.hpp"
#include "reader/orientation.hpp"
#include "rendering/renderer.hpp"
#include "app/identity.hpp"
#include "rendering/typography.hpp"
#include "storage/file.hpp"
#include "storage/atomic_file.hpp"
#include <ctime>
#include <sstream>
#include <iomanip>
#include <stdexcept>
#include <algorithm>
#include <cmath>
#include <png.h>
#include <set>
#include <cstring>
#include <psp2/sysmodule.h>
extern "C" { extern float _vita2d_ortho_matrix[16]; }
namespace vr {
namespace {
// The selectable reading fonts (DejaVu) carry no Han glyphs, so CJK runs are measured and drawn
// with the bundled Noto Sans SC while Latin text keeps the typeface chosen in the settings.
unsigned decodeCodePoint(const std::string& s,std::size_t& i) {
  const unsigned char lead=static_cast<unsigned char>(s[i]);
  int extra=0; unsigned cp=0;
  if(lead<0x80) { cp=lead; extra=0; }
  else if((lead>>5)==0x06) { cp=lead&0x1f; extra=1; }
  else if((lead>>4)==0x0e) { cp=lead&0x0f; extra=2; }
  else if((lead>>3)==0x1e) { cp=lead&0x07; extra=3; }
  else { ++i; return 0xfffd; }
  if(i+std::size_t(extra)>=s.size()) { i=s.size(); return 0xfffd; }
  for(int k=1;k<=extra;++k) cp=(cp<<6)|(static_cast<unsigned char>(s[i+k])&0x3f);
  i+=std::size_t(extra)+1; return cp;
}
bool cjkCodePoint(unsigned cp) {
  return (cp>=0x2e80&&cp<=0x9fff)||(cp>=0xf900&&cp<=0xfaff)||(cp>=0xfe30&&cp<=0xfe4f)||
         (cp>=0xff00&&cp<=0xffef)||(cp>=0x3000&&cp<=0x303f)||cp>=0x20000;
}
bool hasCjk(const std::string& s) {
  for(std::size_t i=0;i<s.size();) if(cjkCodePoint(decodeCodePoint(s,i))) return true;
  return false;
}
template<class Fn> void forEachScript(const std::string& s,Fn fn) {
  std::size_t i=0;
  while(i<s.size()) {
    const std::size_t start=i; const bool cjk=cjkCodePoint(decodeCodePoint(s,i));
    while(i<s.size()) { const std::size_t save=i; if(cjkCodePoint(decodeCodePoint(s,i))!=cjk) { i=save; break; } }
    fn(cjk,s.substr(start,i-start));
  }
}
// Reading text and fallback glyphs must share one pixel size so mixed lines keep a common baseline.
unsigned glyphSize(float scale) { const int size=int(24*scale); return unsigned(size<1?1:size); }
}
Renderer::Renderer() {
  if(sceSysmoduleLoadModule(SCE_SYSMODULE_PGF)<0)throw std::runtime_error(tr("PGF module unavailable","Module PGF indisponible"));
  if(vita2d_init()<0) { sceSysmoduleUnloadModule(SCE_SYSMODULE_PGF); throw std::runtime_error(tr("Graphics initialization failed","Échec de l’initialisation graphique")); }
  std::memcpy(landscapeProjection_,_vita2d_ortho_matrix,sizeof(landscapeProjection_));
  font_=vita2d_load_default_pgf();
  if(!font_) { vita2d_fini(); sceSysmoduleUnloadModule(SCE_SYSMODULE_PGF); throw std::runtime_error(tr("System font unavailable","Police système indisponible")); }
  uiFont_=vita2d_load_font_file("app0:/assets/fonts/NotoSansSC-Regular.otf");
  logo_=vita2d_load_PNG_file("app0:/assets/branding/library-logo.png");
  if(logo_) { logo_->gxm_rtgt=nullptr; logo_->depth_UID=0; vita2d_texture_set_filters(logo_,SCE_GXM_TEXTURE_FILTER_LINEAR,SCE_GXM_TEXTURE_FILTER_LINEAR); }
  mascots_=vita2d_load_PNG_file("app0:/assets/branding/mascot-poses.png");
  if(mascots_) { mascots_->gxm_rtgt=nullptr; mascots_->depth_UID=0; vita2d_texture_set_filters(mascots_,SCE_GXM_TEXTURE_FILTER_LINEAR,SCE_GXM_TEXTURE_FILTER_LINEAR); }
}
Renderer::~Renderer() {
  vita2d_wait_rendering_done();
  clearImages();
  if(logo_)vita2d_free_texture(logo_);
  if(mascots_)vita2d_free_texture(mascots_);
  if(readingFont_)vita2d_free_font(readingFont_);
  if(uiFont_)vita2d_free_font(uiFont_);
  if(source_)vita2d_free_texture(source_);
  if(destination_)vita2d_free_texture(destination_);
  if(readerScene_)vita2d_free_texture(readerScene_);
  vita2d_free_pgf(font_); vita2d_fini(); sceSysmoduleUnloadModule(SCE_SYSMODULE_PGF);
}
void Renderer::prepareLayout() { vita2d_wait_rendering_done(); } // Measurements may populate the shared glyph atlas.
void Renderer::selectFont(int family) {
  if(family==fontFamily_)return;
  if(family<0||family>3)throw std::runtime_error(tr("Unknown font","Police inconnue"));
  vita2d_wait_rendering_done();
  const char* paths[]={"","app0:/assets/fonts/DejaVuSerif.ttf","app0:/assets/fonts/DejaVuSans.ttf","app0:/assets/fonts/DejaVuSansMono.ttf"};
  auto* next=family?vita2d_load_font_file(paths[family]):nullptr;
  if(family&&!next)throw std::runtime_error(tr("Cannot load font","Impossible de charger la police"));
  if(readingFont_)vita2d_free_font(readingFont_);
  readingFont_=next; fontFamily_=family;
  clearWidths(); readerSceneValid_=false; nextSceneValid_=false;
}
unsigned Renderer::uiSize(float scale) const {
  return unsigned(std::max(1,int(23*scale)));
}
int Renderer::rawWidth(const std::string& s,float scale) const {
  if(s.empty())return 0;
  if(s.size()<2)return rawWidthUncached(s,scale);
  auto& cache=widths_[scale].raw;
  const auto found=cache.find(s);
  if(found!=cache.end())return found->second;
  const int width=rawWidthUncached(s,scale);
  // Guards against unbounded growth while paginating very large chapters.
  if(cache.size()>=6000)cache.clear();
  cache.emplace(s,width);
  return width;
}
int Renderer::rawWidthUncached(const std::string& s,float scale) const {
  if(readingFont_) {
    if(!uiFont_||!hasCjk(s))return vita2d_font_text_width(readingFont_,glyphSize(scale),s.c_str());
    int total=0;
    forEachScript(s,[&](bool cjk,const std::string& run) {
      total+=cjk?vita2d_font_text_width(uiFont_,glyphSize(scale),run.c_str())
                :vita2d_font_text_width(readingFont_,glyphSize(scale),run.c_str());
    });
    return total;
  }
  if(uiFont_)return vita2d_font_text_width(uiFont_,uiSize(scale),s.c_str());
  return vita2d_pgf_text_width(font_,scale,s.c_str());
}
int Renderer::fontHeight(float scale) const {
  if(readingFont_)return vita2d_font_text_height(readingFont_,unsigned(std::max(1,int(24*scale))),"Agéœ");
  if(uiFont_)return vita2d_font_text_height(uiFont_,uiSize(scale),"Agéœ中");
  return vita2d_pgf_text_height(font_,scale,"Agéœ");
}
void Renderer::clearImages() {
  for(auto& pair:images_)if(pair.second.texture)vita2d_free_texture(pair.second.texture);
  images_.clear();
}
void Renderer::prepareImages(std::initializer_list<const Page*> pages) {
  vita2d_wait_rendering_done(); std::set<std::string> wanted;
  for(auto* page:pages)if(page)for(const auto& item:page->images)wanted.insert(item.image->key);
  for(auto it=images_.begin();it!=images_.end();) {
    if(!wanted.count(it->first)) { if(it->second.texture)vita2d_free_texture(it->second.texture); it=images_.erase(it); } else ++it;
  }
  std::size_t used=0; for(const auto& pair:images_)used+=pair.second.bytes;
  for(auto* page:pages)if(page)for(const auto& item:page->images) {
    const auto& data=*item.image; if(images_.count(data.key))continue;
    ImageTexture loaded; const auto bytes=std::size_t(data.width)*data.height*4;
    if(used+bytes<=24*1024*1024) {
      if(data.rgba&&data.bytes.size()==bytes) {
        loaded.texture=vita2d_create_empty_texture(data.width,data.height);
        if(loaded.texture) {
          auto* dest=static_cast<unsigned char*>(vita2d_texture_get_datap(loaded.texture));
          const auto stride=vita2d_texture_get_stride(loaded.texture);
          for(int y=0;y<data.height;++y)std::memcpy(dest+y*stride,data.bytes.data()+std::size_t(y)*data.width*4,data.width*4);
        }
      } else if(data.png) {
        png_image image{}; image.version=PNG_IMAGE_VERSION;
        if(png_image_begin_read_from_memory(&image,data.bytes.data(),data.bytes.size())) {
          if(image.width==unsigned(data.width)&&image.height==unsigned(data.height)) {
            image.format=PNG_FORMAT_RGBA; std::vector<unsigned char> rgba(bytes);
            if(png_image_finish_read(&image,nullptr,rgba.data(),0,nullptr)) {
              loaded.texture=vita2d_create_empty_texture(data.width,data.height);
              if(loaded.texture) {
                auto* dest=static_cast<unsigned char*>(vita2d_texture_get_datap(loaded.texture));
                const auto stride=vita2d_texture_get_stride(loaded.texture);
                for(int y=0;y<data.height;++y)std::memcpy(dest+y*stride,rgba.data()+std::size_t(y)*data.width*4,data.width*4);
              }
            }
          }
          png_image_free(&image);
        }
      } else loaded.texture=vita2d_load_JPEG_buffer(data.bytes.data(),data.bytes.size());
      if(loaded.texture) {
        // Raster images own no render target/depth buffer. Some vita2d versions
        // leave these optional fields uninitialized on ordinary textures.
        loaded.texture->gxm_rtgt=nullptr; loaded.texture->depth_UID=0;
        loaded.bytes=bytes; used+=bytes;
        vita2d_texture_set_filters(loaded.texture,SCE_GXM_TEXTURE_FILTER_LINEAR,SCE_GXM_TEXTURE_FILTER_LINEAR);
      }
    }
    images_.emplace(data.key,loaded);
  }
}
Presentation Renderer::readingPresentation(const ReadingSettings& settings,bool pdf) const {
  return presentation(settings,[&](float scale){return fontHeight(scale);},pdf);
}
void Renderer::configure(const Presentation& p) {
  clearImages();
  auto paper=pageDecoration(p);
  auto ribbon=bookmarkRibbon(p.paper[p.pageCount-1]);
  presentation_=p; paper_=std::move(paper); ribbon_=std::move(ribbon);
  readerSceneValid_=false; nextSceneValid_=false;
}
void Renderer::paint(const std::vector<PaintRect>& rectangles) {
  for(const auto& rect:rectangles)vita2d_draw_rectangle(rect.bounds.x,rect.bounds.y,rect.bounds.width,rect.bounds.height,rect.color);
}
int Renderer::measure(const std::string& s,float scale) const {
  if(s.empty())return 0;
  auto& cache=widths_[scale].advance;
  const auto found=cache.find(s);
  if(found!=cache.end())return found->second;
  const int width=textAdvance(s,scale,[&](const std::string& piece,float size){return rawWidth(piece,size);},[](int,const std::string&){});
  if(cache.size()>=6000)cache.clear();
  cache.emplace(s,width);
  return width;
}
void Renderer::text(int x,int y,const std::string& s,float scale,unsigned color) {
  textAdvance(s,scale,[&](const std::string& piece,float size){return rawWidth(piece,size);},[&](int offset,const std::string& piece){
    const unsigned size=glyphSize(scale);
    if(readingFont_) {
      if(!uiFont_||!hasCjk(piece)) { vita2d_font_draw_text(readingFont_,x+offset,y,color,size,piece.c_str()); return; }
      int advance=0;
      forEachScript(piece,[&](bool cjk,const std::string& run) {
        if(cjk) { vita2d_font_draw_text(uiFont_,x+offset+advance,y,color,size,run.c_str()); advance+=vita2d_font_text_width(uiFont_,size,run.c_str()); }
        else { vita2d_font_draw_text(readingFont_,x+offset+advance,y,color,size,run.c_str()); advance+=vita2d_font_text_width(readingFont_,size,run.c_str()); }
      });
      return;
    }
    if(uiFont_)vita2d_font_draw_text(uiFont_,x+offset,y,color,uiSize(scale),piece.c_str());
    else vita2d_pgf_draw_text(font_,x+offset,y,color,scale,piece.c_str());
  });
}
std::string Renderer::fit(const std::string& s,int width,float scale) const {
  if(measure(s,scale)<=width)return s; std::string out=s;
  while(!out.empty()&&measure(out+"...",scale)>width) { auto i=out.size()-1; while(i>0&&(static_cast<unsigned char>(out[i])&0xc0)==0x80)--i; out.resize(i); } return out+"...";
}
void Renderer::projection(Orientation orientation) {
  std::memcpy(_vita2d_ortho_matrix,landscapeProjection_,sizeof(landscapeProjection_));
  if(orientation==Orientation::Horizontal)return;
  const float sign=orientation==Orientation::VerticalRight?1.0f:-1.0f;
  _vita2d_ortho_matrix[0]=0; _vita2d_ortho_matrix[5]=0;
  _vita2d_ortho_matrix[4]=-sign*2/960; _vita2d_ortho_matrix[1]=-sign*2/544;
  _vita2d_ortho_matrix[12]=sign; _vita2d_ortho_matrix[13]=sign;
}
void Renderer::drawScene(vita2d_texture* texture,float offset,unsigned color) {
  if(presentation_.orientation==Orientation::VerticalRight)
    vita2d_draw_texture_tint_scale_rotate_hotspot(texture,offset,960,1,1,-1.5707963268f,0,0,color);
  else if(presentation_.orientation==Orientation::VerticalLeft)
    vita2d_draw_texture_tint_scale_rotate_hotspot(texture,544+offset,0,1,1,1.5707963268f,0,0,color);
  else vita2d_draw_texture_tint(texture,offset,0,color);
}
// Draws the 960x544 scene squeezed along the screen's horizontal axis and centred,
// which is what the book-flip animation needs on every orientation.
void Renderer::drawSceneFolded(vita2d_texture* texture,float scaleX,unsigned color) {
  const float s=std::clamp(scaleX,0.0f,1.0f);
  if(presentation_.orientation==Orientation::VerticalRight)
    vita2d_draw_texture_tint_scale_rotate_hotspot(texture,0,960-(960-960*s)/2,s,1,-1.5707963268f,0,0,color);
  else if(presentation_.orientation==Orientation::VerticalLeft)
    vita2d_draw_texture_tint_scale_rotate_hotspot(texture,544,(960-960*s)/2,s,1,1.5707963268f,0,0,color);
  else vita2d_draw_texture_tint_scale_rotate_hotspot(texture,(960-960*s)/2,0,s,1,0,0,0,color);
}
void Renderer::drawFlip(float progress,int direction) {
  (void)direction;
  if(!source_||!destination_)return;
  // The outgoing sheet folds towards the fold line during the first half of the turn,
  // then the incoming sheet unfolds from it, so a sheet always faces the reader.
  const float p=std::clamp(progress,0.0f,1.0f);
  const float half=p<0.5f?p:1-p;
  const float folded=std::sqrt(std::max(0.0f,1.0f-4*half*half));
  const bool outgoing=p<0.5f;
  vita2d_draw_rectangle(0,0,960,544,presentation_.theme.background);
  const int shade=std::max(140,255-int(52*(outgoing?half*2:(1-half*2))));
  drawSceneFolded(outgoing?source_:destination_,std::max(0.02f,folded),RGBA8(shade,shade,shade,255));
  // Soft fold shading hugging both edges of the narrowed sheet.
  const float extent=480.0f*std::max(0.02f,folded);
  const float strength=(1-half*2)*170;
  const bool horizontal=presentation_.orientation==Orientation::Horizontal;
  for(int i=0;i<3;++i) {
    const int alpha=int(strength*(1-0.3f*float(i)));
    if(alpha<=0)continue;
    const float spread=float(i)*3.0f;
    const unsigned ink=RGBA8(12,9,6,alpha);
    if(horizontal) {
      vita2d_draw_rectangle(480-extent-spread,0,3,544,ink);
      vita2d_draw_rectangle(480+extent+spread,0,3,544,ink);
    } else {
      vita2d_draw_rectangle(0,480-extent-spread,544,3,ink);
      vita2d_draw_rectangle(0,480+extent+spread,544,3,ink);
    }
  }
}
void Renderer::clip(const Rect& area) {
  // vita2d's stencil reset is fixed at 960x544. Clear the entire logical
  // viewport first so portrait clipping cannot retain stale lower-page pixels.
  vita2d_disable_clipping();
  sceGxmSetFrontStencilFunc(vita2d_get_context(),SCE_GXM_STENCIL_FUNC_NEVER,
    SCE_GXM_STENCIL_OP_ZERO,SCE_GXM_STENCIL_OP_ZERO,SCE_GXM_STENCIL_OP_ZERO,0xFF,0xFF);
  vita2d_draw_rectangle(0,0,presentation_.width,presentation_.height,0);
  vita2d_set_clip_rectangle(area.x,area.y,area.x+area.width,area.y+area.height);
  vita2d_enable_clipping();
}
void Renderer::begin(bool reading) {
  reading_=reading; projection(reading?presentation_.orientation:Orientation::Horizontal);
  vita2d_set_clear_color(reading?presentation_.theme.background:RGBA8(15,20,25,255));
  vita2d_start_drawing(); vita2d_clear_screen();
}
void Renderer::finish() { vita2d_end_drawing(); vita2d_swap_buffers(); }
void Renderer::library(const std::vector<Book>& books,std::size_t selected,double nowMs) {
  libraryTime_=nowMs;
  vita2d_draw_rectangle(0,0,960,544,RGBA8(248,243,230,255));
  // Sample only the mascot area of the existing logo, leaving the wordmark out.
  if(mascots_) {
    const float cell=vita2d_texture_get_width(mascots_)/3.0f,height=vita2d_texture_get_height(mascots_);
    const float t=float(nowMs/1000);
    for(int pose=0;pose<3;++pose) {
      const float x=90+pose*255+std::sin(t*0.16f+pose*2)*44;
      const float y=95+std::sin(t*0.24f+pose)*19+pose*16;
      vita2d_draw_texture_tint_part_scale(mascots_,x,y,pose*cell,0,cell,height,290/cell,290/height,RGBA8(255,255,255,40));
    }
  } else if(logo_) {
    const float w=vita2d_texture_get_width(logo_),h=vita2d_texture_get_height(logo_);
    vita2d_draw_texture_tint_part_scale(logo_,350,92,w*0.30f,h*0.19f,w*0.47f,h*0.43f,
      480.0f/(w*0.47f),410.0f/(h*0.43f),RGBA8(255,255,255,55));
  }
  if(logo_)vita2d_draw_texture_scale(logo_,30,-18,120.0f/vita2d_texture_get_width(logo_),120.0f/vita2d_texture_get_height(logo_));
  text(164,68,tr("Library · ","Bibliothèque · ")+std::to_string(books.size())+tr(" books"," livres"),0.85f,RGBA8(105,91,74,255));
  for(int row=0;row<2;++row) {
    const int y=260+row*208;
    vita2d_draw_rectangle(28,y+14,904,14,RGBA8(0,0,0,90));
    vita2d_draw_rectangle(28,y,904,18,RGBA8(102,67,43,255));
    vita2d_draw_rectangle(28,y,904,2,RGBA8(157,111,71,255));
    for(int line=0;line<5;++line)vita2d_draw_rectangle(32,y+4+line*2,896,1,RGBA8(43,28,18,25));
  }
  if(books.empty()) { text(42,210,tr("Add EPUB or PDF files to:","Ajoutez vos fichiers EPUB ou PDF dans :"),1.2f,RGBA8(54,44,36,255)); text(42,252,fit(libraryDirectory_,865,1.0f),1.0f,RGBA8(54,44,36,255)); }
  const unsigned colors[]={RGBA8(77,109,103,255u),RGBA8(139,72,59,255u),RGBA8(119,97,142,255u),RGBA8(154,121,61,255u),RGBA8(61,86,121,255u),RGBA8(114,91,76,255u)};
  auto first=(selected/20)*20;
  for(std::size_t i=first;i<books.size()&&i<first+20;++i) {
    const int slot=int(i-first),row=slot/10,x=48+(slot%10)*87,h=148+int((i*17)%35),bottom=260+row*208,y=bottom-h;
    const bool active=i==selected; unsigned seed=2166136261u; for(unsigned char ch:books[i].title)seed=(seed^ch)*16777619u;
    vita2d_draw_rectangle(x+5,y+4,77,h,RGBA8(0,0,0,100));
    if(active)vita2d_draw_rectangle(x-3,y-3,80,h+5,RGBA8(237,207,133,255));
    vita2d_draw_rectangle(x,y,74,h,colors[seed%6]);
    vita2d_draw_rectangle(x+2,y,3,h,RGBA8(255,244,219,36));
    vita2d_draw_rectangle(x+69,y,5,h,RGBA8(0,0,0,38));
    vita2d_draw_rectangle(x+8,y+13,56,1,RGBA8(239,218,173,160));
    std::string remaining=books[i].title;
    for(int line=0;line<5&&!remaining.empty();++line) {
      std::size_t end=remaining.size();
      while(end>0&&measure(remaining.substr(0,end),0.72f)>56) { --end; while(end>0&&(static_cast<unsigned char>(remaining[end])&0xc0)==0x80)--end; }
      if(!end)break; auto split=remaining.rfind(' ',end); if(split!=std::string::npos&&split>0)end=split;
      const auto label=remaining.substr(0,end); text(x+9,y+38+line*18,label,0.72f,RGBA8(249,239,216,255));
      remaining.erase(0,end); while(!remaining.empty()&&remaining.front()==' ')remaining.erase(0,1);
    }
    vita2d_draw_rectangle(x+8,bottom-27,56,1,RGBA8(239,218,173,150));
    text(x+10,bottom-9,books[i].position.resumePinned?tr("Marked","Signet"):books[i].format==Book::Format::Pdf?"PDF":"EPUB",0.65f,RGBA8(242,224,186,255));
  }
  text(42,494,fit(tr("Folder: ","Dossier : ")+libraryDirectory_,875,0.6f),0.6f,RGBA8(105,91,74,255));
  text(42,524,tr("O Open · Tap to select · Triangle Options","O Ouvrir · Toucher pour sélectionner · Triangle Options"),0.8f,RGBA8(105,91,74,255));
}
void Renderer::menuPanel(const std::string& title,const std::string& subtitle,const std::vector<std::string>& choices,int selected) {
  const auto ink=RGBA8(54,44,36,255),muted=RGBA8(105,91,74,255);
  vita2d_draw_rectangle(0,0,960,544,RGBA8(0,0,0,110));
  vita2d_draw_rectangle(80,58,800,430,RGBA8(248,243,230,255));
  text(104,102,title,1.2f,ink); text(104,134,fit(subtitle,752,0.8f),0.8f,muted);
  const int first=(selected/8)*8;
  for(int i=first;i<int(choices.size())&&i<first+8;++i) {
    const int y=150+(i-first)*32;
    if(i==selected)vita2d_draw_rectangle(96,y,768,30,RGBA8(228,211,177,255));
    text(110,y+22,fit(choices[i],730,0.85f),0.85f,ink);
  }
  text(104,454,tr("O Select · X Back · Triangle Close · L/R Browse","O Choisir · X Retour · Triangle Fermer · L/R Parcourir"),0.75f,muted);
  text(104,477,std::to_string(selected+1)+" / "+std::to_string(choices.size()),0.65f,muted);
}
void Renderer::drawPage(const Page& page,int index,Position position,std::size_t count,std::size_t chapters) {
  const auto area=presentation_.content[index];
  // Each page clips to its own rectangle; glyph bearings cannot enter the gutter.
  clip(area);
  for(const auto& line:page.lines)readingLine(line,area.width,
    [&](const std::string& s,float scale){return measure(s,scale);},
    [&](int x,const std::string& s){text(area.x+x,area.y+line.y,s,line.scale,presentation_.theme.text);});
  for(const auto& image:page.images) {
    const auto it=images_.find(image.image->key);
    if(it!=images_.end()&&it->second.texture) {
      if(image.image->rgba) {
        if(index==0)pdfView_.geometry(area.width,area.height,image.image->width,image.image->height);
        auto view=pdfView_; view.geometry(area.width,area.height,image.image->width,image.image->height);
        vita2d_draw_texture_scale(it->second.texture,area.x+view.x(),area.y+view.y(),view.scale(),view.scale());
      } else vita2d_draw_texture_scale(it->second.texture,area.x+(area.width-image.width)/2,area.y+image.y,float(image.width)/image.image->width,float(image.height)/image.image->height);
    }
    else text(area.x,area.y+image.y+24,tr("Image unavailable","Illustration indisponible"),0.8f,presentation_.theme.secondary);
  }
  vita2d_disable_clipping();
  std::string label=std::to_string(position.page+1)+" / "+std::to_string(count);
  if(!page.images.empty()&&page.images.front().image->rgba)label=std::to_string(position.chapter+1)+" / "+std::to_string(chapters);
  else if(presentation_.pageCount==2)label=std::to_string(position.chapter+1)+" · "+label;
  else label=tr("Chapter ","Chapitre ")+std::to_string(position.chapter+1)+" / "+std::to_string(chapters)+"   ·   "+label;
  const auto paper=presentation_.paper[index];
  const int width=measure(label,0.8f);
  const int x=presentation_.pageCount==2?(index==0?area.x:area.x+area.width-width):(presentation_.width-width)/2;
  const bool pdf=!page.images.empty()&&page.images.front().image->rgba;
  text(x,pdf?presentation_.height-54:presentation_.theme.physical?paper.y+paper.height-24:presentation_.height-34,label,0.8f,presentation_.theme.secondary);
}
bool Renderer::captureOpening(const std::vector<Book>& books,std::size_t selected,Session& session,const Session::VisiblePage& second) {
  vita2d_wait_rendering_done(); if(!ensureSurfaces())return false;
  nextSceneValid_=false;
  openingTitle_=books[selected].title;
  unsigned seed=2166136261u; for(unsigned char c:openingTitle_)seed=(seed^c)*16777619u;
  const unsigned palette[]={RGBA8(77,109,103,255u),RGBA8(139,72,59,255u),RGBA8(119,97,142,255u),RGBA8(154,121,61,255u),RGBA8(61,86,121,255u),RGBA8(114,91,76,255u)};
  openingCover_=palette[seed%6];
  projection(Orientation::Horizontal);
  vita2d_start_drawing_advanced(source_,0); vita2d_set_clear_color(RGBA8(24,21,21,255)); vita2d_clear_screen();
  library(books,selected,libraryTime_); vita2d_end_drawing(); vita2d_wait_rendering_done();
  capture(destination_,books[selected],session,second); return true;
}
void Renderer::opening(float progress,std::size_t selected) {
  const float t=std::clamp(progress,0.0f,1.0f);
  drawScene(source_);
  const int slot=int(selected%20),row=slot/10;
  float sx=48+(slot%10)*87,sh=148+int((selected*17)%35),sy=260+row*208-sh,sw=74;
  if(presentation_.orientation==Orientation::VerticalRight) { const float oldX=sx; sx=sy; sy=960-oldX-sw; std::swap(sw,sh); }
  else if(presentation_.orientation==Orientation::VerticalLeft) { const float oldX=sx; sx=544-sy-sh; sy=oldX; std::swap(sw,sh); }
  const float lift=smoothStep(std::min(1.0f,t/0.4f)),unfold=smoothStep(std::max(0.0f,(t-0.25f)/0.75f));
  const auto left=presentation_.paper[0],right=presentation_.paper[presentation_.pageCount-1];
  const float width=right.x+right.width-left.x,height=left.height;
  const float x=sx+(left.x-sx)*lift,y=sy+(left.y-sy)*lift,w=sw+(width-sw)*lift,h=sh+(height-sh)*lift;
  vita2d_draw_rectangle(0,0,presentation_.width,presentation_.height,RGBA8(0,0,0,int(170*unfold)));
  vita2d_draw_rectangle(x+7,y+10,w,h,RGBA8(0,0,0,int(90*(1-t))));
  clip({int(x),int(y),int(w),int(h)});
  drawScene(destination_); vita2d_disable_clipping();
  const float cover=w*(1-unfold);
  vita2d_draw_rectangle(x,y,cover,h,openingCover_);
  vita2d_draw_rectangle(x+3,y,2,h,RGBA8(224,208,164,int(120*(1-unfold))));
  if(cover>55)text(int(x+12),int(y+45),fit(openingTitle_,int(cover)-24,0.85f),0.85f,RGBA8(245,229,197,255));
  if(cover>1)vita2d_draw_rectangle(x+cover,y,6,h,RGBA8(0,0,0,int(80*(1-unfold))));
  if(t>0.75f)drawScene(destination_,0,RGBA8(255,255,255,int(255*smoothStep((t-0.75f)/0.25f))));
}
bool Renderer::ensureReaderScene() {
  if(readerScene_)return true;
  if(readerSceneFailed_)return false;
  vita2d_wait_rendering_done();
  readerScene_=vita2d_create_empty_texture_rendertarget(960,544,SCE_GXM_TEXTURE_FORMAT_A8B8G8R8);
  if(!readerScene_) { readerSceneFailed_=true; return false; }
  return true;
}
Renderer::ReaderSceneKey Renderer::sceneKey(const Book& book,const Page& page,Position position,std::size_t count,
                                            std::size_t chapters,const Session::VisiblePage& second) const {
  (void)book; (void)page;
  ReaderSceneKey key;
  key.chapter=position.chapter; key.page=position.page;
  key.secondChapter=second.page?second.position.chapter:0;
  key.secondPage=second.page?second.position.page:0;
  key.pageCount=presentation_.pageCount; key.count=count; key.chapters=chapters;
  key.width=presentation_.width; key.height=presentation_.height; key.family=fontFamily_;
  return key;
}
void Renderer::prepareReaderScene(const Book& book,const Page& page,Position position,std::size_t count,
                                  std::size_t chapters,const Session::VisiblePage& second) {
  // A zoomed or moving PDF repaints its viewport every frame, so it stays on the
  // direct path instead of paying for a rebuild it would invalidate immediately.
  if(book.format==Book::Format::Pdf&&(pdfView_.zoomed()||pdfView_.moving())) { readerSceneValid_=false; return; }
  const auto key=sceneKey(book,page,position,count,chapters,second);
  if(readerSceneValid_&&key==readerSceneKey_)return;
  if(!ensureReaderScene()) { readerSceneValid_=false; return; }
  vita2d_wait_rendering_done();
  vita2d_set_clear_color(presentation_.theme.background);
  projection(presentation_.orientation);
  vita2d_start_drawing_advanced(readerScene_,0); vita2d_clear_screen();
  drawReaderScene(book,page,position,count,chapters,second,-1);
  vita2d_end_drawing(); vita2d_wait_rendering_done();
  readerSceneKey_=key; readerSceneValid_=true;
}
void Renderer::reader(const Book& book,const Page& page,Position p,std::size_t count,std::size_t chapters,const Session::VisiblePage& second,float ribbon) {
  // One textured quad per frame instead of one quad per glyph.
  if(readerSceneValid_&&readerScene_) { drawScene(readerScene_); drawRibbon(ribbon); return; }
  drawReaderScene(book,page,p,count,chapters,second,ribbon);
}
void Renderer::drawReaderScene(const Book& book,const Page& page,Position p,std::size_t count,std::size_t chapters,const Session::VisiblePage& second,float ribbon) {
  paint(paper_);
  for(int i=0;i<presentation_.pageCount&&book.format!=Book::Format::Pdf;++i) {
    const auto paper=presentation_.paper[i];
    const auto area=presentation_.content[i];
    const auto title=fit(book.title,area.width-32,0.78f);
    text(paper.x+(paper.width-measure(title,0.78f))/2,presentation_.theme.physical?paper.y+33:35,title,0.78f,presentation_.theme.secondary);
  }
  drawPage(page,0,p,count,chapters);
  if(presentation_.pageCount==2&&second.page)drawPage(*second.page,1,second.position,second.count,chapters);
  drawRibbon(ribbon);
  if(book.format==Book::Format::Pdf&&!capturing_) {
    const int w=std::min(480,presentation_.width-16),left=(presentation_.width-w)/2,y=presentation_.height-44;
    const char* labels[]={tr("Prev","Préc."),"-",tr("Fit","Page"),"+",tr("Next","Suiv.")};
    for(int i=0;i<5;++i) {
      vita2d_draw_rectangle(left+i*w/5+2,y,w/5-4,40,presentation_.theme.paper);
      const int tw=measure(labels[i],0.8f);
      text(left+i*w/5+(w/5-tw)/2,y+27,labels[i],0.8f,presentation_.theme.text);
    }
  }
}
void Renderer::panPdf(int direction) { panPdfPixels(0,direction*64.0f); }
void Renderer::zoomPdf(float factor,float x,float y,bool doubleTap) {
  const auto area=presentation_.content[presentation_.pageCount==2&&x>=presentation_.paper[1].x?1:0];
  if(doubleTap)pdfView_.doubleTap(x-area.x,y-area.y);
  else pdfView_.zoomAt(factor,x-area.x,y-area.y);
}
void Renderer::drawRibbon(float amount) {
  if(!presentation_.theme.physical||amount<0)return;
  const auto sheet=presentation_.paper[presentation_.pageCount-1];
  const int top=sheet.y-3,offset=-int((1-std::clamp(amount,0.0f,1.0f))*45);
  for(const auto& paint:ribbon_) {
    auto r=paint.bounds;
    r.y+=offset;
    if(r.y+r.height<=top)continue;
    if(r.y<top) { r.height-=top-r.y; r.y=top; }
    vita2d_draw_rectangle(r.x,r.y,r.width,r.height,paint.color);
  }
}
bool Renderer::saveScreenshot(const Book& book,Session& session,const Session::VisiblePage& second,const std::string& directory) {
  vita2d_wait_rendering_done();
  if(!ensureSurfaces()) { storageFailure=tr("Screenshot: graphics memory unavailable","capture : mémoire graphique indisponible"); return false; }
  vita2d_set_clear_color(presentation_.theme.background);
  projection(presentation_.orientation);
  vita2d_start_drawing_advanced(source_,0); vita2d_clear_screen();
  drawReaderScene(book,session.page(),session.position,session.pageCount(),session.chapterCount(),second,1);
  vita2d_end_drawing(); vita2d_wait_rendering_done();
  png_image image{}; image.version=PNG_IMAGE_VERSION; image.width=presentation_.width; image.height=presentation_.height; image.format=PNG_FORMAT_RGBA;
  const void* pixels=vita2d_texture_get_datap(source_);
  int stride=vita2d_texture_get_stride(source_);
  std::vector<unsigned char> upright;
  if(presentation_.orientation!=Orientation::Horizontal) {
    upright.resize(544*960*4);
    const auto* source=static_cast<const unsigned char*>(pixels);
    for(int y=0;y<960;++y)for(int x=0;x<544;++x) {
      const int sx=presentation_.orientation==Orientation::VerticalRight?959-y:y;
      const int sy=presentation_.orientation==Orientation::VerticalRight?x:543-x;
      std::memcpy(upright.data()+(y*544+x)*4,source+sy*stride+sx*4,4);
    }
    pixels=upright.data(); stride=544*4;
  }
  png_alloc_size_t size=0;
  if(!png_image_write_to_memory(&image,nullptr,&size,0,pixels,stride,nullptr)) {
    storageFailure="PNG : "+std::string(image.message); png_image_free(&image); return false;
  }
  std::string encoded(size,'\0');
  if(!png_image_write_to_memory(&image,encoded.data(),&size,0,pixels,stride,nullptr)) {
    storageFailure="PNG : "+std::string(image.message); png_image_free(&image); return false;
  }
  png_image_free(&image); encoded.resize(size);
  std::uint64_t hash=14695981039346656037ULL;
  for(unsigned char c:book.path) { hash^=c; hash*=1099511628211ULL; }
  std::ostringstream name; name<<directory<<'/'<<std::hex<<hash<<std::dec<<"-ch"<<session.position.chapter+1
    <<"-p"<<session.position.page+1<<'-'<<std::time(nullptr);
  std::string path;
  for(unsigned counter=0;;++counter) {
    path=name.str()+"-"+std::to_string(counter)+".png";
    SceIoStat stat{}; if(sceIoGetstat(path.c_str(),&stat)<0)break;
    if(counter>=9999) { storageFailure=tr("Screenshot: too many files for this page","capture : trop de fichiers pour cette page"); return false; }
  }
  const auto temporary=path+".tmp";
  if(!writeFile(temporary,encoded)) { sceIoRemove(temporary.c_str()); return false; }
  if(!replaceFile(temporary,path)) { sceIoRemove(temporary.c_str()); return false; }
  return true;
}
void Renderer::boundaryFeedback(int direction,float amount) {
  if(!presentation_.theme.physical||amount<=0)return;
  const auto r=presentation_.paper[direction>0?presentation_.pageCount-1:0];
  vita2d_draw_rectangle(direction>0?r.x+r.width-3:r.x,r.y+5,2,r.height-10,RGBA8(255,240,202,int(amount*110)));
}
bool Renderer::ensureSurfaces() {
  if(source_&&destination_)return true;
  if(surfacesFailed_)return false;
  source_=vita2d_create_empty_texture_rendertarget(960,544,SCE_GXM_TEXTURE_FORMAT_A8B8G8R8);
  destination_=vita2d_create_empty_texture_rendertarget(960,544,SCE_GXM_TEXTURE_FORMAT_A8B8G8R8);
  if(!source_||!destination_) {
    if(source_)vita2d_free_texture(source_);
    if(destination_)vita2d_free_texture(destination_);
    source_=destination_=nullptr;
    surfacesFailed_=true; return false;
  }
  return true;
}
void Renderer::capture(vita2d_texture* target,const Book& book,Session& session,const Session::VisiblePage& second) {
  // The outgoing page of a turn is the page already on screen, so its cached scene is
  // reusable as-is. Reusing it removes a full repaint from the start of every turn.
  const auto want=sceneKey(book,session.page(),session.position,session.pageCount(),session.chapterCount(),second);
  if(target==source_&&readerSceneValid_&&readerScene_&&book.format!=Book::Format::Pdf&&want==readerSceneKey_) {
    vita2d_set_clear_color(presentation_.theme.background);
    projection(presentation_.orientation);
    vita2d_start_drawing_advanced(target,0); vita2d_clear_screen();
    drawScene(readerScene_);
    vita2d_end_drawing(); vita2d_wait_rendering_done();
    return;
  }
  vita2d_set_clear_color(presentation_.theme.background);
  projection(presentation_.orientation);
  vita2d_start_drawing_advanced(target,0); vita2d_clear_screen();
  capturing_=true;
  drawReaderScene(book,session.page(),session.position,session.pageCount(),session.chapterCount(),second,-1);
  capturing_=false;
  vita2d_end_drawing(); vita2d_wait_rendering_done();
}
bool Renderer::prepareNextScene(const Book& book,const Page& page,Position position,std::size_t count,
                                std::size_t chapters,const Session::VisiblePage& second) {
  if(book.format==Book::Format::Pdf) { nextSceneValid_=false; return false; }
  if(!ensureSurfaces()) { nextSceneValid_=false; return false; }
  const auto key=sceneKey(book,page,position,count,chapters,second);
  if(nextSceneValid_&&key==nextSceneKey_)return true;
  nextSceneValid_=false;
  vita2d_set_clear_color(presentation_.theme.background);
  projection(presentation_.orientation);
  vita2d_start_drawing_advanced(destination_,0); vita2d_clear_screen();
  capturing_=true;
  drawReaderScene(book,page,position,count,chapters,second,-1);
  capturing_=false;
  vita2d_end_drawing(); vita2d_wait_rendering_done();
  nextSceneKey_=key; nextSceneValid_=true;
  return true;
}
bool Renderer::nextSceneReady(const Book& book,Session& next,const Session::VisiblePage& nextSecond) const {
  if(!nextSceneValid_||book.format==Book::Format::Pdf)return false;
  return sceneKey(book,next.page(),next.position,next.pageCount(),next.chapterCount(),nextSecond)==nextSceneKey_;
}
bool Renderer::captureTurn(const Book& book,Session& current,const Session::VisiblePage& currentSecond,Session& next,const Session::VisiblePage& nextSecond) {
  vita2d_wait_rendering_done();
  if(!ensureSurfaces())return false;
  const bool ready=nextSceneReady(book,next,nextSecond);
  capture(source_,book,current,currentSecond);
  const auto view=pdfView_; pdfView_.resetPan();
  // A prepared target surface already holds the incoming page, so the tap does not
  // pay for a second full page rasterisation before the animation can start.
  if(!ready) capture(destination_,book,next,nextSecond);
  pdfView_=view; nextSceneValid_=false; return true;
}
void Renderer::transition(const PageTransition& motion) {
  if(!source_||!destination_)return;
  const float progress=motion.progress(); const int direction=motion.direction();
  if(motion.kind()==TransitionKind::Slide) {
    drawScene(source_,-direction*progress*presentation_.width);
    drawScene(destination_,direction*(1-progress)*presentation_.width); return;
  }
  if(motion.kind()!=TransitionKind::Curl) { drawFlip(progress,direction); return; }
  const float p=motion.state()==TurnState::Dragging?std::max(0.012f,progress):progress;
  drawScene(destination_);
  if(presentation_.pageCount==2&&p<0.5f) {
    const auto stationary=presentation_.paper[direction>0?0:1];
    vita2d_draw_texture_part(source_,stationary.x,stationary.y,stationary.x,stationary.y,stationary.width,stationary.height);
  }
  const auto geometry=curlGeometry(presentation_,direction,p,motion.corner());
  for(int i=0;i<interaction::shadowBands;++i) {
    const auto r=geometry.shadows[i]; const float weight=1-std::abs(i-3.5f)/4;
    vita2d_draw_rectangle(r.x,r.y,r.width,r.height,RGBA8(39,28,16,int(255*geometry.shadowStrength*weight)));
  }
  for(const auto& band:geometry.bands) {
    const unsigned shade=static_cast<unsigned>(band.shade*255);
    if(band.backside&&presentation_.pageCount==1) {
      auto* vertices=static_cast<vita2d_color_vertex*>(vita2d_pool_memalign(4*sizeof(vita2d_color_vertex),16));
      if(!vertices)continue;
      const auto paper=presentation_.theme.paper;
      const auto tint=RGBA8(int((paper&255)*band.shade),int(((paper>>8)&255)*band.shade),int(((paper>>16)&255)*band.shade),255);
      for(int i=0;i<4;++i)vertices[i]={band.vertices[i].x,band.vertices[i].y,0.5f,tint};
      vita2d_draw_array(SCE_GXM_PRIMITIVE_TRIANGLE_STRIP,vertices,4);
    } else {
      auto* vertices=static_cast<vita2d_texture_vertex*>(vita2d_pool_memalign(4*sizeof(vita2d_texture_vertex),16));
      if(!vertices)continue;
      for(int i=0;i<4;++i)vertices[i]={band.vertices[i].x,band.vertices[i].y,0.5f,band.vertices[i].u,band.vertices[i].v};
      vita2d_draw_array_textured(band.backside?destination_:source_,SCE_GXM_PRIMITIVE_TRIANGLE_STRIP,vertices,4,RGBA8(shade,shade,shade,255));
    }
  }
  // A restrained moving edge highlight, not a black fold band.
  const auto& edge=geometry.bands.back().vertices;
  vita2d_draw_line(edge[1].x,edge[1].y,edge[3].x,edge[3].y,RGBA8(255,246,219,int(120*geometry.shadowStrength)));
}
void Renderer::readerMenu(const std::vector<std::string>& items,int selected) {
  const unsigned bg=RGBA8(20,26,31,250),fg=RGBA8(228,230,228,255),dim=RGBA8(137,151,159,255);
  const int w=std::min(520,presentation_.width-32),h=372,x=(presentation_.width-w)/2,y=(presentation_.height-h)/2;
  vita2d_draw_rectangle(x,y,w,h,bg);
  text(x+24,y+36,tr("Menu","Menu"),1.2f,fg);
  for(std::size_t i=0;i<items.size();++i) {
    const int line=y+64+int(i)*38;
    if(int(i)==selected)vita2d_draw_rectangle(x+12,line-3,w-24,32,RGBA8(36,48,56,255));
    text(x+24,line+20,items[i],0.85f,int(i)==selected?fg:dim);
  }
  text(x+24,y+332,tr("D-pad / sticks: select","Croix / sticks : choisir"),0.75f,dim);
  text(x+24,y+352,tr("O Confirm · X or START Close","O Valider · X ou START Fermer"),0.75f,dim);
}
void Renderer::settings(const ReadingSettings& settings,int selected) {
  const unsigned bg=settings.mode==ReadingMode::Oled?RGBA8(0,0,0,255):RGBA8(20,26,31,250),fg=RGBA8(228,230,228,255),dim=RGBA8(137,151,159,255);
  const int w=std::min(510,presentation_.width-32),x=(presentation_.width-w)/2,y=(presentation_.height-512)/2;
  vita2d_draw_rectangle(x,y,w,512,bg); text(x+24,y+36,tr("Reading","Lecture"),1.2f,fg);
  const char* labels[]={tr("Mode","Mode"),tr("Layout","Disposition"),tr("Font size","Taille de police"),tr("Line spacing","Interligne"),tr("Margins","Marges"),tr("Animation","Animation"),tr("Page sound","Son de page"),tr("Volume","Volume"),tr("Font","Police"),tr("Bookmark screenshot","Capture sur signet"),tr("Orientation","Orientation")};
  for(int row=0;row<settingsRowCount;++row) {
    const int line=y+53+row*34;
    if(row==selected)vita2d_draw_rectangle(x+12,line-3,w-24,30,RGBA8(36,48,56,255));
    text(x+24,line+20,labels[row],0.85f,fg);
    const auto value=settingValue(settings,row);
    text(x+w-25-measure(value,0.85f),line+20,value,0.85f,dim);
  }
  text(x+24,y+454,presentation_.spreadLimited?tr("One page for readability","Une page pour rester lisible"):tr("Left / right: change","Gauche / droite : modifier"),0.75f,dim);
  text(x+24,y+480,tr("X or Triangle: close","X ou Triangle : fermer"),0.75f,dim);
}
void Renderer::pageChooser(std::size_t page,std::size_t count) {
  const auto fg=presentation_.theme.text; const auto track=pageChooserTrack(presentation_);
  const int x=track.x-60,y=track.y-125,w=track.width+120;
  vita2d_draw_rectangle(x,y,w,250,presentation_.theme.paper);
  text(x+30,y+38,tr("Go to a book page","Aller à une page du livre"),1.05f,fg);
  text(x+30,y+82,std::to_string(page+1)+" / "+std::to_string(count),1.4f,fg);
  vita2d_draw_rectangle(track.x,track.y,track.width,4,presentation_.theme.secondary);
  const float thumb=track.x+(count>1?float(track.width)*page/(count-1):0);
  vita2d_draw_fill_circle(thumb,track.y+2,9,presentation_.theme.accent);
  text(x+30,y+178,tr("D-pad: 1 or 10 by orientation","Croix : 1 ou 10 selon l'orientation"),0.7f,fg);
  text(x+30,y+208,tr("Tap the bar · O Confirm · X / SELECT Close","Toucher la barre · O Valider · X / SELECT Fermer"),0.7f,fg);
}
void Renderer::message(const std::string& s) {
  const bool oled=reading_&&presentation_.theme.background==RGBA8(0,0,0,255);
  vita2d_draw_rectangle(24,(reading_?presentation_.height:544)-86,(reading_?presentation_.width:960)-48,38,oled?RGBA8(0,0,0,255):RGBA8(108,39,39,255));
  text(40,(reading_?presentation_.height:544)-61,fit(s,(reading_?presentation_.width:960)-90,0.85f),0.85f,oled?RGBA8(154,110,106,255):RGBA8(232,232,232,255));
}
}
