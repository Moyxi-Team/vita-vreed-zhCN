#include "i18n/language.hpp"
#include "reader/layout.hpp"
#include <stdexcept>
#include <algorithm>
namespace vr {
std::size_t pageForOffset(const std::vector<Page>& pages,std::size_t offset) {
  if(pages.empty())throw std::runtime_error(tr("No reader pages","Aucune page lisible"));
  const auto end=std::upper_bound(pages.begin(),pages.end(),offset,
    [](std::size_t anchor,const Page& page){return anchor<page.offset;});
  return end==pages.begin()?0:std::size_t(end-pages.begin()-1);
}
std::vector<Page> paginate(const Chapter& chapter,const Layout& l,const Measure& measure) {
  if(l.width<=0||l.height<l.lineHeight||l.lineHeight<=0)throw std::runtime_error(tr("Invalid viewport","Zone de lecture invalide"));
  std::vector<Page> pages(1); int y=0; std::size_t base=0;
  auto emit=[&](const std::string& text,float scale,std::size_t offset,bool justify=false) {
    if(y+l.lineHeight>l.height) { pages.emplace_back(); y=0; }
    if(pages.back().lines.empty()&&pages.back().images.empty())pages.back().offset=offset;
    pages.back().lines.push_back({text,y+l.lineHeight,scale,offset,justify}); y+=l.lineHeight;
  };
  for(const auto& block:chapter.blocks) {
    if(block.image) {
      const float scale=std::min({1.0f,float(l.width)/block.image->width,float(l.height-10)/block.image->height});
      const int w=std::max(1,int(block.image->width*scale)),h=std::max(1,int(block.image->height*scale));
      if(y+h>l.height) { pages.emplace_back(); y=0; }
      if(pages.back().lines.empty()&&pages.back().images.empty())pages.back().offset=base;
      pages.back().images.push_back({block.image,y,w,h,base}); y+=h+10; ++base; continue;
    }
    const float scale=block.kind==Block::Kind::Heading?l.scale*1.15f:l.scale;
    std::string text; for(const auto& run:block.runs)text+=run.text;
    std::string line; std::size_t lineOffset=base; int lineWidth=0;
    // Track the running width instead of re-measuring the whole line for every word:
    // glyph advances add up exactly, and re-measuring made each line cost O(words^2),
    // which is what a chapter turn paid for before the first animation frame.
    for(std::size_t i=0;i<text.size();) {
      if(text[i]=='\n') { emit(line,scale,line.empty()?base+i:lineOffset); line.clear(); lineWidth=0; ++i; continue; }
      if(text[i]==' ') { ++i; continue; }
      const auto begin=i;
      while(i<text.size()&&text[i]!=' '&&text[i]!='\n')++i;
      const auto word=text.substr(begin,i-begin);
      const int wordWidth=measure(word,scale);
      const int spaceWidth=line.empty()?0:measure(" ",scale);
      if(lineWidth+spaceWidth+wordWidth<=l.width) {
        if(line.empty())lineOffset=base+begin; else line+=' ';
        line+=word; lineWidth+=spaceWidth+wordWidth; continue;
      }
      if(!line.empty()) { emit(line,scale,lineOffset,block.kind==Block::Kind::Paragraph); line.clear(); lineWidth=0; }
      // A wrapped word normally fits intact. Only split oversized words into glyphs.
      if(wordWidth<=l.width) { line=word; lineWidth=wordWidth; lineOffset=base+begin; continue; }
      for(std::size_t j=0;j<word.size();) {
        std::size_t end=j+1;
        while(end<word.size()&&(static_cast<unsigned char>(word[end])&0xc0)==0x80)++end;
        const auto glyph=word.substr(j,end-j);
        const int glyphWidth=measure(glyph,scale);
        if(glyphWidth>l.width)throw std::runtime_error(tr("Glyph exceeds page width","Un caractère dépasse la largeur de la page"));
        if(!line.empty()&&lineWidth+glyphWidth>l.width) { emit(line,scale,lineOffset); line.clear(); lineWidth=0; }
        if(line.empty())lineOffset=base+begin+j;
        line+=glyph; lineWidth+=glyphWidth; j=end;
      }
    }
    if(!line.empty())emit(line,scale,lineOffset);
    y+=10; base+=text.size()+1;
  }
  return pages;
}
}
