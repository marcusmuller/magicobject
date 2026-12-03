#pragma once

#include "Dialog.hpp"

namespace magic {
std::optional<std::filesystem::path> FindLibraryConverter(HWND owner);
void SaveLibraryObject(const std::filesystem::path& converter, const std::filesystem::path& destination,
    const claro::Choices& options, const claro::Model& model, bool container,std::wstring_view password = {});
std::optional<std::wstring> AskLibraryPassword(HWND owner,bool unlock = false);
std::optional<claro::ImportedSource> EditLibraryMetadata(HWND owner,const std::filesystem::path& source);
}
