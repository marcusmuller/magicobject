#pragma once

#include "Mesh.hpp"
#include <filesystem>
#include <optional>
#include <windows.h>

namespace claro {

std::optional<std::filesystem::path> AskImportPath(HWND owner);
std::vector<std::filesystem::path> AskBatchPaths(HWND owner);
std::optional<std::filesystem::path> AskReferencePath(HWND owner);
Surface ReadReference(const std::filesystem::path& path);
Surface ReadClipboardReference(HWND owner);
bool SavePreviewPng(const Canvas& image,const std::filesystem::path& path);
std::vector<char> EncodeReferenceCanvas(const Canvas& image,bool alpha=false);
Model ImportModel(const std::filesystem::path& path);
struct TextureSearch {
    std::vector<std::wstring> found, missing;
    bool incomplete = false;
};
TextureSearch SupplyTextures(Model& model, const std::filesystem::path& folder);
Surface DecodeProjectImage(const std::vector<char>& bytes);
Surface FitReferenceImage(const std::vector<char>& bytes, unsigned width, unsigned height);
Surface ReadTexture(const std::filesystem::path& path);

}
