#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <windows.h>

namespace magic {
struct ReleaseUpdate {
    std::wstring tag, notes, url;
    std::string digest;
    std::size_t size=0;
};
struct UpdateCheck {
    std::optional<ReleaseUpdate> update;
    bool reachedGitHub=false;
};
UpdateCheck CheckForUpdate(bool respectDeferrals=true);
std::filesystem::path DownloadUpdate(const ReleaseUpdate& release);
void DeferUpdate(const ReleaseUpdate& release,bool skip);
bool StartUpdateInstaller(const std::filesystem::path& installer,bool restart);
}
