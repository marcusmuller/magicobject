#pragma once

#define MAGICOBJECT_VERSION L"vBETA 0.1"
#define MAGICOBJECT_TITLE L"MagicObject Desktop " MAGICOBJECT_VERSION

namespace desktop {
inline constexpr wchar_t Version[]=MAGICOBJECT_VERSION;
inline constexpr wchar_t Title[]=MAGICOBJECT_TITLE;
inline constexpr wchar_t Repository[]=L"https://github.com/marcusmuller/magicobject";
inline constexpr int BuildRevision=7;
}
