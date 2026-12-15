#pragma once
#include <string>
#include <unordered_map>
namespace vr {
enum class Language { English, French, Chinese };
inline Language uiLanguage=Language::English;
const std::unordered_map<std::string,std::string>& chineseTexts();
inline const char* tr(const char* english,const char* french) {
  if(uiLanguage==Language::Chinese) {
    const auto& table=chineseTexts();
    const auto it=table.find(english);
    return it==table.end()?english:it->second.c_str();
  }
  return uiLanguage==Language::French?french:english;
}
inline const char* languageCode(Language language) {
  return language==Language::French?"Français":language==Language::Chinese?"中文":"English";
}
}
