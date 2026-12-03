#pragma once

#include <array>
#include <optional>
#include <regex>
#include <string>

#define MAGICOBJECT_VERSION L"v0.1.8.2-beta"
#define MAGICOBJECT_TITLE L"MagicObject Desktop " MAGICOBJECT_VERSION

namespace desktop {
inline constexpr wchar_t Version[]=MAGICOBJECT_VERSION;
inline constexpr wchar_t Title[]=MAGICOBJECT_TITLE;
inline constexpr wchar_t Repository[]=L"https://github.com/marcusmuller/magicobject";
inline constexpr wchar_t SupportPage[]=L"https://github.com/marcusmuller/magicobject/blob/main/SUPPORT.md";

inline auto VersionOf(const std::wstring& value) -> std::optional<std::array<int,6>>
{
    static const std::wregex version(LR"(^[vV]?([bB][eE][tT][aA][ -]?)?(\d{1,5})[.,](\d{1,5})(?:\.(\d{1,5})(?:\.(\d{1,5}))?)?(-beta(?:[.-](\d{1,5}))?)?$)");
    std::wsmatch match;
    if (!std::regex_match(value,match,version)) return {};
    const bool hasPatch=match[4].matched;
    const int betaNumber=match[7].matched ? std::stoi(match[7]) : 0;
    return std::array{std::stoi(match[2]),std::stoi(match[3]),hasPatch ? std::stoi(match[4]) : betaNumber,
        match[5].matched ? std::stoi(match[5]) : 0,
        match[1].matched || match[6].matched ? 0 : 1,hasPatch ? betaNumber : 0};
}
}
