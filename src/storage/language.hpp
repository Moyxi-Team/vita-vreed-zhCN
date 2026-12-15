#pragma once
#include "i18n/language.hpp"
#include "storage/atomic_file.hpp"
namespace vr {
inline Language loadLanguage(const std::string& file) {
  std::string data;
  if(!readFile(file,data)&&!readFile(file+".bak",data))return Language::English;
  if(data=="VRLANG1\nfr\n")return Language::French;
  if(data=="VRLANG1\nzh\n")return Language::Chinese;
  return Language::English;
}
inline bool saveLanguage(const std::string& file,Language language) {
  if(language!=Language::English&&language!=Language::French&&language!=Language::Chinese)return false;
  const char* payload=language==Language::French?"VRLANG1\nfr\n":language==Language::Chinese?"VRLANG1\nzh\n":"VRLANG1\nen\n";
  return writeFile(file+".tmp",payload)&&replaceFile(file+".tmp",file);
}
}
