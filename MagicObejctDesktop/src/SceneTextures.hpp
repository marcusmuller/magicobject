#pragma once

#include "Mesh.hpp"
#include <windows.h>
#include <algorithm>
#include <filesystem>
#include <set>

namespace magic {

inline std::vector<const claro::Surface*> CollectSceneTextures(const std::vector<claro::Piece>& pieces,
    const std::map<int,claro::Surface>& materials)
{
    std::set<int> used;
    for (const auto& piece : pieces)
        for (const auto& face : piece.faces)
            if (face.mapped)
                used.insert(face.material);
    std::vector<const claro::Surface*> textures;
    for (int id : used) {
        const auto material=materials.find(id);
        if (material==materials.end() || material->second.png.empty())
            continue;
        const auto& texture=material->second;
        if (std::none_of(textures.begin(),textures.end(),[&](const auto* prior){return prior->png==texture.png;}))
            textures.push_back(&texture);
    }
    return textures;
}

inline std::wstring TextureFileStem(const claro::Surface& texture)
{
    std::wstring stem;
    try {
        stem=std::filesystem::u8path(texture.externalTexture).stem().wstring();
    } catch (const std::filesystem::filesystem_error&) {}
    if (stem.empty())
        stem=texture.name;
    if (stem.size()>100)
        stem.resize(100);
    for (auto& ch : stem)
        if (ch<32 || std::wstring_view(L"<>:\"/\\|?*").find(ch)!=std::wstring_view::npos)
            ch=L'_';
    while (!stem.empty() && (stem.back()==L'.' || stem.back()==L' '))
        stem.pop_back();
    if (stem.empty())
        return L"Texture";
    auto prefix=stem.substr(0,stem.find(L'.'));
    CharUpperBuffW(prefix.data(),static_cast<DWORD>(prefix.size()));
    if (prefix==L"CON" || prefix==L"PRN" || prefix==L"AUX" || prefix==L"NUL" ||
        (prefix.size()==4 && (prefix.compare(0,3,L"COM")==0 || prefix.compare(0,3,L"LPT")==0)))
        stem=L"_"+stem;
    return stem;
}

inline std::size_t WriteSceneTextures(const std::filesystem::path& folder,
    const std::vector<const claro::Surface*>& textures)
{
    std::size_t written=0;
    for (const auto* texture : textures) {
        const auto stem=TextureFileStem(*texture);
        if (texture->png.size()>MAXDWORD)
            continue;
        for (unsigned sequence=1; sequence<=10000; ++sequence) {
            const auto file=folder/(stem+(sequence==1 ? L"" : L"-"+std::to_wstring(sequence))+L".png");
            const auto handle=CreateFileW(file.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
            if (handle==INVALID_HANDLE_VALUE) {
                const auto error=GetLastError();
                if (error==ERROR_FILE_EXISTS || error==ERROR_ALREADY_EXISTS)
                    continue;
                break;
            }
            DWORD size=0;
            const bool success=WriteFile(handle,texture->png.data(),static_cast<DWORD>(texture->png.size()),&size,nullptr) &&
                size==texture->png.size();
            CloseHandle(handle);
            if (success)
                ++written;
            else
                DeleteFileW(file.c_str());
            break;
        }
    }
    return written;
}

}
