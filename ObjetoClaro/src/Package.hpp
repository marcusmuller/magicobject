#pragma once

#include <filesystem>
#include <optional>
#include <windows.h>

namespace claro {

std::optional<std::filesystem::path> AskLcfDestination(HWND owner, const std::wstring& suggestion);
std::optional<std::filesystem::path> AskGsmFolder(HWND owner);
std::optional<std::filesystem::path> AskTextureFolder(HWND owner,const wchar_t* title=L"Escolher a pasta das texturas");
std::optional<std::filesystem::path> AskDxfDestination(HWND owner);
DWORD PackLcf(const std::filesystem::path& converter, const std::filesystem::path& source,
              const std::filesystem::path& stagingFile, const std::filesystem::path& destination);

}
