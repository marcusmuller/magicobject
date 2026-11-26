#pragma once
#include <string_view>

namespace desktop {
void SetLanguage(std::wstring_view name);
void ReadLanguage();
const wchar_t* Tr(const wchar_t* source);
const wchar_t* LanguageTag();
}
