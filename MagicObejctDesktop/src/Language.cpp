#include "Language.hpp"
#include <windows.h>
#include <filesystem>
#include <fstream>
#include <string>
#include <unordered_map>

namespace desktop {
namespace {
unsigned language=0;
}
void SetLanguage(std::wstring_view name)
{
    if (name==L"en" || name==L"en-US") language=1;
    else if (name==L"es" || name==L"es-ES") language=2;
    else language=0;
}

void ReadLanguage()
{
    std::wstring module(32768,L'\0');
    const auto size=GetModuleFileNameW(nullptr,module.data(),static_cast<DWORD>(module.size()));
    if (!size || size>=module.size()) return;
    module.resize(size);
    std::ifstream settings(std::filesystem::path(module).parent_path()/L"language.cfg");
    for (std::string tag;settings>>tag;) {
        if (tag=="en") SetLanguage(L"en");
        else if (tag=="es") SetLanguage(L"es");
        else if (tag=="pt") SetLanguage(L"pt");
        return;
    }
}

const wchar_t* LanguageTag()
{
    return language==1 ? L"en" : language==2 ? L"es" : L"pt";
}

const wchar_t* Tr(const wchar_t* source)
{
    if (!language || !source) return source;
    struct Translation { const wchar_t* english; const wchar_t* spanish; };
    static const std::unordered_map<std::wstring_view,Translation> catalog{
#define UI_STRING(pt,en,es) {pt,{en,es}},
#include "Language.inc"
#undef UI_STRING
    };
    const auto item=catalog.find(source);
    return item==catalog.end() ? source : language==1 ? item->second.english : item->second.spanish;
}
}
