#pragma once

#include <string>

enum class Language {
    Turkish = 0,
    English = 1
};

inline std::string loc(Language lang, const char* tr, const char* en) {
    return (lang == Language::English) ? std::string(en) : std::string(tr);
}
