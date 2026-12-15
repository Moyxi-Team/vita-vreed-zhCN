#include "i18n/language.hpp"
#include "storage/library.hpp"
#include "app/config.hpp"
#include "storage/file.hpp"
#include "storage/library_settings.hpp"
#include <memory>
#include <dirent.h>
#include <sys/stat.h>
#include <algorithm>
#include <cctype>
#include <cerrno>
#include <stdexcept>
namespace vr {
namespace {
bool asciiDigit(unsigned char c) { return c >= '0' && c <= '9'; }
unsigned char asciiFold(unsigned char c) {
  return (c >= 'A' && c <= 'Z') ? static_cast<unsigned char>(c - 'A' + 'a') : c;
}
/* 自然排序：数字段按数值比较，使“第2期”排在“第10期”之前；
   其余字节顺序比较（UTF-8 中文按码位升序），并忽略英文字母大小写。 */
int compareNatural(const std::string& a, const std::string& b) {
  size_t i = 0, j = 0;
  while (i < a.size() && j < b.size()) {
    const unsigned char ca = static_cast<unsigned char>(a[i]);
    const unsigned char cb = static_cast<unsigned char>(b[j]);
    if (asciiDigit(ca) && asciiDigit(cb)) {
      size_t za = i, zb = j;
      while (za < a.size() && a[za] == '0') ++za;
      while (zb < b.size() && b[zb] == '0') ++zb;
      size_t ea = za, eb = zb;
      while (ea < a.size() && asciiDigit(static_cast<unsigned char>(a[ea]))) ++ea;
      while (eb < b.size() && asciiDigit(static_cast<unsigned char>(b[eb]))) ++eb;
      const size_t la = ea - za, lb = eb - zb;
      if (la != lb) return la < lb ? -1 : 1;
      const int cmp = a.compare(za, la, b, zb, lb);
      if (cmp != 0) return cmp < 0 ? -1 : 1;
      const size_t leadA = za - i, leadB = zb - j;
      if (leadA != leadB) return leadA < leadB ? -1 : 1;
      i = ea; j = eb;
      continue;
    }
    const unsigned char fa = asciiFold(ca), fb = asciiFold(cb);
    if (fa != fb) return fa < fb ? -1 : 1;
    ++i; ++j;
  }
  if (i < a.size()) return 1;
  if (j < b.size()) return -1;
  return 0;
}
bool titleLess(const Book& a, const Book& b) {
  const int cmp = compareNatural(a.title, b.title);
  if (cmp != 0) return cmp < 0;
  return a.path < b.path;
}
bool nameLess(const std::string& a, const std::string& b) { return compareNatural(a, b) < 0; }
}
void prepareStorage() {
#ifdef VITAREADER_VITA
  if(!ensureParent(std::string(config::positions)+"/checkpoint"))throw std::runtime_error(storageFailure);
  if(!ensureParent(std::string(config::books)+"/book"))throw std::runtime_error(storageFailure);
  if(!ensureParent(std::string(config::screenshots)+"/capture.png"))throw std::runtime_error(storageFailure);
#else
  for(auto p:{"ux0:/data",config::data,config::books,config::positions})
    if(mkdir(p,0777)!=0&&errno!=EEXIST)throw std::runtime_error(tr("Cannot create application directories","Impossible de créer les dossiers de l’application"));
#endif
}
std::vector<Book> discover(const std::string& directory) {
  std::unique_ptr<DIR,int(*)(DIR*)> dir(opendir(directory.c_str()),closedir);
  if(!dir)throw std::runtime_error(tr("Books folder unavailable: ","Dossier des livres inaccessible : ")+directory);
  std::vector<Book> books;
  while(auto e=readdir(dir.get())) {
    std::string name=e->d_name; if(name.size()<4)continue;
    auto dot=name.find_last_of('.'); if(dot==std::string::npos)continue;
    auto extension=name.substr(dot); for(char& c:extension)c=static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    if(extension!=".epub"&&extension!=".pdf")continue;
    auto path=joinDirectory(directory,name); struct stat st{}; if(stat(path.c_str(),&st)!=0||!S_ISREG(st.st_mode))continue;
    Book b; b.path=path; b.title=name.substr(0,dot); b.format=extension==".pdf"?Book::Format::Pdf:Book::Format::Epub; b.position=loadPosition(path); books.push_back(std::move(b));
    if(books.size()==config::maxBooks)break;
  }
  std::sort(books.begin(),books.end(),titleLess); return books;
}
std::vector<std::string> directories(const std::string& directory) {
  std::unique_ptr<DIR,int(*)(DIR*)> dir(opendir(directory.c_str()),closedir);
  if(!dir)throw std::runtime_error(tr("Storage or folder unavailable: ","Stockage ou dossier inaccessible : ")+directory);
  std::vector<std::string> result;
  while(auto entry=readdir(dir.get())) {
    const std::string name=entry->d_name; if(name=="."||name=="..")continue;
    struct stat st{}; const auto path=joinDirectory(directory,name);
    if(stat(path.c_str(),&st)==0&&S_ISDIR(st.st_mode)) {
      if(result.size()>=2048)throw std::runtime_error(tr("Too many subfolders","Trop de sous-dossiers"));
      result.push_back(name);
    }
  }
  std::sort(result.begin(),result.end(),nameLess); return result;
}
}
